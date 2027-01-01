// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <webcpp/intrusive/algorithm/append.hpp>
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/algorithm/fold_hashes.hpp>
#include <webcpp/intrusive/algorithm/sequence.hpp>
#include <webcpp/intrusive/cache.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include "shared_contracts.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using webcpp::test::shared::empty_root;
using webcpp::test::shared::ordered;
using webcpp::test::shared::promote;
using position = std::size_t;
using frame = wi::fold_frame<position, unsigned>;
constexpr std::array leaves{1u, 2u, 3u, 4u};

struct children {
    wi::perfect_tree shape;

    result<std::optional<position>> operator()(position p, std::size_t ordinal) const {
        if (ordinal == 0)
            return shape.left(p);
        if (ordinal == 1)
            return shape.right(p);
        return std::nullopt;
    }
};

result<unsigned> start(position p) {
    if (p >= 7)
        return wi::error::missing_node;
    return p % 2 ? 0u : leaves[p / 2];
}

result<void> add(unsigned& value, unsigned child) {
    value = 10 * value + child;
    return {};
}

result<unsigned> finish(position, unsigned value) {
    return value;
}

template <class Reader, class Add>
concept can_fold = requires(Reader reader, Add combine, std::span<frame> stack) {
    wi::fold_hashes(
        position{}, reader, start, combine, finish,
        [](position, unsigned) -> result<void> { return {}; }, stack);
};

void fold_constraints() {
    using wrong = decltype([](unsigned&, unsigned) { return 1u; });
    static_assert(can_fold<children, decltype(add)>);
    static_assert(!can_fold<unsigned, decltype(add)>);
    static_assert(!can_fold<children, wrong>);
}

void projection_paths() {
    struct record {
        unsigned commitment;
    };

    struct proxy {
        record const* source;
    };

    constexpr std::array rows{record{1}, record{2}, record{3}, record{4}};
    auto projected = rows | std::views::transform([](record const& row) { return proxy{&row}; });
    static_assert(std::same_as<std::ranges::range_reference_t<decltype(projected)>, proxy>);
    std::array<std::optional<unsigned>, 3> slots{};
    wi::frontier<unsigned> state(slots);
    auto flat = wi::compute_root(leaves, state, ordered, promote, empty_root);
    auto members = wi::compute_root(rows, state, ordered, promote, empty_root, &record::commitment);
    auto proxies = wi::compute_root(projected, state, ordered, promote, empty_root,
                                    [](proxy item) { return item.source->commitment; });
    BOOST_TEST(flat == 154u && members == 154u && proxies == 154u);
}

void subtree() {
    // In-order numbering A X B R C Y D.
    constexpr wi::perfect_tree shape(4);
    constexpr position x = 1, r = 3, c = 4, y = 5, d = 6;
    BOOST_TEST(shape.root() == r && !shape.parent(r));
    BOOST_TEST(shape.parent(c) == y && shape.sibling(c) == d);
    constexpr std::array path{wi::path_step{y, d}, wi::path_step{r, x}};
    BOOST_TEST(std::ranges::equal(shape.path_steps(c), path));
    std::array<frame, 2> stack{};
    std::array<position, 3> order{};
    std::size_t visited = 0;
    auto emit = [&](position id, unsigned) -> result<void> {
        if (visited == order.size())
            return wi::error::overflow;
        order[visited++] = id;
        return {};
    };
    auto root = wi::fold_hashes(y, children{shape}, start, add, finish, emit, std::span(stack));
    BOOST_TEST(root == 34u && visited == 3);
    BOOST_TEST((order == std::array{c, d, y}));
}

void logical_levels() {
    using slot = wi::dense_slot<unsigned>;
    std::array<slot, 7> first{}, second{};
    auto ordered_tree = wi::dense_tree<unsigned>::bind(4, first, wi::layout::inorder);
    auto heap_tree = wi::dense_tree<unsigned>::bind(4, second, wi::layout::heap);
    if (!BOOST_TEST(ordered_tree && heap_tree))
        return;
    for (auto* tree : {&*ordered_tree, &*heap_tree}) {
        for (position i = 0; i < leaves.size(); ++i)
            if (!BOOST_TEST(tree->update_leaf(i, leaves[i])))
                return;
        if (!BOOST_TEST(tree->recompute_dirty(ordered)))
            return;
        auto const view = tree->view();
        for (auto p : view.nodes())
            if (!BOOST_TEST(view.find(p)))
                return;
        auto lookup = [&](position p) -> unsigned const& { return *view.find(p); };
        auto odd = view.leaves() | std::views::filter([](position i) { return i % 4 == 0; }) |
                   std::views::transform(lookup);
        static_assert(std::same_as<std::ranges::range_reference_t<decltype(odd)>, unsigned const&>);
        BOOST_TEST(std::ranges::equal(odd, std::array{1u, 3u}));
        auto parents =
            view.levels() | std::views::filter([](auto row) { return row.size() == 2; }) |
            std::views::transform([&](auto row) { return row | std::views::transform(lookup); });
        unsigned parent_rows = 0;
        for (auto row : parents) {
            static_assert(
                std::same_as<std::ranges::range_reference_t<decltype(row)>, unsigned const&>);
            BOOST_TEST(std::ranges::equal(row, std::array{12u, 34u}));
            ++parent_rows;
        }
        BOOST_TEST(parent_rows == 1 && lookup(5) == 34 && view.root() && *view.root() == 154);
    }
    BOOST_TEST(ordered_tree->index_of(3) == 3u && heap_tree->index_of(3) == 0u);
    BOOST_TEST(ordered_tree->index_of(5) == 5u && heap_tree->index_of(5) == 2u);
}

void presence() {
    using digest = std::array<std::uint8_t, 32>;
    std::array<wi::dense_slot<digest>, 7> slots{};
    auto tree = wi::dense_tree<digest>::bind(3, slots);
    if (!BOOST_TEST(tree && tree->update_leaf(2, digest{}) && tree->set_padding(3, digest{})))
        return;
    BOOST_TEST(tree->contains(4) && tree->find(4) && *tree->find(4) == digest{});
    BOOST_TEST(tree->shape().contains(6) && !tree->contains(6) && tree->find(6) &&
               *tree->find(6) == digest{});
    std::array<wi::cache_entry<digest>, 7> entries{};
    wi::hash_cache<digest> cache(entries);
    constexpr wi::cache_stamp key{1, 2, 3, 4, 5, 6};
    auto absent = [&]() {
        return !cache.find(4, key) && cache.state(4, key) == wi::cache_state::absent;
    };
    BOOST_TEST(absent());
    BOOST_TEST(cache.insert(4, key, digest{}));
    BOOST_TEST(cache.find(4, key) && *cache.find(4, key) == digest{});
    BOOST_TEST(cache.insert_or_assign(4, key, digest{1}));
    BOOST_TEST(cache.find(4, key) && *cache.find(4, key) == digest{1});
    BOOST_TEST(cache.erase(4) && absent());
    BOOST_TEST(cache.insert(4, key, digest{}));
    cache.clear();
    BOOST_TEST(absent() && cache.empty());
}

void guarded_path() {
    auto check = []<std::size_t N>(std::array<unsigned, N> expected, auto generate) {
        for (std::size_t size = 0; size <= N; ++size) {
            std::array<unsigned, N + 2> guarded{};
            guarded.fill(77);
            auto before = guarded;
            unsigned reads = 0;
            auto read = [&](std::size_t height, std::size_t index) -> result<unsigned> {
                ++reads;
                if (height == 0 && index < leaves.size())
                    return leaves[index];
                if (height == 1 && index == 0)
                    return 12u;
                return wi::error::missing_node;
            };
            auto written = generate(read, std::span(guarded).subspan(1, size));
            if (size < N) {
                BOOST_TEST(!written && written.error() == wi::error::insufficient_capacity);
                BOOST_TEST(reads == 0 && before == guarded);
            } else {
                BOOST_TEST(written == N && reads == N);
                BOOST_TEST(guarded.front() == 77 && guarded.back() == 77);
                BOOST_TEST(std::ranges::equal(std::span(guarded).subspan(1, N), expected));
            }
        }
    };
    check(std::array{4u, 12u},
          [](auto read, auto out) { return wi::make_inclusion_proof(2, 4, read, out); });
    check(std::array{3u, 4u, 12u},
          [](auto read, auto out) { return wi::make_range_proof({0, 2, 2, 1}, 2, read, out); });
}

struct output {
    using difference_type = std::ptrdiff_t;
    unsigned* next;

    unsigned& operator*() const { return *next; }

    output& operator++() {
        ++next;
        return *this;
    }

    output operator++(int) {
        auto prior = *this;
        ++*this;
        return prior;
    }
};

static_assert(std::output_iterator<output, unsigned>);

void copy_peaks() {
    constexpr std::array expected{
        std::array{8u, 0u, 0u, 0u, 9u},    std::array{8u, 1u, 0u, 0u, 9u},
        std::array{8u, 12u, 0u, 0u, 9u},   std::array{8u, 12u, 3u, 0u, 9u},
        std::array{8u, 154u, 0u, 0u, 9u},  std::array{8u, 154u, 5u, 0u, 9u},
        std::array{8u, 154u, 56u, 0u, 9u}, std::array{8u, 154u, 56u, 7u, 9u}};
    std::array<std::optional<unsigned>, 3> slots{};
    wi::frontier<unsigned> state(slots);
    for (std::size_t n = 0; n < expected.size(); ++n) {
        if (n && !BOOST_TEST(wi::append(state, static_cast<unsigned>(n), ordered)))
            return;
        auto const roots = state.roots();
        std::array<unsigned, 5> buffer{8, 0, 0, 0, 9};
        auto count = static_cast<std::ptrdiff_t>(roots.size());
        auto first = std::counted_iterator(roots.begin(), count);
        auto progress = std::ranges::copy(first, std::default_sentinel, output{buffer.data() + 1});
        BOOST_TEST(progress.in == std::default_sentinel && progress.in.base() == roots.end());
        BOOST_TEST(progress.out.next == buffer.data() + 1 + count);
        BOOST_TEST(buffer == expected[n]);
    }
}
}  // namespace

int main() {
    fold_constraints();
    projection_paths();
    subtree();
    logical_levels();
    presence();
    guarded_path();
    copy_peaks();
    auto status = boost::report_errors();
    if (!status)
        for (auto id : {"GEN-004", "GEN-009", "GEN-013", "GEN-014", "GEN-016", "GEN-017", "GEN-023",
                        "GEN-024", "GEN-030"})
            std::printf("PASS %s\n", id);
    return status;
}
