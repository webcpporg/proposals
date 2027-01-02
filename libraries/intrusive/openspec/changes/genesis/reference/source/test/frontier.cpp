// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "support/iterator_laws.hpp"

#include <webcpp/intrusive/frontier.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using byte_count = boost::intrusive::size_type<std::uint8_t>;
using explicit_default = boost::intrusive::size_type<std::size_t>;
template <class Count>
concept accepts_count =
    requires { typename wi::make_frontier<int, boost::intrusive::size_type<Count>>::type; };
static_assert(accepts_count<unsigned> && !accepts_count<bool>);
static_assert(!accepts_count<unsigned const> && !accepts_count<char16_t>);
using default_form = wi::make_frontier<int>::type;
using narrow_form = wi::make_frontier<int, byte_count>::type;
static_assert(std::same_as<default_form, wi::make_frontier<int, explicit_default>::type>);
static_assert(
    std::same_as<narrow_form, wi::make_frontier<int, explicit_default, byte_count>::type>);
static_assert(!std::same_as<narrow_form, default_form>);

struct id {
    unsigned value;
    id() = delete;

    explicit id(unsigned n) noexcept : value(n) {}

    friend bool operator==(id const&, id const&) = default;
};

struct tx {
    id txid;
};

struct ordered {
    result<id> operator()(std::size_t h, id const& l, id const& r) const {
        return id((l.value * 31U) ^ (r.value * 59U) ^ static_cast<unsigned>(h));
    }
};

constexpr auto duplicate = [](std::size_t h, id const& v) { return ordered{}(h, v, v); };
constexpr auto zero = [] -> result<id> { return id(0); };
using peaks = wi::frontier<id>;
using roots = decltype(std::declval<peaks const&>().roots());
static_assert(std::ranges::bidirectional_range<roots>);
static_assert(std::same_as<std::ranges::range_reference_t<roots>, id const&>);
template <class T>
concept can_take_temporary = requires(T&& v) { std::move(v).roots(); };
static_assert(!can_take_temporary<peaks>);
static_assert(!std::copy_constructible<peaks>);
static_assert(wi::ordered_parent<ordered, id>);
static_assert(!wi::ordered_parent<std::plus<>, id>);
static_assert(wi::required_levels(0) == 0 && wi::required_levels(1) == 1 &&
              wi::required_levels(4) == 3);

void capacity_and_failure() {
    std::array<std::optional<id>, 3> space{};
    peaks f(space);
    BOOST_TEST_EQ(f.capacity(), 3u);
    BOOST_TEST_EQ(f.leaf_capacity(), 7u);
    BOOST_TEST(f.empty() && f.roots().empty());
    for (unsigned i = 1; i <= 3; ++i) {
        BOOST_TEST(wi::append(f, id(i), ordered{}));
    }
    BOOST_TEST_EQ(f.size(), 2u);
    BOOST_TEST_EQ(f.leaf_count(), 3u);
    auto const old = space;
    auto const fail = [](std::size_t h, id const& l, id const& r) -> result<id> {
        if (h != 0) {
            return wi::error::conflict;
        }
        return ordered{}(h, l, r);
    };
    BOOST_TEST(wi::append(f, id(4), fail).error() == wi::error::conflict);
    BOOST_TEST(old == space && f.leaf_count() == 3);
    auto const top = wi::root(f, fail, duplicate, zero);
    BOOST_TEST(top.error() == wi::error::conflict && old == space);
    for (unsigned i = 4; i <= 7; ++i) {
        BOOST_TEST(wi::append(f, id(i), ordered{}));
    }
    BOOST_TEST(f.full());
    BOOST_TEST(wi::append(f, id(8), ordered{}).error() == wi::error::insufficient_capacity);
    auto const matches_slot = [](id const& value, std::optional<id> const& slot) {
        return slot == value;
    };
    BOOST_TEST(std::ranges::equal(f.roots(), space | std::views::reverse, matches_slot));
    BOOST_TEST(std::ranges::equal(f.roots() | std::views::reverse, space, matches_slot));
    f.clear();
    BOOST_TEST(f.empty() && std::ranges::none_of(space, [](auto& p) { return p.has_value(); }));
}

void count_limits() {
    std::array<std::optional<id>, 10> larger{};
    wi::frontier<id, byte_count> small(larger);
    BOOST_TEST(small.capacity() == 8 && small.leaf_capacity() == 255);
    for (unsigned i = 0; i < 255; ++i) {
        BOOST_TEST(wi::append(small, id(i), ordered{}));
    }
    BOOST_TEST(wi::append(small, id(0), ordered{}).error() == wi::error::overflow);
    BOOST_TEST(small.leaf_count() == 255 && !larger[8]);
    peaks none(std::span<std::optional<id>>{});
    BOOST_TEST(none.full() && none.empty());
    BOOST_TEST(!wi::append(none, id(1), ordered{}));
}

// A copy shares its cursor. Dereferencing twice after an advance observes a different transaction.
struct cursor {
    tx const** current;
    using value_type = tx;
    using difference_type = std::ptrdiff_t;

    tx operator*() const { return **current; }

    cursor& operator++() {
        ++*current;
        return *this;
    }

    void operator++(int) { ++*this; }

    bool operator==(tx const* end) const { return *current == end; }
};

static_assert(std::input_iterator<cursor> && !std::forward_iterator<cursor>);

void member_compatibility() {
    std::array<std::optional<id>, 2> space{};
    peaks f(space);
    ordered combine;
    BOOST_TEST(f.carry(id(1), combine));
    BOOST_TEST(wi::append(f, id(2), combine));
    BOOST_TEST(f.finish(combine, duplicate, zero) == wi::root(f, combine, duplicate, zero));
    BOOST_TEST(f.append(id(3), combine));
    BOOST_TEST(f.append(id(4), combine).error() == wi::error::insufficient_capacity);
    BOOST_TEST(f.leaf_count() == 3 && f.back() == id(3));
    webcpp::test::check_iterator_laws(f.roots());
    f.clear();
    std::array records{tx{id(1)}, tx{id(2)}, tx{id(3)}};
    BOOST_TEST(f.append_range(records.begin(), records.begin() + 2, combine, &tx::txid));
    BOOST_TEST(f.append_range(std::span(records).last<1>(), combine, &tx::txid));
    BOOST_TEST(f.leaf_count() == 3 && f.front() == id(105) && f.back() == id(3));
}

void partition_and_projection() {
    std::array rows{tx{id(4)}, tx{id(7)}, tx{id(8)}, tx{id(11)}, tx{id(5)}};
    std::array<std::optional<id>, 3> space{};
    peaks f(space);
    auto whole = wi::compute_root(rows, f, ordered{}, duplicate, zero, &tx::txid);
    if (!BOOST_TEST(whole)) {
        return;
    }
    auto const first = std::span(rows).first(2);
    f.clear();
    BOOST_TEST(wi::append_range(f, first, ordered{}, &tx::txid));
    tx const* p = rows.data() + 2;
    BOOST_TEST(wi::append_range(f, cursor{&p}, rows.data() + 5, ordered{}, &tx::txid));
    BOOST_TEST(p == rows.data() + 5);
    auto r = wi::root(f, ordered{}, duplicate, zero);
    BOOST_TEST(r && *r == *whole);
    auto v = wi::compute_root(rows.begin(), rows.end(), f, ordered{}, duplicate, zero, &tx::txid);
    BOOST_TEST(v && *v == *whole);
    auto w =
        wi::compute_root(rows | std::views::transform(&tx::txid), f, ordered{}, duplicate, zero);
    BOOST_TEST(w && *w == *whole);
}

void properties() {
    // Fixed deterministic sequence with a level-by-level reference independent of carries.
    std::array<unsigned, 4097> values{};
    unsigned seed = 0x192f217d;
    std::array<std::optional<id>, 13> slots{};
    peaks f(slots);
    auto empty = wi::root(f, ordered{}, duplicate, zero);
    BOOST_TEST(empty && empty->value == 0);
    std::size_t calls = 0;
    auto const count = [&](auto h, auto const& l, auto const& r) {
        ++calls;
        return ordered{}(h, l, r);
    };
    for (std::size_t n = 1; n <= values.size(); ++n) {
        seed = (seed * 1664525U) + 1013904223U;
        values[n - 1] = seed;
        if (!BOOST_TEST(wi::append(f, id(seed), count))) {
            return;
        }
        BOOST_TEST_EQ(calls, n - std::popcount(n));
        if (n > 65 && !std::has_single_bit(n - 1) && !std::has_single_bit(n) &&
            !std::has_single_bit(n + 1)) {
            continue;
        }
        auto work = values;
        std::size_t width = n;
        for (std::size_t h = 0; width > 1; ++h) {
            for (std::size_t i = 0; i < width; i += 2) {
                work[i / 2] =
                    ordered{}(h, id(work[i]), id(work[std::min(i + 1, width - 1)]))->value;
            }
            width = (width + 1) / 2;
        }
        auto const before = slots;
        for (int i = 0; i < 2; ++i) {
            auto r = wi::root(f, ordered{}, duplicate, zero);
            BOOST_TEST(r && r->value == work[0] && slots == before);
        }
    }
}
}  // namespace

namespace {
void run_tests() {
    capacity_and_failure();
    count_limits();
    member_compatibility();
    partition_and_projection();
    properties();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}

static_assert(wi::required_levels(std::uint64_t{1} << 32U) == 33);
