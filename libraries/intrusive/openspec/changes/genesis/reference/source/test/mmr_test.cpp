// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/mmr.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <ranges>
#include <vector>

#include <intrusive/examples/utreexo/forest.hpp>

namespace {
using namespace webcpp::intrusive::examples::utreexo;

void prefixes() {
    std::vector<std::optional<digest>> records(2047);
    wi::mmr<digest> mountains{records};
    stump state{};
    BOOST_TEST(mountains.empty() && std::ranges::empty(mountains.peaks()));
    std::uint64_t calls = 0;
    auto combine = [&](std::uint64_t ordinal, digest const& left, digest const& right) {
        BOOST_TEST(ordinal > 0);
        ++calls;
        return parent{}(left, right);
    };
    for (unsigned n = 1; n <= 1024; ++n) {
        auto before = calls;
        auto next = leaf(static_cast<std::uint8_t>(n));
        if (!BOOST_TEST(next && mountains.append(*next, combine) &&
                        wi::append_forest(state, *next, parent{})))
            return;
        BOOST_TEST_EQ(mountains.leaf_count(), n);
        BOOST_TEST_EQ(mountains.size(), 2 * n - std::popcount(n));
        BOOST_TEST_EQ(std::ranges::distance(mountains.nodes()),
                      static_cast<std::ptrdiff_t>(mountains.size()));
        BOOST_TEST_EQ(std::ranges::distance(mountains.peaks()), std::popcount(n));
        std::size_t i = 0;
        for (auto const& peak : mountains.peaks()) {
            BOOST_TEST(state.roots()[i] == peak.value);
            if (n == 7) {
                constexpr std::array<unsigned, 3> heights{2, 1, 0};
                BOOST_TEST_EQ(peak.at.height, heights[i]);
                if (i == 2)
                    BOOST_TEST(peak.value == *next);
            }
            ++i;
        }
        if (n == 7) {
            BOOST_TEST_EQ(mountains.size(), 11u);
            auto separate = wi::mmr_ancestor(n, {2, 0}, {1, 2});
            BOOST_TEST(separate && !*separate);
            auto shared = wi::mmr_ancestor(n, {0, 1}, {0, 2});
            BOOST_TEST(shared && *shared == (wi::forest_position{2, 0}));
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
    auto fail = [](std::uint64_t, digest const&, digest const&) -> boost::system::result<digest> {
        return wi::error::stale;
    };
    BOOST_TEST(mountains.append(digest{}, fail).error() == wi::error::stale);
    BOOST_TEST_EQ(mountains.size(), 1u);
    BOOST_TEST(!records[1]);
}

void convert() {
    constexpr std::array<unsigned, 19> heights{0, 0, 1, 0, 0, 1, 2, 0, 0, 1,
                                               0, 0, 1, 2, 3, 0, 0, 1, 0};
    for (auto base : {wi::mmr_base::zero, wi::mmr_base::one}) {
        auto start = static_cast<std::uint64_t>(base);
        for (unsigned n = 0; n < 64; ++n) {
            auto extent = 2 * n - std::popcount(n);
            for (unsigned i = 0; i < extent; ++i) {
                auto position = wi::mmr_decode(n, i + start, base);
                if (!BOOST_TEST(position.has_value()))
                    return;
                BOOST_TEST(wi::mmr_encode(n, *position, base) == i + start);
                if (n == 11)
                    BOOST_TEST_EQ(position->height, heights[i]);
            }
            BOOST_TEST(!wi::mmr_decode(n, extent + start, base));
            BOOST_TEST(!wi::mmr_encode(n, {0, n}, base));
        }
    }
    BOOST_TEST(!wi::mmr_decode(1, 0, wi::mmr_base::one));
    BOOST_TEST(!wi::mmr_decode(UINT64_MAX, 0, wi::mmr_base::zero));
    BOOST_TEST(!wi::mmr_ancestor(1, {0, 0}, {0, 1}));
}
}  // namespace

int main() {
    prefixes();
    convert();
    return boost::report_errors();
}
