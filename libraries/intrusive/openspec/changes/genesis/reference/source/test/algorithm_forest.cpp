// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/mmr.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <ranges>
#include <span>

namespace {
namespace wi = webcpp::intrusive;

// Small, order-sensitive values allow an independent postorder table.
boost::system::result<unsigned> combine(unsigned left, unsigned right) {
    return (left * 10u) + right;
}

struct record {
    unsigned commitment;
};

template <class Input>
concept can_append = requires(wi::forest_stump<unsigned>& state, Input& values) {
    wi::append_forest_range(state, values, combine);
};
static_assert(can_append<std::array<unsigned, 2>>);
static_assert(!can_append<std::array<record, 2>>);

void external_proof() {
    constexpr std::array<record, 6> records{{{1}, {2}, {3}, {4}, {5}, {6}}};
    constexpr std::array<unsigned, 10> table{1, 2, 12, 3, 4, 34, 154, 5, 6, 56};
    wi::forest_stump<unsigned> state{};
    if (!BOOST_TEST(
            wi::append_forest_range(state, records, combine, &record::commitment).has_value())) {
        return;
    }
    if (!BOOST_TEST(state.allocated == records.size())) {
        return;
    }
    BOOST_TEST(state.roots()[0] == 154u);
    BOOST_TEST(state.roots()[1] == 56u);

    // Request the later peak first. The proof must still use row order.
    constexpr std::array claims{
        wi::forest_claim<unsigned>{.at = {.height = 0, .offset = 5}, .value = 6},
        wi::forest_claim<unsigned>{.at = {.height = 0, .offset = 1}, .value = 2},
    };
    std::array<wi::forest_cell<unsigned>, 16> scratch{};
    std::array<unsigned, 3> proof{};
    std::size_t reads = 0;
    auto lookup = [&](wi::forest_position at) -> boost::system::result<unsigned> {
        ++reads;
        auto index = wi::mmr_encode(state.allocated, at, wi::mmr_base::zero);
        if (!index || *index >= table.size()) {
            return wi::error::missing_node;
        }
        return table[static_cast<std::size_t>(*index)];
    };
    auto const count = wi::make_forest_proof(state, claims, scratch, proof, lookup, combine);
    if (!BOOST_TEST(count == proof.size())) {
        return;
    }
    BOOST_TEST_EQ(reads, proof.size());
    BOOST_TEST((proof == std::array<unsigned, 3>{1, 5, 34}));
    wi::forest_witness<unsigned> const witness{.targets = claims, .siblings = proof};
    BOOST_TEST(wi::verify_forest_proof(state, witness, scratch, combine) == true);
    wi::forest_witness<unsigned> const retained{};
    auto changed = wi::update_forest(state, witness, {}, retained, {}, scratch, combine);
    if (!BOOST_TEST(changed.has_value())) {
        return;
    }
    BOOST_TEST_EQ(changed->after.allocated, state.allocated);
    BOOST_TEST(changed->after.roots()[0] == 44u);
    BOOST_TEST(changed->after.roots()[1] == 5u);
    proof[0] = 2;
    BOOST_TEST(wi::verify_forest_proof(state, witness, scratch, combine) == false);
    BOOST_TEST(wi::mmr_decode(6, 7, wi::mmr_base::one) == (wi::forest_position{2, 0}));
    BOOST_TEST(wi::forest_encode(3, {1, 1}) == 9u);
    BOOST_TEST(wi::forest_decode(3, 9) == (wi::forest_position{1, 1}));
}

void accepted_prefix() {
    wi::forest_stump<unsigned> state{};
    constexpr std::array<unsigned, 5> leaves{1, 2, 3, 4, 5};
    auto const reject_four = [](unsigned left, unsigned right) -> boost::system::result<unsigned> {
        if (right == 34) {
            return wi::error::stale;
        }
        return combine(left, right);
    };
    unsigned projections = 0;
    auto const project = [&](unsigned value) {
        ++projections;
        return value;
    };
    auto const result = wi::append_forest_range(state, std::counted_iterator(leaves.begin(), 5),
                                                std::default_sentinel, reject_four, project);
    BOOST_TEST(result.error() == wi::error::stale);
    BOOST_TEST_EQ(projections, 4u);
    if (!BOOST_TEST(state.allocated == 3u)) {
        return;
    }
    BOOST_TEST(state.roots()[0] == 12u);
    BOOST_TEST(state.roots()[1] == 3u);
    auto const before = state;
    BOOST_TEST(wi::append_forest_range(state, std::span<unsigned const>{}, combine).has_value());
    BOOST_TEST(state == before);
    BOOST_TEST(wi::append_forest_range(state, std::views::iota(4u, 6u), combine).has_value());
    if (!BOOST_TEST(state.allocated == 5u)) {
        return;
    }
    BOOST_TEST(state.roots()[0] == 154u);
    BOOST_TEST(state.roots()[1] == 5u);

    state.allocated = (std::uint64_t{1} << 63u) - 1;
    auto const full = state;
    BOOST_TEST(wi::append_forest_range(state, leaves, combine).error() == wi::error::overflow);
    BOOST_TEST(state == full);
}
}  // namespace

int main() {
    external_proof();
    accepted_prefix();
    return boost::report_errors();
}
