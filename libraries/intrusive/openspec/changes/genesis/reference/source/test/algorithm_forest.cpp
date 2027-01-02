// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/mmr.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <utility>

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

// G05 and G08. Another consumer of this type treats zero as an absent value.
struct commitment {
    unsigned number{};
    bool operator==(commitment const&) const = default;

    // Copy initialization must see this implicit conversion in the regression.
    explicit(false) constexpr operator std::optional<commitment>() const& {
        if (number == 0) {
            return std::nullopt;
        }
        return std::optional<commitment>(std::in_place, *this);
    }

    // Exercise the same implicit conversion for computed parents and siblings.
    explicit(false) constexpr operator std::optional<commitment>() && {
        return std::as_const(*this).operator std::optional<commitment>();
    }
};

static_assert(std::regular<commitment>);
// Copy initialization selects the consumer's conversion. Direct construction
// and assignment store the payload, including zero, in the optional.
static_assert([] {
    constexpr commitment zero{};
    constexpr commitment one{1};
    std::optional<commitment> const converted = zero;
    std::optional<commitment> const nonzero = one;
    std::optional<commitment> assigned;
    assigned = zero;
    return !converted && nonzero == one && assigned == zero &&
           std::optional<commitment>(zero) == zero &&
           std::optional<commitment>(std::in_place, zero) == zero;
}());

static_assert([] {
    std::optional<commitment> const converted = commitment{};
    std::optional<commitment> const nonzero = commitment{1};
    std::optional<commitment> assigned;
    assigned = commitment{};
    return !converted && nonzero == commitment{1} && assigned == commitment{} &&
           std::optional<commitment>(commitment{}) == commitment{} &&
           std::optional<commitment>(std::in_place, commitment{}) == commitment{};
}());

void zero_commitments() {
    using stump = wi::forest_stump<commitment>;
    using claim = wi::forest_claim<commitment>;
    auto const parent = [](commitment left, commitment right) -> boost::system::result<commitment> {
        return commitment{(10 * left.number) + right.number};
    };
    constexpr commitment zero{};
    constexpr commitment one{1};
    constexpr commitment two{2};
    constexpr stump vacant{};
    constexpr wi::forest_witness<commitment> empty{};
    constexpr std::span<std::size_t const> keep{};
    constexpr std::array incoming{zero};
    std::array<wi::forest_cell<commitment>, 7> scratch{};
    stump pair{};
    BOOST_TEST(wi::append_forest(pair, zero, parent));
    auto const first = wi::update_forest(vacant, empty, incoming, empty, keep, scratch, parent);
    BOOST_TEST(first && first->after == pair && pair.peaks[0] == zero);
    BOOST_TEST(wi::append_forest(pair, two, parent));
    constexpr std::array left{claim{.at = {.height = 0, .offset = 0}, .value = zero}};
    constexpr std::array right{claim{.at = {.height = 0, .offset = 1}, .value = two}};
    constexpr std::array sibling{two};
    BOOST_TEST(wi::verify_forest_proof(pair, {.targets = left, .siblings = sibling}, scratch,
                                       parent) == true);
    BOOST_TEST(wi::verify_forest_proof(pair, {.targets = right, .siblings = incoming}, scratch,
                                       parent) == true);

    stump single{};
    BOOST_TEST(wi::append_forest(single, one, parent));
    auto expected = single;
    BOOST_TEST(wi::append_forest(expected, zero, parent));
    auto const batch = wi::update_forest(single, empty, incoming, empty, keep, scratch, parent);
    BOOST_TEST(batch && batch->after == expected && expected.peaks[0] == commitment{10});
    BOOST_TEST(single.allocated == 1 && single.peaks[0] == one);

    constexpr std::array zeros{zero, zero};
    stump all_zero{};
    BOOST_TEST(wi::append_forest_range(all_zero, zeros, parent));
    auto const carry = wi::update_forest(vacant, empty, zeros, empty, keep, scratch, parent);
    BOOST_TEST(carry && carry->after == all_zero && all_zero.peaks[0] == zero);
    BOOST_TEST(wi::verify_forest_proof(all_zero, {.targets = left, .siblings = incoming}, scratch,
                                       parent) == true);
}

// G06 and G07. A client overload identifies equal values even at distinct positions.
struct payload {
    unsigned number;
    bool operator==(payload const&) const = default;
};

template <class Record>
    requires std::same_as<decltype(Record::value), std::optional<payload>>
constexpr auto operator&(Record const& item) {
    return item.value;
}

void distinct_positions() {
    using claim = wi::forest_claim<payload>;
    auto const parent = [](payload left, payload right) -> boost::system::result<payload> {
        return payload{(10 * left.number) + right.number};
    };
    constexpr std::array leaves{payload{1}, payload{2}, payload{2}, payload{3}};
    wi::forest_stump<payload> tree{};
    BOOST_TEST(wi::append_forest_range(tree, leaves, parent));
    BOOST_TEST(tree.peaks[0] == payload{143});
    constexpr std::array deletion{claim{.at = {.height = 0, .offset = 0}, .value = leaves[0]}};
    constexpr std::array retained{
        deletion[0],
        claim{.at = {.height = 0, .offset = 2}, .value = leaves[2]},
    };
    constexpr std::array old_siblings{leaves[1], payload{23}};
    constexpr std::array kept_siblings{leaves[1], leaves[3]};
    std::array<wi::forest_cell<payload>, 16> scratch{};
    constexpr wi::forest_cell<payload> first{.value = leaves[1]};
    constexpr wi::forest_cell<payload> second{.value = leaves[2]};
    static_assert(&first == &second);
    wi::forest_witness<payload> const remove{.targets = deletion, .siblings = old_siblings};
    wi::forest_witness<payload> const keep{.targets = retained, .siblings = kept_siblings};
    auto const changed = wi::update_forest(tree, remove, {}, keep, {}, scratch, parent);
    if (!BOOST_TEST(changed && changed->after.peaks[0] == payload{43})) {
        return;
    }
    unsigned selected = 0;
    for (auto const& cell : changed->cells) {
        if (cell.target) {
            ++selected;
            BOOST_TEST(cell.where == retained[1].at && cell.value == retained[1].value);
        }
    }
    BOOST_TEST_EQ(selected, 1u);
}
}  // namespace

namespace {
void run_tests() {
    external_proof();
    accepted_prefix();
    zero_commitments();
    distinct_positions();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
