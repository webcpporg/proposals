// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "support/iterator_laws.hpp"

#include <webcpp/intrusive/mmr.hpp>

#include <boost/core/lightweight_test.hpp>
#include "support/checked_main.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include <intrusive/examples/utreexo/forest.hpp>

namespace {
using namespace webcpp::intrusive::examples::utreexo;

void check_ranges(wi::mmr<unsigned> const& history) {
    using webcpp::test::check_iterator_laws;
    BOOST_TEST(history.cbegin() == history.begin() && history.cend() == history.end());
    BOOST_TEST(history.rbegin().base() == history.end() &&
               history.rend().base() == history.begin());
    check_iterator_laws(history);
    check_iterator_laws(history.nodes());
    check_iterator_laws(history.leaves());
    check_iterator_laws(history.peaks());
    check_iterator_laws(history.roots());
}

void traversal() {
    std::array<std::optional<unsigned>, 4> slots{};
    constexpr std::array leaves{1u, 2u, 3u};
    constexpr std::array nodes{1u, 2u, 12u, 3u};
    auto const parent_at = [](std::uint64_t index, unsigned left,
                              unsigned right) -> boost::system::result<unsigned> {
        BOOST_TEST_EQ(index, 2u);
        return (10 * left) + right;
    };
    {
        wi::mmr<unsigned> history(slots);
        BOOST_TEST_EQ(history.capacity(), slots.size());
        check_ranges(history);
        if (!BOOST_TEST(history.append_range(leaves.begin(), leaves.end(), parent_at))) {
            return;
        }
        check_ranges(history);
        BOOST_TEST(std::ranges::equal(history.nodes(), nodes));
        BOOST_TEST(std::ranges::equal(history.leaves(), leaves));
        BOOST_TEST(std::ranges::equal(history.roots(), std::array{12u, 3u}));
        BOOST_TEST(std::ranges::equal(std::ranges::subrange(history.rbegin(), history.rend()),
                                      nodes | std::views::reverse));
        auto const& parent_slot = slots[2];
        if (parent_slot) {
            auto const* stored_parent = &*parent_slot;
            BOOST_TEST(&history.cbegin()[2] == stored_parent);
            auto roots = history.roots();
            BOOST_TEST(roots.begin() != roots.end() && &*roots.begin() == stored_parent);
        } else {
            BOOST_ERROR("The parent slot is vacant");
        }
        history.clear();
        check_ranges(history);
        BOOST_TEST(history.append_range(leaves, parent_at));
    }
    for (auto const& slot : slots) {
        BOOST_TEST(!slot);
    }
}

void check_peaks(wi::mmr<digest> const& mountains, stump const& state, unsigned count,
                 digest const& newest) {
    BOOST_TEST_EQ(mountains.leaf_count(), count);
    BOOST_TEST_EQ(mountains.size(), (2 * count) - std::popcount(count));
    BOOST_TEST_EQ(std::ranges::distance(mountains.nodes()),
                  static_cast<std::ptrdiff_t>(mountains.size()));
    BOOST_TEST_EQ(std::ranges::distance(mountains.peaks()), std::popcount(count));
    std::size_t i = 0;
    for (auto const& peak : mountains.peaks()) {
        if (!BOOST_TEST(i < state.roots().size())) {
            return;
        }
        BOOST_TEST(state.roots()[i] == peak.value);
        if (count == 7) {
            constexpr std::array<unsigned, 3> heights{2, 1, 0};
            BOOST_TEST_EQ(peak.at.height, heights[i]);
            if (i == 2) {
                BOOST_TEST(peak.value == newest);
            }
        }
        ++i;
    }
}

void check_ancestors(unsigned count) {
    auto const separate =
        wi::mmr_ancestor(count, {.height = 2, .offset = 0}, {.height = 1, .offset = 2});
    BOOST_TEST(separate && !*separate);
    auto const shared =
        wi::mmr_ancestor(count, {.height = 0, .offset = 1}, {.height = 0, .offset = 2});
    constexpr wi::forest_position ancestor{.height = 2, .offset = 0};
    BOOST_TEST(shared && *shared == ancestor);
}

void prefixes() {
    std::vector<std::optional<digest>> records(2047);
    wi::mmr<digest> mountains{records};
    stump state{};
    BOOST_TEST(mountains.empty() && std::ranges::empty(mountains.peaks()));
    std::uint64_t calls = 0;
    auto const combine = [&](std::uint64_t ordinal, digest const& left, digest const& right) {
        BOOST_TEST(ordinal > 0);
        ++calls;
        return parent{}(left, right);
    };
    for (unsigned n = 1; n <= 1024; ++n) {
        auto const before = calls;
        auto const next = leaf(static_cast<std::uint8_t>(n));
        if (!BOOST_TEST(next && mountains.append(*next, combine) &&
                        wi::append_forest(state, *next, parent{}))) {
            return;
        }
        check_peaks(mountains, state, n, *next);
        if (n == 7) {
            BOOST_TEST_EQ(mountains.size(), 11u);
            check_ancestors(n);
        }
        if (n == 8) {
            BOOST_TEST_EQ(calls - before, 3u);
            BOOST_TEST_EQ(mountains.size(), 15u);
        }
    }
    BOOST_TEST(mountains.append(digest{}, combine).error() == wi::error::insufficient_capacity);
    mountains.clear();
    BOOST_TEST(mountains.empty() && !records[0]);
    BOOST_TEST(mountains.append(digest{}, combine).has_value());
    auto const fail = [](std::uint64_t, digest const&,
                         digest const&) -> boost::system::result<digest> {
        return wi::error::stale;
    };
    BOOST_TEST(mountains.append(digest{}, fail).error() == wi::error::stale);
    BOOST_TEST_EQ(mountains.size(), 1u);
    BOOST_TEST(!records[1]);
}

void round_trip(wi::mmr_base base, unsigned n) {
    using height_table = std::array<unsigned, 19>;
    constexpr height_table heights{0, 0, 1, 0, 0, 1, 2, 0, 0, 1, 0, 0, 1, 2, 3, 0, 0, 1, 0};
    auto const start = static_cast<std::uint64_t>(std::to_underlying(base));
    auto const extent = (2 * n) - std::popcount(n);
    for (unsigned i = 0; i < extent; ++i) {
        auto const position = wi::mmr_decode(n, i + start, base);
        if (!BOOST_TEST(position.has_value())) {
            return;
        }
        BOOST_TEST(wi::mmr_encode(n, *position, base) == i + start);
        if (n == 11) {
            BOOST_TEST_EQ(position->height, heights[i]);
        }
    }
    BOOST_TEST(!wi::mmr_decode(n, extent + start, base));
    BOOST_TEST(!wi::mmr_encode(n, {.height = 0, .offset = n}, base));
}

static_assert(std::to_underlying(wi::mmr_base::zero) == 0);
static_assert(std::to_underlying(wi::mmr_base::one) == 1);

void convert() {
    // The last peak of a perfect 2^62-leaf tree exceeds a 32-bit index.
    constexpr auto leaves = std::uint64_t{1} << 62u;
    constexpr wi::forest_position peak{.height = 62, .offset = 0};
    constexpr auto last = (2 * leaves) - 2;
    BOOST_TEST(wi::mmr_encode(leaves, peak, wi::mmr_base::zero) == last);
    BOOST_TEST(wi::mmr_encode(leaves, peak, wi::mmr_base::one) == last + 1);
    BOOST_TEST(wi::mmr_decode(leaves, last, wi::mmr_base::zero) == peak);
    BOOST_TEST(wi::mmr_decode(leaves, last + 1, wi::mmr_base::one) == peak);
    for (auto const base : {wi::mmr_base::zero, wi::mmr_base::one}) {
        for (unsigned n = 0; n < 64; ++n) {
            round_trip(base, n);
        }
    }
    BOOST_TEST(!wi::mmr_decode(1, 0, wi::mmr_base::one));
    BOOST_TEST(!wi::mmr_decode(UINT64_MAX, 0, wi::mmr_base::zero));
    BOOST_TEST(!wi::mmr_ancestor(1, {.height = 0, .offset = 0}, {.height = 0, .offset = 1}));
}

constexpr bool arithmetic_limits() {
    auto const limit = std::uint64_t{1} << 63u;
    using wi::detail::mmr_append_error;
    return !mmr_append_error(limit - 2, 1) &&
           mmr_append_error(limit - 2, 0) == wi::error::insufficient_capacity &&
           mmr_append_error(limit - 1, 0) == wi::error::overflow &&
           mmr_append_error(UINT64_MAX, 1) == wi::error::overflow && !mmr_append_error(7, 4) &&
           mmr_append_error(7, 3) == wi::error::insufficient_capacity;
}

static_assert(arithmetic_limits());
}  // namespace

namespace {
void run_tests() {
    BOOST_TEST(arithmetic_limits());
    traversal();
    prefixes();
    convert();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
