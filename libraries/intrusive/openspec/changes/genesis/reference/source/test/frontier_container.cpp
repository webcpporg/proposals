// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "support/iterator_laws.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>
#include <webcpp/intrusive/frontier.hpp>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;

struct sum {
    using value_type = unsigned;

    static result<unsigned> parent([[maybe_unused]] std::size_t height, unsigned a, unsigned b) {
        return a + b;
    }
};

struct close_sum : sum {
    static result<unsigned> unpaired([[maybe_unused]] std::size_t height, unsigned a) { return a; }

    static result<unsigned> empty_root() { return 0U; }
};

struct wrong : sum {
    using value_type = int;
};

struct bad_return {
    using value_type = unsigned;
    [[nodiscard]] int parent(std::size_t height, unsigned left, unsigned right) const;
};

struct broken : sum {
    [[nodiscard]] int leaf(unsigned value) const;
};

using option = wi::frontier_traits<close_sum>;
using count32 = boost::intrusive::size_type<std::uint32_t>;
using model = wi::frontier<unsigned, option, count32>;
using bare = wi::frontier<unsigned>;
using forest = wi::frontier<unsigned, wi::frontier_traits<sum>>;
template <class R>
concept accepted = requires { typename wi::make_frontier<unsigned, wi::frontier_traits<R>>::type; };
template <class F>
concept rooted = requires(F const& f) {
    f.root();
    wi::root(f);
};
template <class F>
concept addable = requires(F& f) {
    f.append(1u);
    wi::append(f, 1u);
};
template <class F>
concept override_parent = requires(F& f) { wi::append(f, 1u, sum::parent); };
template <class F>
concept override_all = requires(F& f) {
    wi::compute_root(std::array{1u}, f, sum::parent, close_sum::unpaired, close_sum::empty_root);
};
template <class F>
concept dangling = requires(F&& f) { std::move(f).roots(); };
template <class F>
concept writable = requires(F& f) { *f.begin() = 1u; };
static_assert(std::same_as<model, wi::basic_frontier<unsigned, close_sum, std::uint32_t>>);
static_assert(std::same_as<model, wi::frontier<unsigned, count32, option>>);
static_assert(
    std::same_as<model, wi::frontier<unsigned, wi::frontier_traits<sum>, count32, option>>);
static_assert(std::same_as<bare, wi::basic_frontier<unsigned, wi::external_reduction<unsigned>>>);
static_assert(accepted<sum> && !accepted<wrong> && !accepted<void> && !accepted<bad_return>);
static_assert(wi::frontier_reduction<sum, unsigned> && !wi::frontier_reduction<wrong, unsigned>);
static_assert(wi::root_reduction<close_sum, unsigned> && !wi::root_reduction<sum, unsigned>);
static_assert(rooted<model> && !rooted<forest> && !rooted<bare>);
static_assert(addable<forest> && !addable<bare> &&
              !addable<wi::frontier<unsigned, wi::frontier_traits<broken>>>);
static_assert(override_parent<bare> && !override_parent<model> && override_all<bare> &&
              !override_all<model>);
static_assert(std::same_as<model::traits_type, close_sum> &&
              std::same_as<model::size_type, std::uint32_t>);
static_assert(std::same_as<model::iterator, model::const_iterator>);
static_assert(std::same_as<model::reverse_iterator, model::const_reverse_iterator>);
static_assert(std::same_as<model::pointer, model::const_pointer> &&
              std::same_as<model::pointer, unsigned const*>);
static_assert(std::same_as<model::reference, model::const_reference> &&
              std::same_as<model::reference, unsigned const&>);
static_assert(std::same_as<model::slot_type, std::optional<unsigned>>);
static_assert(std::same_as<model::storage_type, std::span<model::slot_type>>);
static_assert(std::same_as<std::iter_value_t<model::iterator>, unsigned> &&
              std::same_as<std::iter_difference_t<model::iterator>, model::difference_type>);
static_assert(std::same_as<std::iterator_traits<model::iterator>::iterator_category,
                           std::bidirectional_iterator_tag>);
static_assert(std::ranges::bidirectional_range<model> &&
              std::ranges::bidirectional_range<model const>);
static_assert(!std::ranges::random_access_range<model> && !std::ranges::contiguous_range<model>);
static_assert(std::ranges::sized_range<model> && std::ranges::common_range<model>);
static_assert(!std::ranges::borrowed_range<model> && !dangling<model> && !writable<model>);
static_assert(!std::indirectly_writable<model::iterator, unsigned>);
static_assert(!std::movable<model> && !std::copy_constructible<model> && !std::swappable<model>);
static_assert(wi::required_levels(1'000'000) == 20 && wi::required_levels(UINT64_MAX) == 64);

template <class Count>
void width() {
    using frontier_type = wi::frontier<unsigned, option, boost::intrusive::size_type<Count>>;
    constexpr std::size_t bits = std::numeric_limits<Count>::digits;
    typename frontier_type::template storage_for<bits + 1> storage{};
    storage.back() = 987u;
    frontier_type f(storage);
    static_assert(std::same_as<decltype(f.size()), Count> &&
                  std::same_as<decltype(f.capacity()), Count> &&
                  std::same_as<decltype(f.max_size()), Count> &&
                  std::same_as<decltype(f.leaf_count()), Count>);
    BOOST_TEST(f.capacity() == bits && f.max_size() == bits &&
               f.leaf_capacity() == std::numeric_limits<Count>::max());
    f.clear();
    BOOST_TEST(storage.back() == 987u);
    frontier_type empty{std::span(storage).first(0)};
    BOOST_TEST(empty.empty() && empty.full() && empty.begin() == empty.end() && empty.root() == 0u);
    BOOST_TEST(empty.append(1u).error() == wi::error::insufficient_capacity);
}

// Model a different physical representation with the same bound operations.
struct column_store {
    using value_type = unsigned;
    using traits_type = close_sum;
    std::array<unsigned, 3> reversed{};
    unsigned count{};
    close_sum rules{};

    [[nodiscard]] unsigned leaf_count() const noexcept { return count; }

    [[nodiscard]] static constexpr unsigned leaf_capacity() noexcept { return 7; }

    [[nodiscard]] close_sum const& traits() const noexcept { return rules; }

    [[nodiscard]] unsigned const* peak(std::size_t level) const noexcept {
        return level < 3 && (count & (1u << level)) != 0 ? &reversed[2 - level] : nullptr;
    }

    void clear() noexcept { count = 0; }

    void publish(std::size_t level, unsigned next) noexcept {
        reversed[2 - level] = next;
        ++count;
    }
};

void different_layout() {
    column_store other;
    model::storage_for<3> slots{};
    model ordinary(slots);
    std::array inputs{1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u};
    for (std::size_t n = 0; n <= inputs.size(); ++n) {
        auto const range = std::span(inputs).first(n);
        auto const left = wi::compute_root(range, other);
        auto const right = wi::compute_root(range, ordinary);
        BOOST_TEST(left == right && other.count == ordinary.leaf_count());
        BOOST_TEST(wi::root(other) == ordinary.root());
        auto pos = ordinary.cbegin();
        for (std::size_t h = 3; h > 0; --h) {
            if (auto const* ptr = other.peak(h - 1)) {
                if (!BOOST_TEST(pos != ordinary.cend())) {
                    return;
                }
                BOOST_TEST(*ptr == *pos++);
            }
        }
        BOOST_TEST(pos == ordinary.cend());
    }
}

// Exercise both ends of a 64-bit logical range without an enormous prefix.
void extremes() {
    using wide = wi::basic_frontier<unsigned, close_sum, std::uint64_t>;
    wide::storage_for<64> slots{};
    slots.front() = 1u;
    slots.back() = 64u;
    constexpr std::uint64_t mask = (std::uint64_t{1} << 63u) | 1u;
    wide::iterator const high(slots.data(), mask, 63);
    auto low = high;
    auto past = ++low;
    BOOST_TEST(*low == 1u && *high == 64u);
    ++past;
    BOOST_TEST(--past == low);
    BOOST_TEST(--low == high);
    using narrow = wi::basic_frontier<unsigned, close_sum, std::uint16_t>;
    narrow::storage_for<16> short_slots{};
    narrow prefix(short_slots);
    for (unsigned n = 0; n < 65535; ++n) {
        if (!prefix.append(1u)) {
            BOOST_ERROR("early counter exhaustion");
            return;
        }
    }
    BOOST_TEST(prefix.full() && prefix.size() == 16 && prefix.leaf_count() == 65535);
    BOOST_TEST(prefix.append(1u).error() == wi::error::overflow && prefix.root() == 65535u);
}

using level_table = model::storage_for<8>;

void forward_slots(model const& fixed, level_table const& slots, model::iterator current,
                   model::reverse_iterator other_reverse) {
    auto alternate = fixed.cbegin();
    auto reverse = fixed.crend();
    for (auto const& slot : slots | std::views::reverse) {
        if (!slot) {
            continue;
        }
        if (!BOOST_TEST(current != fixed.cend() && alternate != fixed.end())) {
            return;
        }
        auto const prior = current++;
        BOOST_TEST(prior == alternate);
        BOOST_TEST(*prior == *slot && prior.operator->() == &*slot);
        BOOST_TEST(++alternate == current);
        BOOST_TEST(*--reverse == *slot);
        BOOST_TEST(*--other_reverse == *slot);
    }
    BOOST_TEST(current == fixed.end() && alternate == fixed.cend());
    BOOST_TEST(reverse == fixed.crbegin() && other_reverse == fixed.rbegin());
}

void backward_slots(model const& fixed, level_table const& slots, model::iterator end) {
    auto past = end--;
    BOOST_TEST(past == fixed.cend() && *end == fixed.back() && *fixed.begin() == fixed.front());
    for (auto const& slot : slots) {
        if (slot) {
            BOOST_TEST(*--past == *slot);
        }
    }
    BOOST_TEST(past == fixed.begin());
}

void thirteen_leaves(model const& f) {
    webcpp::test::check_iterator_laws(f);
    webcpp::test::check_iterator_laws(f.roots());
    BOOST_TEST(f.crbegin().base() == f.cend());
    BOOST_TEST(f.crend().base() == f.cbegin());
    BOOST_TEST(f.size() == 3 && f.capacity() == 8 && f.max_size() == 8);
    BOOST_TEST(f.leaf_count() == 13 && f.leaf_capacity() == 255);
    BOOST_TEST(std::ranges::equal(f, std::array{36u, 42u, 13u}));
}

void iterators() {
    level_table slots{};
    model f(slots);
    auto const& fixed = f;
    webcpp::test::check_iterator_laws(f);
    webcpp::test::check_iterator_laws(fixed.roots());
    BOOST_TEST(f.cbegin() == f.end() && f.crbegin() == f.rend());
    for (unsigned i = 1; i <= 255; ++i) {
        if (!BOOST_TEST(f.append(i))) {
            return;
        }
        BOOST_TEST(f.size() == static_cast<unsigned>(std::popcount(i)));
        BOOST_TEST(std::ranges::distance(f) == std::popcount(i));
        BOOST_TEST(std::ranges::equal(f, fixed.roots()));
        BOOST_TEST(std::ranges::equal(f | std::views::reverse,
                                      std::ranges::subrange(fixed.rbegin(), fixed.rend())));
        forward_slots(fixed, slots, f.begin(), f.rend());
        backward_slots(fixed, slots, f.end());
        if (i == 13) {
            thirteen_leaves(fixed);
        }
    }
    BOOST_TEST(f.full() && f.append(1u).error() == wi::error::insufficient_capacity);
    f.clear();
    BOOST_TEST(f.empty() && f.begin() == f.end());
    webcpp::test::check_iterator_laws(fixed);
    forest::storage_for<4> peaks{};
    forest multiple(peaks);
    BOOST_TEST(multiple.append_range(std::array{1u, 2u, 3u}));
    BOOST_TEST(std::ranges::equal(multiple.roots(), std::array{3u, 3u}));
}

struct live {
    unsigned hash_value;
    static inline int count{};

    explicit live(unsigned v) noexcept : hash_value(v) { ++count; }

    live(live&& other) noexcept : live(other.hash_value) {}

    live(live const& other) noexcept : live(other.hash_value) {}

    ~live() { --count; }
};

struct counted {
    using value_type = live;
    unsigned& calls;
    unsigned& fail;

    [[nodiscard]] static result<live> leaf(unsigned n) {
        if (n == 0) {
            return wi::error::missing_node;
        }
        return live(n);
    }

    [[nodiscard]] result<live> parent([[maybe_unused]] std::size_t height, live const& left,
                                      live const& right) const {
        if (++calls == fail) {
            return wi::error::conflict;
        }
        return live((left.hash_value * 10) + right.hash_value);
    }

    [[nodiscard]] result<live> unpaired(std::size_t h, live const& right) const {
        return parent(h, right, right);
    }

    [[nodiscard]] static result<live> empty_root() { return live(0); }
};

struct row {
    unsigned id;
};

using binding = wi::frontier<live, wi::frontier_traits<counted>>;
static_assert(!std::constructible_from<binding, binding::storage_type>);

template <class F>
concept borrows_cursor = requires(F&& f) { std::move(f).begin(); };
static_assert(!borrows_cursor<model>);

using records = std::array<row, 5>;

bool staged_carries(binding& f, records& rows, unsigned const& calls, unsigned& fail) {
    auto values = f | std::views::transform(&live::hash_value);
    if (!BOOST_TEST(f.assign_range(rows, &row::id))) {
        return false;
    }
    BOOST_TEST(calls == 3 && live::count == 2 && std::ranges::equal(values, std::array{154u, 5u}));
    auto prior = f.begin();
    auto const roots = f.roots();
    BOOST_TEST(calls == 3 && roots.size() == 2 && roots.begin() == prior);
    {
        auto value = f.root();
        BOOST_TEST(value && value->hash_value == 2145 && calls == 6);
    }
    BOOST_TEST(live::count == 2 && prior == f.begin());
    fail = 7;
    BOOST_TEST(f.root().error() == wi::error::conflict && f.begin() == prior);
    BOOST_TEST(f.append(6u) && std::ranges::equal(values, std::array{154u, 56u}));
    if (!BOOST_TEST(f.assign_range(rows.begin(), rows.begin() + 3, &row::id))) {
        return false;
    }
    fail = calls + 2;
    prior = f.begin();
    BOOST_TEST(f.append(4u).error() == wi::error::conflict);
    BOOST_TEST(f.leaf_count() == 3 && prior == f.begin() && prior->hash_value == 12 &&
               live::count == 2);
    BOOST_TEST(wi::append(f, 4u) && f.leaf_count() == 4 && f.front().hash_value == 154);
    return true;
}

void projected_ranges(binding& f, records& rows) {
    std::array invalid{5u, 0u, 7u};
    BOOST_TEST(f.append_range(invalid).error() == wi::error::missing_node && f.leaf_count() == 5);
    BOOST_TEST(f.assign_range(invalid).error() == wi::error::missing_node && f.leaf_count() == 1 &&
               f.back().hash_value == 5);
    BOOST_TEST(f.append_range(rows.begin(), rows.end(), &row::id));
    BOOST_TEST(wi::assign_range(f, rows, &row::id));
    BOOST_TEST(wi::assign_range(f, rows.begin(), rows.end(), &row::id));
    BOOST_TEST(wi::append_range(f, std::array{6u}));
    BOOST_TEST(wi::append_range(f, rows.begin(), rows.begin() + 1, &row::id));
    BOOST_TEST(f.full());
    BOOST_TEST(f.append(0u).error() == wi::error::insufficient_capacity);
    auto values = f | std::views::transform(&live::hash_value);
    auto result1 = wi::compute_root(rows, f, &row::id);
    auto result2 = wi::compute_root(rows.begin(), rows.end(), f, &row::id);
    auto result3 = wi::root(std::as_const(f));
    BOOST_TEST(result1 && result2 && result3 && result1->hash_value == 2145 &&
               result2->hash_value == 2145 && result3->hash_value == 2145);
    BOOST_TEST(wi::compute_root(invalid, f).error() == wi::error::missing_node &&
               f.leaf_count() == 1);
    unsigned projections = 0;
    auto const project = [&](row const& item) {
        ++projections;
        return item.id;
    };
    BOOST_TEST(
        f.assign_range(std::counted_iterator(rows.begin(), 5), std::default_sentinel, project));
    BOOST_TEST(projections == 5 && std::ranges::equal(values, std::array{154u, 5u}));
    f.clear();
    BOOST_TEST(live::count == 3);
    BOOST_TEST(f.append(1u));
}

void transactions() {
    binding::storage_for<3> slots{};
    slots[2].emplace(22);
    unsigned calls = 0;
    unsigned fail = 0;
    {
        binding f(slots, counted{.calls = calls, .fail = fail});
        BOOST_TEST(live::count == 0 && &f.traits().calls == &calls);
        std::array rows{row{1}, row{2}, row{3}, row{4}, row{5}};
        if (!staged_carries(f, rows, calls, fail)) {
            return;
        }
        projected_ranges(f, rows);
    }
    BOOST_TEST(live::count == 1 && slots[0]);
    slots[0].reset();
    BOOST_TEST(live::count == 0);
}

void run_tests() {
    width<std::uint16_t>();
    width<std::uint32_t>();
    width<std::uint64_t>();
    width<std::size_t>();
    different_layout();
    extremes();
    iterators();
    transactions();
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        run_tests();
    } catch (...) {
        BOOST_ERROR("unexpected exception while testing frontier containers");
    }
#else
    run_tests();
#endif
    return boost::report_errors();
}
