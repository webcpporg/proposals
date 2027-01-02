// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/multiproof.hpp>
#include <webcpp/intrusive/error.hpp>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using wi::error;
using claim = wi::forest_claim<unsigned>;
using stump = wi::forest_stump<unsigned>;
using witness = wi::forest_witness<unsigned>;
using ledger = std::array<wi::forest_cell<unsigned>, 16>;

constexpr stump pair_state{.allocated = 2, .peaks = {12u}};
constexpr stump four_state{.allocated = 4, .peaks = {154u}};
constexpr std::array first{claim{{0, 0}, 1}};
constexpr std::array second{2u};
constexpr witness pair_proof{first, second};

result<unsigned> combine(unsigned left, unsigned right) {
    return (10u * left) + right;
}

result<unsigned> unavailable(unsigned, unsigned) {
    return error::stale;
}

// FOR-R01 and FOR-R02. The first computed parent precedes the second disclosed claim.
void authenticate() {
    ledger scratch{};
    constexpr std::array mixed{claim{{1, 1}, 34}, first.front()};
    constexpr std::array repeated{first.front(), claim{{0, 1}, 2}, claim{{0, 1}, 2}};
    BOOST_TEST(wi::verify_forest_proof(four_state, {mixed, second}, scratch, combine) == true);
    BOOST_TEST(wi::verify_forest_proof(pair_state, {repeated, {}}, scratch, combine).error() ==
               error::conflict);
    for (std::size_t count = 1; count <= 2; ++count) {
        auto const short_ledger = std::span(scratch).first(count);
        BOOST_TEST(wi::verify_forest_proof(pair_state, pair_proof, short_ledger, combine).error() ==
                   error::insufficient_capacity);
    }
    BOOST_TEST(wi::verify_forest_proof(pair_state, pair_proof, scratch, unavailable).error() ==
               error::stale);
    constexpr std::array wrong{3u};
    BOOST_TEST(wi::verify_forest_proof(pair_state, {first, wrong}, scratch, combine) == false);
    std::array<unsigned, 1> output{};
    auto incorrect = [](wi::forest_position position) -> result<unsigned> {
        BOOST_TEST((position == wi::forest_position{0, 1}));
        return 3u;
    };
    BOOST_TEST(
        wi::make_forest_proof(pair_state, first, scratch, output, incorrect, combine).error() ==
        error::conflict);
}

// FOR-R03. Different disclosures can each evaluate to 22 with this test combiner.
void contradictions() {
    constexpr stump original{.allocated = 2, .peaks = {22u}};
    constexpr std::array other_first{claim{{0, 0}, 2}};
    constexpr std::array other_second{12u};
    witness const a{first, other_second};
    witness const b{other_first, second};
    ledger scratch{};
    BOOST_TEST(wi::verify_forest_proof(original, a, scratch, combine) == true);
    BOOST_TEST(wi::verify_forest_proof(original, b, scratch, combine) == true);
    BOOST_TEST(wi::update_forest(original, a, {}, b, {}, scratch, combine).error() ==
               error::conflict);
    constexpr std::array whole{claim{{1, 0}, 12}};
    BOOST_TEST(
        wi::update_forest(pair_state, pair_proof, {}, {whole, {}}, {}, scratch, combine).error() ==
        error::conflict);
    BOOST_TEST(wi::update_forest(pair_state, {}, {}, {}, {}, {}, combine).error() ==
               error::insufficient_capacity);
    BOOST_TEST(wi::update_forest(pair_state, {first, {}}, {}, {}, {}, scratch, combine).error() ==
               error::invalid_parameters);
}

// FOR-R04. The callback fails only after authentication, during contraction.
void removal() {
    constexpr std::array siblings{2u, 34u};
    witness const remove{first, siblings};
    auto const fail_contraction = [](unsigned left, unsigned right) -> result<unsigned> {
        if (left == 2 && right == 34) {
            return error::invalid_state;
        }
        return combine(left, right);
    };
    auto original = four_state;
    ledger scratch{};
    BOOST_TEST(wi::update_forest(original, remove, {}, {}, {}, scratch, fail_contraction).error() ==
               error::invalid_state);
    BOOST_TEST(original == four_state);
    auto const retried = wi::update_forest(original, remove, {}, {}, {}, scratch, combine);
    constexpr stump expected{.allocated = 4, .peaks = {54u}};
    BOOST_TEST(retried && retried->after == expected);
    BOOST_TEST(original == four_state);
}

// FOR-R05. Four leaves and three carries fit exactly in seven cells.
void batch() {
    constexpr std::array values{1u, 2u, 3u, 4u};
    constexpr std::array<std::size_t, 1> keep{1}, outside{4};
    constexpr std::array<std::size_t, 2> duplicate{1, 1};
    stump const empty{};
    ledger scratch{};
    auto const short_call = [&](std::size_t count) {
        auto const work = std::span(scratch).first(count);
        return wi::update_forest(empty, {}, values, {}, keep, work, combine);
    };
    BOOST_TEST(short_call(3).error() == error::insufficient_capacity);
    BOOST_TEST(short_call(6).error() == error::insufficient_capacity);
    BOOST_TEST(wi::update_forest(empty, {}, values, {}, outside, scratch, combine).error() ==
               error::invalid_parameters);
    BOOST_TEST(wi::update_forest(empty, {}, values, {}, duplicate, scratch, combine).error() ==
               error::conflict);
    BOOST_TEST(wi::update_forest(empty, {}, values, {}, keep, scratch, unavailable).error() ==
               error::stale);
    auto const accepted = short_call(7);
    if (!BOOST_TEST(accepted && accepted->after == four_state && accepted->cells.size() == 7)) {
        return;
    }
    std::array<claim, 1> kept{};
    std::array<unsigned, 2> siblings{};
    unsigned target_count = 0, sibling_count = 0;
    for (auto const& cell : accepted->cells) {
        if (!BOOST_TEST(cell.added && cell.value)) {
            return;
        }
        if (cell.target) {
            ++target_count;
            kept[0] = {cell.where, *cell.value};
        }
        if (cell.sibling) {
            ++sibling_count;
            if (cell.where == wi::forest_position{0, 0}) {
                siblings[0] = *cell.value;
            } else {
                BOOST_TEST((cell.where == wi::forest_position{1, 1}));
                siblings[1] = *cell.value;
            }
        }
    }
    BOOST_TEST(target_count == 1 && sibling_count == 2);
    BOOST_TEST((kept[0] == claim{{0, 1}, 2}));
    BOOST_TEST((siblings == std::array{1u, 34u}));
    ledger verify_space{};
    BOOST_TEST(wi::verify_forest_proof(accepted->after, {kept, siblings}, verify_space, combine) ==
               true);
}

// FOR-R06. A deleted mountain contributes no additional combination to the carry.
void promote() {
    constexpr stump before{.allocated = 3, .peaks = {12u, 3u}};
    constexpr stump expected{.allocated = 4, .peaks = {124u}};
    constexpr std::array drop{claim{{0, 2}, 3}};
    constexpr std::array incoming{4u};
    constexpr std::array<std::size_t, 1> keep{0};
    ledger scratch{};
    unsigned calls = 0;
    auto const parent = [&](unsigned left, unsigned right) {
        ++calls;
        return combine(left, right);
    };
    auto const changed = wi::update_forest(before, {drop, {}}, incoming, {}, keep, scratch, parent);
    if (!BOOST_TEST(changed && changed->after == expected && calls == 1)) {
        return;
    }
    unsigned destroyed = 0, targets = 0, siblings = 0;
    for (auto const& cell : changed->cells) {
        if (cell.destroyed) {
            ++destroyed;
            BOOST_TEST((cell.deleted && cell.origin == wi::forest_position{0, 2}));
        }
        if (cell.target) {
            ++targets;
            BOOST_TEST((cell.value == 4u && cell.where == wi::forest_position{1, 1}));
        }
        if (cell.sibling) {
            ++siblings;
            BOOST_TEST((cell.value == 12u && cell.where == wi::forest_position{1, 0}));
        }
    }
    BOOST_TEST(destroyed == 1 && targets == 1 && siblings == 1);
    constexpr std::array promoted{claim{{1, 1}, 4}};
    constexpr std::array other{12u};
    ledger verify_space{};
    BOOST_TEST(wi::verify_forest_proof(changed->after, {promoted, other}, verify_space, combine) ==
               true);
}

// FOR-R07. Exercise the public rejection of overlarge counts using only real storage.
void counts() {
    BOOST_TEST(wi::forest_workspace(1, 2, 3, 4, 5) == 156u);
    BOOST_TEST(wi::forest_workspace(1, 2, 3, 4, std::numeric_limits<std::size_t>::max()).error() ==
               error::overflow);
    constexpr auto limit = std::uint64_t{1} << 63u;
    constexpr stump full{.allocated = limit - 1};
    constexpr std::array addition{1u};
    ledger scratch{};
    BOOST_TEST(wi::update_forest(full, {}, addition, {}, {}, scratch, unavailable).error() ==
               error::overflow);
    constexpr stump rejected{.allocated = limit};
    BOOST_TEST(wi::verify_forest_proof(rejected, {}, scratch, unavailable).error() ==
               error::overflow);
}

using node = wi::proof_node<unsigned>;
using proof = wi::multiproof_view<unsigned>;
using records = std::array<node, 4>;
constexpr wi::proof_context snapshot{wi::perfect_tree(4), 84, 1};
constexpr wi::proof_context updated{wi::perfect_tree(4), 84, 2};
constexpr std::array left_target{node{0, 1}};
constexpr std::array left_siblings{node{2, 2}, node{5, 34}};
constexpr std::array right_target{node{6, 4}};
constexpr std::array right_siblings{node{1, 12}, node{4, 3}};
constexpr proof left_proof{snapshot, left_target, left_siblings};
constexpr proof right_proof{snapshot, right_target, right_siblings};

result<unsigned> positioned(std::size_t, unsigned left, unsigned right) {
    return combine(left, right);
}

// MPR-R01. A valid leaf read alone cannot supply its authentication boundary.
void shape() {
    constexpr std::array internal{node{1, 12}};
    BOOST_TEST(wi::validate_multiproof(snapshot, proof{snapshot, {}, {}}).error() ==
               error::invalid_parameters);
    BOOST_TEST(wi::validate_multiproof(snapshot, proof{snapshot, internal, {}}).error() ==
               error::invalid_parameters);
    records output{};
    auto const out = std::span(output);
    BOOST_TEST(wi::normalize_proof(updated, left_proof, out).error() == error::stale);
    BOOST_TEST(wi::normalize_proof(snapshot, left_proof, out.first(0)).error() ==
               error::insufficient_capacity);
    BOOST_TEST(wi::normalize_proof(snapshot, left_proof, out.first(2)).error() ==
               error::insufficient_capacity);
    proof const truncated{snapshot, left_target, std::span(left_siblings).first(1)};
    BOOST_TEST(wi::normalize_proof(snapshot, truncated, out).error() == error::missing_node);
    constexpr std::array<std::size_t, 1> selected{0};
    unsigned reads = 0;
    auto const offline = [&](std::size_t position) -> result<unsigned> {
        ++reads;
        if (position == 0) {
            return 1u;
        }
        BOOST_TEST(position == 2);
        return error::stale;
    };
    BOOST_TEST(wi::make_multiproof(snapshot, selected, offline, out).error() == error::stale);
    BOOST_TEST(reads == 2);
    BOOST_TEST(wi::extract_proof(153u, snapshot, left_proof, selected, positioned, out).error() ==
               error::conflict);
}

// MPR-R02. Equal roots alone do not imply agreement about every disclosed statement.
void overlaps() {
    constexpr std::array different_target{node{0, 0}};
    constexpr std::array compensated{node{2, 12}, node{5, 34}};
    constexpr std::array different_siblings{node{2, 3}, node{5, 24}};
    proof const incompatible_target{snapshot, different_target, compensated};
    proof const incompatible_boundary{snapshot, left_target, different_siblings};
    records output{};
    auto const out = std::span(output);
    BOOST_TEST(wi::verify_multiproof(154u, snapshot, left_proof, positioned) == true);
    BOOST_TEST(wi::verify_multiproof(154u, snapshot, incompatible_target, positioned) == true);
    BOOST_TEST(wi::verify_multiproof(154u, snapshot, incompatible_boundary, positioned) == true);
    BOOST_TEST(wi::merge_proofs(154u, snapshot, left_proof, incompatible_target, positioned, out)
                   .error() == error::conflict);
    BOOST_TEST(wi::merge_proofs(154u, snapshot, left_proof, incompatible_boundary, positioned, out)
                   .error() == error::conflict);
    BOOST_TEST(wi::merge_proofs(154u, snapshot, left_proof, right_proof, positioned, out.first(1))
                   .error() == error::insufficient_capacity);
    BOOST_TEST(wi::merge_proofs(154u, snapshot, left_proof, right_proof, positioned, out.first(3))
                   .error() == error::insufficient_capacity);
}

// Fail a specific call without changing the arithmetic on any successful evaluation.
struct provider {
    std::size_t watched;
    unsigned fail_on;
    unsigned visits{};

    result<unsigned> operator()(std::size_t position, unsigned left, unsigned right) {
        if (position == watched && ++visits == fail_on) {
            return error::invalid_state;
        }
        return combine(left, right);
    }
};

// MPR-R03. The right node is read during validation, then reconstructed during expansion.
void expansion() {
    provider right_failure{5, 1};
    BOOST_TEST(wi::verify_multiproof(154u, snapshot, right_proof, right_failure).error() ==
               error::invalid_state);
    records output{};
    auto const out = std::span(output);
    provider expansion_failure{5, 2};
    BOOST_TEST(
        wi::merge_proofs(154u, snapshot, left_proof, right_proof, expansion_failure, out).error() ==
        error::invalid_state);
    BOOST_TEST(expansion_failure.visits == 2);
    provider final_failure{3, 3};
    BOOST_TEST(
        wi::merge_proofs(154u, snapshot, left_proof, right_proof, final_failure, out).error() ==
        error::invalid_state);
    BOOST_TEST(final_failure.visits == 3);
    auto const merged = wi::merge_proofs(154u, snapshot, left_proof, right_proof, positioned, out);
    if (!BOOST_TEST(merged && merged->size() == 4 && merged->targets.size() == 2)) {
        return;
    }
    BOOST_TEST(merged->targets[0] == left_target[0] && merged->targets[1] == right_target[0]);
    BOOST_TEST(merged->siblings[0] == left_siblings[0] && merged->siblings[1] == right_siblings[1]);
}

// MPR-R04. The retained right leaf needs the updated value of its left sibling subtree.
void refresh() {
    constexpr std::array replacements{node{0, 9}};
    constexpr std::array wrong{node{2, 9}};
    records work{}, output{};
    auto const scratch = std::span(work);
    auto const out = std::span(output);
    BOOST_TEST(wi::verify_update(154u, 954u, snapshot, left_proof, {}, positioned).error() ==
               error::invalid_parameters);
    auto const attempt = [&](std::span<node const> changes, std::span<node> space,
                             std::span<node> destination) {
        return wi::update_proof(154u, 954u, snapshot, updated, right_proof, left_proof, changes,
                                positioned, space, destination);
    };
    BOOST_TEST(attempt({}, scratch, out).error() == error::invalid_parameters);
    BOOST_TEST(attempt(replacements, scratch.first(1), out).error() ==
               error::insufficient_capacity);
    BOOST_TEST(attempt(wrong, scratch, out).error() == error::conflict);
    BOOST_TEST(attempt(replacements, scratch, out.first(0)).error() ==
               error::insufficient_capacity);
    auto const refreshed = attempt(replacements, scratch, out);
    if (!BOOST_TEST(refreshed && refreshed->siblings.size() == 2)) {
        return;
    }
    BOOST_TEST((refreshed->siblings[0] == node{1, 92}));
    BOOST_TEST(wi::verify_multiproof(954u, updated, *refreshed, positioned) == true);
    BOOST_TEST(wi::verify_multiproof(154u, snapshot, right_proof, positioned) == true);
}
}  // namespace

int main() {
    authenticate();
    contradictions();
    removal();
    batch();
    promote();
    counts();
    shape();
    overlaps();
    expansion();
    refresh();
    return boost::report_errors();
}
