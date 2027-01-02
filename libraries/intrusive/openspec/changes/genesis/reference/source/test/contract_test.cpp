// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <webcpp/hash/digest.hpp>
#include <webcpp/hash/error.hpp>
#include <webcpp/hash/kdf.hpp>
#include <webcpp/intrusive.hpp>
#include "support/checked_main.hpp"

namespace {
struct failed_engine {};
}  // namespace

// Exercise the public hasher's error path, including destruction after failed init.
namespace webcpp::hash::detail {
template <>
struct digest_engine<failed_engine, digests::sha2_256> {
    struct state {};

    using options = digest_options<digests::sha2_256>;

    static bool accepts([[maybe_unused]] options const& settings) noexcept { return true; }

    static boost::system::result<void> init([[maybe_unused]] state& engine,
                                            [[maybe_unused]] options const& settings) noexcept {
        return error::backend_failure;
    }

    static void destroy([[maybe_unused]] state& engine) noexcept {}
};
}  // namespace webcpp::hash::detail

namespace {
namespace wi = webcpp::intrusive;
namespace wh = webcpp::hash;
using boost::system::result;

// GEN-002 and GEN-048
void failure_domains() {
    using enum wh::error;
    constexpr std::array codes{
        invalid_output_size, invalid_key_size,       invalid_salt_size,
        invalid_iterations,  invalid_parameters,     input_too_long,
        backend_failure,     unsupported_by_backend, invalid_state,
    };
    int ordinal = 1;
    for (auto const code : codes) {
        boost::system::error_code const actual = code;
        BOOST_TEST_EQ(actual.value(), ordinal++);
        BOOST_TEST(std::string_view(actual.category().name()) == "webcpp.hash");
    }
    auto fail = [](std::size_t, unsigned, unsigned) -> result<unsigned> {
        auto const engine = wh::hasher<wh::digests::sha2_256, failed_engine>::make();
        if (!engine) {
            return engine.error();
        }
        return wi::error::invalid_state;
    };
    std::array path{2u};
    auto sum = [](std::size_t, unsigned a, unsigned b) -> result<unsigned> { return a + b; };
    auto mismatch = wi::verify_inclusion(4u, 1u, 0, 2, path, sum);
    BOOST_TEST(mismatch && !*mismatch);
    BOOST_TEST(wi::verify_inclusion(3u, 1u, 0, 2, {}, fail).error() ==
               wi::error::invalid_parameters);
    BOOST_TEST(wi::verify_inclusion(3u, 1u, 0, 2, path, fail).error() == backend_failure);
}

struct commitment {
    unsigned value;
    unsigned amount;
    commitment() = delete;

    commitment(unsigned v, unsigned a) noexcept : value(v), amount(a) {}

    bool operator==(commitment const&) const = default;
};

struct record {
    commitment leaf;
};

struct proxy {
    record const* current;

    // The input iterator needs a common reference for its proxy and value.
    explicit(false) operator record const&() const { return *current; }
};

struct progress {
    record const* current{};
    record const* end{};
    unsigned reads{};
};

struct input {
    using value_type = record;
    using difference_type = std::ptrdiff_t;
    progress* state;

    proxy operator*() const {
        if (!BOOST_TEST(state->current != state->end)) {
            return {state->end - 1};
        }
        ++state->reads;
        return {state->current};
    }

    input& operator++() {
        if (BOOST_TEST(state->current != state->end)) {
            ++state->current;
        }
        return *this;
    }

    void operator++(int) { ++*this; }

    bool operator==(std::default_sentinel_t) const { return state->current == state->end; }
};

static_assert(std::input_iterator<input> && !std::forward_iterator<input>);

// GEN-005, GEN-008 and GEN-009
void stream() {
    std::array<record, 4> data{{{{1, 5}}, {{2, 6}}, {{3, 7}}, {{4, 8}}}};
    std::array<std::optional<commitment>, 3> slots{};
    wi::frontier<commitment> roots(slots);
    auto join = [](std::size_t height, commitment a, commitment b) -> result<commitment> {
        return commitment((a.value * (height ? 100u : 10u)) + b.value, a.amount + b.amount);
    };
    auto const tail = [](std::size_t, commitment x) -> result<commitment> { return x; };
    auto const zero = [] -> result<commitment> { return commitment(0, 0); };
    auto direct = wi::compute_root(data, roots, join, tail, zero, &record::leaf);
    progress shared{.current = data.data(), .end = data.data() + data.size()};
    auto const project = [](proxy item) { return item.current->leaf; };
    auto streamed =
        wi::compute_root(input{&shared}, std::default_sentinel, roots, join, tail, zero, project);
    BOOST_TEST(direct && streamed && *streamed == *direct && *direct == commitment(1234, 26));
    BOOST_TEST(shared.current == shared.end && shared.reads == data.size());
}

struct output {
    using difference_type = std::ptrdiff_t;
    unsigned* position;

    unsigned& operator*() const { return *position; }

    output& operator++() {
        ++position;
        return *this;
    }

    output operator++(int) {
        auto old = *this;
        ++*this;
        return old;
    }
};

static_assert(std::output_iterator<output, unsigned>);

// GEN-015 and GEN-024
void ordered_fold() {
    std::array<wi::fold_frame<unsigned, unsigned>, 3> frames{};
    std::array<unsigned, 6> events{};
    output sink{events.data()};
    auto lookup = [](unsigned id, std::size_t n) -> result<std::optional<unsigned>> {
        if (!id && n < 3) {
            return std::optional{static_cast<unsigned>(n + 1)};
        }
        if (id == 2 && !n) {
            return std::optional{4u};
        }
        return std::nullopt;
    };
    auto start = [](unsigned id) -> result<unsigned> { return id; };
    auto add = [](unsigned& state, unsigned child) -> result<void> {
        state = (31 * state) + child;
        return {};
    };
    auto const finish = [](unsigned, unsigned state) -> result<unsigned> { return state; };
    auto const emit = [&](unsigned id, unsigned) -> result<void> {
        if (sink.position == events.data() + 5) {
            return wi::error::insufficient_capacity;
        }
        *sink++ = id;
        return {};
    };
    auto root = wi::fold_hashes(0u, lookup, start, add, finish, emit, std::span(frames));
    constexpr auto expected = ((31u + ((2u * 31) + 4)) * 31) + 3;
    BOOST_TEST(root && *root == expected);
    BOOST_TEST(sink.position == events.data() + 5);
    BOOST_TEST((events == std::array{1u, 4u, 2u, 3u, 0u, 0u}));
}

void guarded_range_proof() {
    std::array<unsigned, 6> guarded{77, 77, 77, 77, 77, 77};
    auto const read = [](std::size_t, std::size_t id) -> result<unsigned> {
        return static_cast<unsigned>(id + 1);
    };
    for (std::size_t const count : {0u, 3u, 4u}) {
        auto const out = std::span(guarded).subspan(1, count);
        auto response = wi::make_range_proof(
            {.base = 0, .index = 0, .length = 4, .proof_layers = 1}, 2, read, out);
        if (count < 4) {
            BOOST_TEST(!response && response.error() == wi::error::insufficient_capacity);
            BOOST_TEST(std::ranges::all_of(guarded, [](unsigned v) { return v == 77; }));
        } else {
            BOOST_TEST(response && *response == 4);
            BOOST_TEST((guarded == std::array{77u, 1u, 2u, 3u, 4u, 77u}));
        }
    }
}

void retry_edit(wi::dense_tree<unsigned>& tree, wi::dense_view<unsigned> const& view,
                auto const& edit, auto& sum) {
    std::array<wi::dense_slot<unsigned>, 7> fresh{};
    auto rebuild = wi::dense_tree<unsigned>::bind(4, fresh, wi::layout::heap);
    if (!BOOST_TEST(rebuild)) {
        return;
    }
    for (unsigned i = 0; i < 4; ++i) {
        if (!BOOST_TEST(rebuild->update_leaf(i, i < 2 ? i + 5 : i + 1))) {
            return;
        }
    }
    if (!BOOST_TEST(rebuild->recompute_dirty(sum))) {
        return;
    }
    unsigned available = 1;
    auto bounded = [&](std::size_t id, unsigned a, unsigned b) -> result<unsigned> {
        if (!available) {
            return wi::error::insufficient_capacity;
        }
        --available;
        return sum(id, a, b);
    };
    if (!BOOST_TEST(edit())) {
        return;
    }
    auto const late = tree.recompute_dirty(bounded);
    BOOST_TEST(!late && late.error() == wi::error::insufficient_capacity && !view.root());
    available = 2;
    if (!BOOST_TEST(edit() && tree.recompute_dirty(bounded))) {
        return;
    }
    BOOST_TEST(view.root() && rebuild->root() && *view.root() == *rebuild->root());
}

// GEN-014, GEN-023, GEN-033 and GEN-034
void edits() {
    std::array<wi::dense_slot<unsigned>, 7> slots{};
    auto tree = wi::dense_tree<unsigned>::bind(4, slots);
    if (!BOOST_TEST(tree)) {
        return;
    }
    unsigned calls = 0;
    auto sum = [&](std::size_t, unsigned a, unsigned b) -> result<unsigned> {
        ++calls;
        return a + b;
    };
    for (unsigned i = 0; i < 4; ++i) {
        if (!BOOST_TEST(tree->update_leaf(i, i + 1))) {
            return;
        }
    }
    if (!BOOST_TEST(tree->recompute_dirty(sum))) {
        return;
    }
    auto const view = tree->view();
    auto selected = view.leaves() | std::views::filter([](auto id) { return id % 4 == 0; }) |
                    std::views::transform([&](auto id) { return view.find(id); });
    static_assert(std::same_as<std::ranges::range_value_t<decltype(selected)>, unsigned const*>);
    BOOST_TEST(std::ranges::equal(selected, std::array{view.find(0), view.find(4)}));
    guarded_range_proof();
    auto const edit = [&] -> result<void> {
        for (auto const id : {0u, 1u, 0u}) {
            if (auto const changed = tree->update_leaf(id, id + 5); !changed) {
                return changed.error();
            }
        }
        return {};
    };
    calls = 0;
    if (!BOOST_TEST(edit() && tree->recompute_dirty(sum))) {
        return;
    }
    BOOST_TEST(calls == 2 && view.root() && *view.root() == 18);
    retry_edit(*tree, view, edit, sum);
}

// GEN-045
template <class Reader>
concept log_source = requires(Reader source, std::span<unsigned> out) {
    wi::make_consistency_proof(1, 2, source, out);
};
template <class Bits>
concept absence_source = requires(Bits bits, std::span<unsigned const> path) {
    wi::verify_sparse_absence<1>(
        0u, std::array<std::uint8_t, 1>{}, path, bits,
        [](std::size_t) -> result<unsigned> { return 0u; },
        [](std::size_t, unsigned a, unsigned b) -> result<unsigned> { return a + b; });
};
static_assert(
    log_source<decltype([](std::size_t, std::size_t) -> result<unsigned> { return 1u; })>);
static_assert(!log_source<wi::forest_stump<unsigned>>);
static_assert(absence_source<wi::lsb_path<1>>);
static_assert(!absence_source<std::array<unsigned, 4>>);

void run_tests() {
    edits();
    failure_domains();
    stream();
    ordered_fold();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
