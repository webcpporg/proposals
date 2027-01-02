// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Supplemental native checks of internal guards. All storage is real and caller-owned.
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/multiproof.hpp>
#include <webcpp/intrusive/succinct.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>

namespace {
namespace wi = webcpp::intrusive;

// Public rejection paths require no access to the internal ledger.
void forest_boundaries() {
    using stump = wi::forest_stump<unsigned>;
    using claim = wi::forest_claim<unsigned>;
    using witness = wi::forest_witness<unsigned>;
    auto const combine = [](unsigned left, unsigned right) -> boost::system::result<unsigned> {
        return (10 * left) + right;
    };
    BOOST_TEST(wi::forest_encode(64, {}).error() == wi::error::invalid_parameters);
    stump vacant{.allocated = 1};
    constexpr stump pair{.allocated = 2, .peaks = {12u}};
    BOOST_TEST(vacant != pair);
    BOOST_TEST(wi::append_forest(vacant, 3u, combine));
    BOOST_TEST(vacant.allocated == 2 && vacant.peaks[0] == 3u && vacant != pair);

    std::array<wi::forest_cell<unsigned>, 8> scratch{};
    constexpr std::array too_high{claim{.at = {.height = 63}, .value = 1}};
    witness const invalid{.targets = too_high};
    BOOST_TEST(wi::verify_forest_proof(pair, invalid, scratch, combine).error() ==
               wi::error::invalid_parameters);
    constexpr std::array left{claim{.at = {.height = 0}, .value = 1}};
    std::array<unsigned, 1> output{};
    auto const unavailable = [](wi::forest_position at) -> boost::system::result<unsigned> {
        BOOST_TEST(at.height == 0 && at.offset == 1);
        return wi::error::missing_node;
    };
    BOOST_TEST(wi::make_forest_proof(pair, left, scratch, output, unavailable, combine).error() ==
               wi::error::missing_node);

    constexpr std::array whole{claim{.at = {.height = 1}, .value = 12}};
    constexpr std::array sibling{2u};
    witness const remove{.targets = whole};
    witness const retain{.targets = left, .siblings = sibling};
    BOOST_TEST(wi::update_forest(pair, remove, {}, retain, {}, scratch, combine).error() ==
               wi::error::conflict);
    constexpr stump excessive{.allocated = std::uint64_t{1} << 63u};
    BOOST_TEST(wi::update_forest(excessive, {}, {}, {}, {}, scratch, combine).error() ==
               wi::error::overflow);
}

void proof_boundaries() {
    using record = wi::proof_node<unsigned>;
    using proof = wi::multiproof_view<unsigned>;
    constexpr wi::proof_context pair{.shape = wi::perfect_tree(2)};
    constexpr wi::proof_context invalid{.shape = wi::perfect_tree(3)};
    constexpr wi::proof_context larger{.shape = wi::perfect_tree(4), .generation = 1};
    constexpr std::array left{record{.position = 0, .value = 1}};
    constexpr std::array outside{record{.position = 4, .value = 1}};
    constexpr std::array replacement{record{.position = 0, .value = 3}};
    proof const bad_shape{.context = invalid, .targets = left, .siblings = {}};
    proof const bad_index{.context = pair, .targets = outside, .siblings = {}};
    BOOST_TEST(wi::validate_multiproof(invalid, bad_shape).error() ==
               wi::error::invalid_parameters);
    BOOST_TEST(wi::validate_multiproof(pair, bad_index).error() == wi::error::invalid_parameters);
    constexpr std::array<std::size_t, 1> selected{0};
    std::array<record, 2> output{};
    auto const read = [](std::size_t) -> boost::system::result<unsigned> {
        return wi::error::missing_node;
    };
    BOOST_TEST(wi::make_multiproof(invalid, selected, read, std::span(output)).error() ==
               wi::error::invalid_parameters);
    auto const combine = [](std::size_t, unsigned a,
                            unsigned b) -> boost::system::result<unsigned> { return (10 * a) + b; };
    proof const incomplete{.context = pair, .targets = left, .siblings = {}};
    BOOST_TEST(wi::verify_update(12u, 32u, pair, incomplete, replacement, combine).error() ==
               wi::error::missing_node);
    constexpr std::array sibling{record{.position = 2, .value = 2}};
    proof const complete{.context = pair, .targets = left, .siblings = sibling};
    std::array<record, 2> scratch{};
    for (auto const next : {larger, pair}) {
        auto const updated = wi::update_proof(12u, 32u, pair, next, complete, complete, replacement,
                                              combine, std::span(scratch), std::span(output));
        BOOST_TEST(!updated && updated.error() == wi::error::stale);
    }
}

// G06 and G07. The ledger remains sorted when either child is absent.
void incomplete_ledger() {
    unsigned calls = 0;
    auto const combine = [&](unsigned left, unsigned right) -> boost::system::result<unsigned> {
        ++calls;
        return (10 * left) + right;
    };
    for (unsigned offset = 0; offset < 2; ++offset) {
        std::array<wi::forest_cell<unsigned>, 2> cells{};
        cells[0].origin = {.height = 0, .offset = offset};
        cells[0].value = offset + 1;
        cells[0].links.survivor = 0;
        cells[1].origin = {.height = 1, .offset = 0};
        cells[1].value = 12;
        cells[1].links.expanded = true;
        cells[1].links.survivor = 1;
        wi::detail::forest_transaction<unsigned> transaction{
            .ledger = {.slots = cells, .used = cells.size()},
            .allocated = 2,
        };
        BOOST_TEST_EQ(transaction.find(cells[0].origin), 0u);
        BOOST_TEST_EQ(transaction.find({.height = 0, .offset = 1 - offset}), wi::detail::no_link);
        BOOST_TEST_EQ(transaction.find({.height = 2, .offset = 0}), wi::detail::no_link);
        auto const contracted = transaction.contract_parent(cells[1], combine);
        BOOST_TEST(!contracted && contracted.error() == wi::error::missing_node);
        BOOST_TEST(cells[1].value == 12u);
    }
    BOOST_TEST_EQ(calls, 0u);
}

// G10. Bypass public validation to check error propagation from each child.
void incomplete_cover() {
    constexpr wi::proof_context context{.shape = wi::perfect_tree(2)};
    constexpr std::array leaves{
        wi::proof_node<unsigned>{.position = 0, .value = 1},
        wi::proof_node<unsigned>{.position = 2, .value = 2},
    };
    unsigned calls = 0;
    auto const combine = [&](std::size_t, unsigned left,
                             unsigned right) -> boost::system::result<unsigned> {
        ++calls;
        return (10 * left) + right;
    };
    auto const evaluate = [&](std::span<wi::proof_node<unsigned> const> targets) {
        wi::multiproof_view<unsigned> const cover{
            .context = context,
            .targets = targets,
            .siblings = {},
        };
        return wi::detail::evaluate_cover(cover, context.shape.root(), combine);
    };
    for (std::size_t i = 0; i < leaves.size(); ++i) {
        auto const partial = evaluate(std::span(leaves).subspan(i, 1));
        BOOST_TEST(!partial && partial.error() == wi::error::missing_node);
        BOOST_TEST_EQ(calls, 0u);
    }
    BOOST_TEST(evaluate(leaves) == 12u);
    BOOST_TEST_EQ(calls, 1u);
}

// QLT-003. Leftmost descent fills the boundary stack. Rightmost descent retains all left values.
void deepest_cover() {
    constexpr unsigned bits = std::numeric_limits<std::size_t>::digits;
    constexpr auto leaves = std::size_t{1} << (bits - 1);
    constexpr wi::proof_context context{.shape = wi::perfect_tree(leaves)};
    for (auto const leaf : {std::size_t{0}, context.shape.size() - 1}) {
        std::array<wi::proof_node<unsigned>, bits> records{};
        std::array const target{leaf};
        auto const read_value = [leaf](std::size_t position) -> boost::system::result<unsigned> {
            return position == leaf ? 2U : 1U;
        };
        auto const proof = wi::make_multiproof(context, target, read_value, std::span(records));
        if (!BOOST_TEST(proof && proof->size() == bits)) {
            return;
        }
        unsigned calls = 0;
        auto previous = leaf;
        auto const combine = [&](std::size_t parent, unsigned left,
                                 unsigned right) -> boost::system::result<unsigned> {
            ++calls;
            BOOST_TEST(context.shape.parent(previous) == parent);
            previous = parent;
            BOOST_TEST(leaf == 0 ? right == 1U : left == 1U);
            BOOST_TEST(leaf == 0 ? left == calls + 1U : right == calls + 1U);
            return left + right;
        };
        auto const valid = wi::verify_multiproof(bits + 1U, context, *proof, combine);
        BOOST_TEST(valid && *valid && calls == bits - 1);
    }
}

// Force runtime evaluation of both sides of the sizing guard without a large allocation.
void topology_extent() {
    constexpr auto sentinel = wi::bit_vector_view::npos;
    std::size_t const volatile boundary = sentinel / 2;
    BOOST_TEST_EQ(wi::detail::louds_bits(boundary - 1), sentinel - 2);
    BOOST_TEST_EQ(wi::detail::louds_bits(boundary), sentinel);
    BOOST_TEST_EQ(wi::detail::louds_bits(boundary + 1), sentinel);
}
}  // namespace

int main() {
    forest_boundaries();
    proof_boundaries();
    incomplete_ledger();
    incomplete_cover();
    deepest_cover();
    topology_extent();
    return boost::report_errors();
}
