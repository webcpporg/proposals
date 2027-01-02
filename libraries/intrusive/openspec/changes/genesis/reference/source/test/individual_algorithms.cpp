// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm.hpp>
#include <webcpp/intrusive/compressed_sparse.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/mmr.hpp>
#include <webcpp/intrusive/radix.hpp>
#include <webcpp/intrusive/succinct.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/properties.hpp>
#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using wi::error;
using namespace std::string_view_literals;

constexpr std::array leaves{1u, 2u, 3u, 4u};
constexpr auto three = std::span(leaves).first<3>();
constexpr auto limit = std::numeric_limits<std::size_t>::max();

// Four leaves have parents 12 and 34 and root 154. A duplicated third leaf gives 153.
result<unsigned> join(unsigned left, unsigned right) {
    return (10 * left) + right;
}

result<unsigned> parent(std::size_t /*level*/, unsigned left, unsigned right) {
    return join(left, right);
}

result<unsigned> reject(unsigned /*left*/, unsigned /*right*/) {
    return error::stale;
}

result<unsigned> duplicate(std::size_t /*level*/, unsigned value) {
    return value * 11;
}

result<unsigned> empty() {
    return 0u;
}

struct reduction {
    using value_type = unsigned;

    static result<unsigned> leaf(unsigned value) {
        if (value == 0) {
            return error::missing_node;
        }
        return value;
    }

    static result<unsigned> parent(std::size_t /*level*/, unsigned left, unsigned right) {
        return join(left, right);
    }

    static result<unsigned> unpaired(std::size_t height, unsigned last) {
        return duplicate(height, last);
    }

    static result<unsigned> empty_root() { return 0u; }
};

using external = wi::frontier<unsigned>;
using configured = wi::frontier<unsigned, wi::frontier_traits<reduction>>;
using levels = std::array<std::optional<unsigned>, 2>;

void test_append_external() {
    levels slots{};
    external state(slots);
    BOOST_TEST(wi::append(state, 1u, parent));
    auto const fail = [](std::size_t, unsigned, unsigned) -> result<unsigned> {
        return error::stale;
    };
    BOOST_TEST(wi::append(state, 2u, fail).error() == error::stale);
    BOOST_TEST(state.leaf_count() == 1 && slots[0] == 1u);
    BOOST_TEST(wi::append(state, 2u, parent));
    BOOST_TEST(!slots[0] && slots[1] == 12u);
}

void test_append_bound() {
    levels slots{};
    configured state(slots);
    BOOST_TEST(wi::append(state, 0u).error() == error::missing_node);
    BOOST_TEST(state.empty());
    BOOST_TEST(wi::append(state, 2u));
    BOOST_TEST(state.leaf_count() == 1 && slots[0] == 2u);
}

void test_append_range_external_iterators() {
    levels slots{};
    external state(slots);
    BOOST_TEST(wi::append_range(state, std::counted_iterator(leaves.begin(), 3),
                                std::default_sentinel, parent));
    BOOST_TEST(state.leaf_count() == 3 && slots[0] == 3u && slots[1] == 12u);
    BOOST_TEST(wi::append_range(state, leaves.begin(), leaves.end(), parent).error() ==
               error::insufficient_capacity);
}

void test_append_range_external_range() {
    levels slots{};
    external state(slots);
    auto const twice = [](unsigned value) { return value * 2; };
    BOOST_TEST(wi::append_range(state, three, parent, twice));
    BOOST_TEST(wi::append_range(state, leaves, parent).error() == error::insufficient_capacity);
    BOOST_TEST(slots[0] == 6u && slots[1] == 24u);
}

void test_append_range_bound_iterators() {
    levels slots{};
    configured state(slots);
    constexpr std::array invalid{2u, 0u, 3u};
    BOOST_TEST(wi::append_range(state, invalid.begin(), invalid.end()).error() ==
               error::missing_node);
    BOOST_TEST(state.leaf_count() == 1 && slots[0] == 2u);
    BOOST_TEST(wi::append_range(state, invalid.begin() + 2, invalid.end()));
    BOOST_TEST(slots[1] == 23u);
}

void test_append_range_bound_range() {
    levels slots{};
    configured state(slots);
    BOOST_TEST(wi::append_range(state, three));
    BOOST_TEST(wi::append_range(state, leaves).error() == error::insufficient_capacity);
    BOOST_TEST(state.leaf_count() == 3 && slots[1] == 12u);
}

result<unsigned> postorder(std::uint64_t position, unsigned left, unsigned right) {
    BOOST_TEST_EQ(position, 2u);
    return join(left, right);
}

void test_append_range_history_iterators() {
    std::array<std::optional<unsigned>, 3> slots{};
    wi::mmr<unsigned> history(slots);
    BOOST_TEST(wi::append_range(history, leaves.begin(), leaves.begin() + 2, postorder));
    BOOST_TEST(wi::append_range(history, leaves.begin() + 2, leaves.end(), postorder).error() ==
               error::insufficient_capacity);
    BOOST_TEST(history.leaf_count() == 2 && history.size() == 3 && slots[2] == 12u);
}

void test_append_range_history_range() {
    std::array<std::optional<unsigned>, 4> slots{};
    wi::mmr<unsigned> history(slots);
    BOOST_TEST(wi::append_range(history, three, postorder));
    BOOST_TEST(wi::append_range(history, leaves, postorder).error() ==
               error::insufficient_capacity);
    BOOST_TEST(std::ranges::equal(history.nodes(), std::array{1u, 2u, 12u, 3u}));
}

void test_assign_range() {
    levels slots{};
    configured state(slots);
    BOOST_TEST(state.append(9u));
    BOOST_TEST(wi::assign_range(state, three));
    BOOST_TEST(state.leaf_count() == 3 && slots[1] == 12u);
    constexpr std::array invalid{4u, 0u};
    BOOST_TEST(wi::assign_range(state, invalid.begin(), invalid.end()).error() ==
               error::missing_node);
    BOOST_TEST(state.leaf_count() == 1 && slots[0] == 4u && !slots[1]);

    levels other_slots{};
    external other(other_slots);
    BOOST_TEST(wi::assign_range(other, three, parent));
    BOOST_TEST(other.leaf_count() == 3 && other_slots[1] == 12u);
    BOOST_TEST(wi::assign_range(other, leaves.begin(), leaves.begin() + 1, parent));
    BOOST_TEST(other.leaf_count() == 1 && other_slots[0] == 1u && !other_slots[1]);
}

void test_compute_root_external_iterators() {
    levels slots{};
    external state(slots);
    BOOST_TEST(state.append(9u, parent));
    BOOST_TEST(wi::compute_root(three.begin(), three.end(), state, parent, duplicate, empty) ==
               153u);
    BOOST_TEST(
        wi::compute_root(leaves.begin(), leaves.end(), state, parent, duplicate, empty).error() ==
        error::insufficient_capacity);
}

void test_compute_root_external_range() {
    levels slots{};
    external state(slots);
    BOOST_TEST(wi::compute_root(three, state, parent, duplicate, empty) == 153u);
    BOOST_TEST(wi::compute_root(leaves, state, parent, duplicate, empty).error() ==
               error::insufficient_capacity);
    BOOST_TEST(state.leaf_count() == 3);
}

void test_compute_root_bound_iterators() {
    levels slots{};
    configured state(slots);
    BOOST_TEST(wi::compute_root(three.begin(), three.end(), state) == 153u);
    BOOST_TEST(wi::compute_root(leaves.begin(), leaves.end(), state).error() ==
               error::insufficient_capacity);
    BOOST_TEST(state.leaf_count() == 3);
}

void test_compute_root_bound_range() {
    levels slots{};
    configured state(slots);
    BOOST_TEST(wi::compute_root(three, state) == 153u);
    BOOST_TEST(wi::compute_root(std::array{0u}, state).error() == error::missing_node);
    BOOST_TEST(state.empty());
}

void test_root_external() {
    levels slots{};
    external state(slots);
    BOOST_TEST(wi::root(state, parent, duplicate, empty) == 0u);
    BOOST_TEST(state.append_range(three, parent));
    BOOST_TEST(wi::root(state, parent, reject, empty).error() == error::stale);
    BOOST_TEST(wi::root(state, parent, duplicate, empty) == 153u);
    BOOST_TEST(state.leaf_count() == 3);
}

void test_root_bound() {
    levels slots{};
    configured state(slots);
    BOOST_TEST(wi::root(state) == 0u);
    BOOST_TEST(state.append_range(three));
    BOOST_TEST(wi::root(state) == 153u);
    BOOST_TEST(state.leaf_count() == 3 && slots[0] == 3u && slots[1] == 12u);
}

// A standalone two-leaf table avoids dependence on a builder or a previous proof.
struct pair_view {
    using value_type = unsigned;
    std::array<unsigned, 3> values;

    static std::size_t leaf_count() { return 2; }

    static unsigned domain() { return 7; }

    [[nodiscard]] unsigned const* find(std::size_t id) const {
        return id < values.size() ? &values[id] : nullptr;
    }
};

void test_diff() {
    constexpr pair_view before{.values = {1, 12, 2}};
    constexpr pair_view after{.values = {1, 19, 9}};
    unsigned calls = 0;
    auto const sink = [&](std::size_t ordinal, unsigned value) -> result<void> {
        ++calls;
        BOOST_TEST(ordinal == 1 && value == 9);
        return {};
    };
    BOOST_TEST(wi::diff(before, before, sink) == 1u && calls == 0);
    BOOST_TEST(wi::diff(before, after, sink) == 3u && calls == 1);
    auto const stop = [](std::size_t, unsigned) -> result<void> { return error::stale; };
    BOOST_TEST(wi::diff(before, after, stop).error() == error::stale);
}

void test_fold_hashes() {
    std::array<wi::fold_frame<unsigned, unsigned>, 2> frames{};
    auto const child = [](unsigned id, std::size_t index) -> result<std::optional<unsigned>> {
        if (id == 0 && index < 2) {
            return index == 0 ? 1u : 2u;
        }
        return std::nullopt;
    };
    auto const start = [](unsigned id) -> result<unsigned> { return id; };
    auto const add = [](unsigned& state, unsigned next) -> result<void> {
        state = (state * 10) + next;
        return {};
    };
    auto const finish = [](unsigned, unsigned state) -> result<unsigned> { return state; };
    unsigned order = 0;
    auto const emit = [&](unsigned id, unsigned) -> result<void> {
        order = (10 * order) + id;
        return {};
    };
    BOOST_TEST(
        wi::fold_hashes(0u, child, start, add, finish, emit, std::span(frames).first(1)).error() ==
        error::insufficient_capacity);
    BOOST_TEST(!frames[0] && order == 0);
    BOOST_TEST(wi::fold_hashes(0u, child, start, add, finish, emit, std::span(frames)) == 12u);
    BOOST_TEST(order == 120 && !frames[0] && !frames[1]);
}

void test_for_each_out_edge() {
    wi::perfect_tree const tree(2);
    auto const graph = wi::as_graph(tree);
    unsigned order = 0;
    auto const visit = [&](auto const& edge, std::size_t child) -> result<void> {
        BOOST_TEST_EQ(source(edge, graph), tree.root());
        order = (10 * order) + static_cast<unsigned>(child + 1);
        return {};
    };
    BOOST_TEST(wi::for_each_out_edge(graph, tree.root(), visit));
    BOOST_TEST_EQ(order, 13u);
    auto const stop = [](auto const&, std::size_t) -> result<void> { return error::stale; };
    BOOST_TEST(wi::for_each_out_edge(graph, tree.root(), stop).error() == error::stale);
}

void test_visit_graph() {
    wi::perfect_tree const tree(2);
    auto const graph = wi::as_graph(tree);
    std::array<boost::default_color_type, 3> colors{};
    std::array<wi::graph_frame<std::remove_const_t<decltype(graph)>, std::size_t>, 2> stack{};
    unsigned order = 0;
    auto const observe = [&](wi::visit_phase phase, std::size_t vertex,
                             auto const*) -> result<bool> {
        if (phase == wi::visit_phase::enter) {
            order = (10 * order) + static_cast<unsigned>(vertex + 1);
        }
        return true;
    };
    auto const visited =
        wi::visit_graph(graph, tree.root(), colors.data(), observe, std::span(stack));
    BOOST_TEST(visited && visited->expansions == 3 && visited->edges == 2 && order == 213);
    BOOST_TEST(
        wi::visit_graph(graph, tree.root(), colors.data(), observe, std::span(stack)).error() ==
        error::invalid_state);
}

// Forest coordinates and postorder labels use different numbering spaces.
using position = wi::forest_position;
using stump = wi::forest_stump<unsigned>;
using claim = wi::forest_claim<unsigned>;
using witness = wi::forest_witness<unsigned>;
using ledger = std::array<wi::forest_cell<unsigned>, 8>;
constexpr position first_leaf{.height = 0, .offset = 0};
constexpr position last_leaf{.height = 0, .offset = 3};
constexpr position second_pair{.height = 1, .offset = 1};
constexpr position full_peak{.height = 2, .offset = 0};
constexpr stump pair_state{.allocated = 2, .peaks = {12u}};
constexpr std::array first_claim{claim{.at = first_leaf, .value = 1}};
constexpr std::array second_leaf{2u};
constexpr witness left_witness{.targets = first_claim, .siblings = second_leaf};

void test_forest_decode() {
    BOOST_TEST(wi::forest_decode(2, 5) == second_pair);
    BOOST_TEST(wi::forest_decode(2, 7).error() == error::invalid_parameters);
}

void test_forest_encode() {
    BOOST_TEST(wi::forest_encode(3, second_pair) == 9u);
    BOOST_TEST(wi::forest_encode(1, second_pair).error() == error::invalid_parameters);
}

void test_forest_workspace() {
    BOOST_TEST(wi::forest_workspace(1, 2, 3, 4, 5) == 156u);
    BOOST_TEST(wi::forest_workspace(0, 0, 0, 0, limit).error() == error::overflow);
}

void test_append_forest() {
    stump state{.allocated = 1, .peaks = {1u}};
    BOOST_TEST(wi::append_forest(state, 2u, reject).error() == error::stale);
    BOOST_TEST(state.allocated == 1 && state.peaks[0] == 1u);
    BOOST_TEST(wi::append_forest(state, 2u, join));
    BOOST_TEST(state == pair_state);
}

void test_append_forest_range_iterators() {
    stump state{};
    BOOST_TEST(wi::append_forest_range(state, leaves.begin(), leaves.end(), reject).error() ==
               error::stale);
    BOOST_TEST(state.allocated == 1 && state.peaks[0] == 1u);
    BOOST_TEST(wi::append_forest_range(state, std::counted_iterator(leaves.begin() + 1, 1),
                                       std::default_sentinel, join));
    BOOST_TEST(state == pair_state);
}

void test_append_forest_range_range() {
    stump state{};
    auto const twice = [](unsigned value) { return 2 * value; };
    BOOST_TEST(wi::append_forest_range(state, three, join, twice));
    BOOST_TEST(state.allocated == 3 && state.peaks[0] == 24u && state.peaks[1] == 6u);
    auto const saved = state;
    BOOST_TEST(wi::append_forest_range(state, leaves, reject).error() == error::stale);
    BOOST_TEST(state == saved);
}

void test_verify_forest_proof() {
    ledger scratch{};
    BOOST_TEST(wi::verify_forest_proof(pair_state, left_witness, scratch, join) == true);
    constexpr std::array wrong{3u};
    witness const mismatch{.targets = first_claim, .siblings = wrong};
    BOOST_TEST(wi::verify_forest_proof(pair_state, mismatch, scratch, join) == false);
    witness const short_proof{.targets = first_claim};
    BOOST_TEST(wi::verify_forest_proof(pair_state, short_proof, scratch, join).error() ==
               error::invalid_parameters);
}

void test_make_forest_proof() {
    ledger scratch{};
    std::array<unsigned, 1> output{};
    auto const read = [](position where) -> result<unsigned> {
        BOOST_TEST(where.height == 0 && where.offset == 1);
        return 2u;
    };
    BOOST_TEST(wi::make_forest_proof(pair_state, first_claim, scratch, output, read, join) == 1u);
    BOOST_TEST(output == second_leaf);
    BOOST_TEST(wi::make_forest_proof(pair_state, first_claim, scratch, {}, read, join).error() ==
               error::insufficient_capacity);
}

void test_update_forest() {
    constexpr std::array addition{3u};
    constexpr std::array<std::size_t, 1> keep{0};
    constexpr std::array<std::size_t, 1> outside{1};
    ledger scratch{};
    constexpr witness retained{};
    auto const changed =
        wi::update_forest(pair_state, left_witness, addition, retained, keep, scratch, join);
    BOOST_TEST(changed && changed->after.allocated == 3 && changed->after.peaks[0] == 2u &&
               changed->after.peaks[1] == 3u);
    BOOST_TEST(
        wi::update_forest(pair_state, left_witness, addition, retained, outside, scratch, join)
            .error() == error::invalid_parameters);
}

void test_mmr_encode() {
    BOOST_TEST(wi::mmr_encode(4, full_peak, wi::mmr_base::one) == 7u);
    BOOST_TEST(wi::mmr_encode(3, full_peak, wi::mmr_base::one).error() ==
               error::invalid_parameters);
}

void test_mmr_decode() {
    BOOST_TEST(wi::mmr_decode(4, 5, wi::mmr_base::zero) == second_pair);
    BOOST_TEST(wi::mmr_decode(4, 0, wi::mmr_base::one).error() == error::invalid_parameters);
}

void test_mmr_ancestor() {
    auto const common = wi::mmr_ancestor(4, first_leaf, last_leaf);
    BOOST_TEST(common && *common == full_peak);
    auto const separate = wi::mmr_ancestor(3, first_leaf, {.height = 0, .offset = 2});
    BOOST_TEST(separate && !*separate);
    BOOST_TEST(wi::mmr_ancestor(3, first_leaf, last_leaf).error() == error::invalid_parameters);
}

// Sequence reads use row and offset. Log reads use contiguous leaf intervals.
result<unsigned> read_level(std::size_t height, std::size_t offset) {
    if (height == 0 && offset < leaves.size()) {
        return leaves[offset];
    }
    if (height == 1 && offset < 2) {
        return offset == 0 ? 12u : 34u;
    }
    return error::missing_node;
}

constexpr wi::range_request right_range{.base = 0, .index = 2, .length = 2, .proof_layers = 1};
constexpr wi::range_request unaligned{.base = 0, .index = 1, .length = 2, .proof_layers = 1};
constexpr std::array range_response{3u, 4u, 12u};

void test_inclusion_size() {
    BOOST_TEST_EQ(wi::inclusion_size(0), 0u);
    BOOST_TEST_EQ(wi::inclusion_size(1), 0u);
    BOOST_TEST_EQ(wi::inclusion_size(4), 2u);
    BOOST_TEST_EQ(wi::inclusion_size(5), 3u);
}

void test_make_inclusion_proof() {
    std::array<unsigned, 2> output{};
    BOOST_TEST(wi::make_inclusion_proof(2, 3, read_level, std::span(output)) == 2u);
    BOOST_TEST((output == std::array{3u, 12u}));
    BOOST_TEST(wi::make_inclusion_proof(3, 3, read_level, std::span(output)).error() ==
               error::invalid_parameters);
}

void test_verify_inclusion() {
    constexpr std::array path{3u, 12u};
    constexpr std::array wrong_duplicate{4u, 12u};
    BOOST_TEST(wi::verify_inclusion(153u, 3u, 2, 3, path, parent) == true);
    BOOST_TEST(wi::verify_inclusion(154u, 3u, 2, 3, path, parent) == false);
    BOOST_TEST(wi::verify_inclusion(153u, 3u, 2, 3, wrong_duplicate, parent).error() ==
               error::conflict);
}

void test_range_proof_size() {
    BOOST_TEST(wi::range_proof_size(right_range, 2) == 3u);
    BOOST_TEST(wi::range_proof_size(unaligned, 2).error() == error::invalid_parameters);
}

void test_make_range_proof() {
    std::array<unsigned, 3> output{};
    BOOST_TEST(wi::make_range_proof(right_range, 2, read_level, std::span(output)) == 3u);
    BOOST_TEST(output == range_response);
    BOOST_TEST(
        wi::make_range_proof(right_range, 2, read_level, std::span(output).first(2)).error() ==
        error::insufficient_capacity);
}

void test_verify_range_proof() {
    BOOST_TEST(wi::verify_range_proof(154u, 2, right_range, right_range, range_response, parent) ==
               true);
    BOOST_TEST(wi::verify_range_proof(155u, 2, right_range, right_range, range_response, parent) ==
               false);
    BOOST_TEST(
        wi::verify_range_proof(154u, 2, right_range, unaligned, range_response, parent).error() ==
        error::invalid_parameters);
}

constexpr wi::log_interval suffix{.first = 2, .last = 4};
constexpr wi::log_interval misaligned{.first = 1, .last = 3};
constexpr std::array left_subtree{12u};
constexpr std::array right_subtree{34u};

result<unsigned> read_interval(std::size_t first, std::size_t count) {
    if (count == 2 && (first == 0 || first == 2)) {
        return first == 0 ? 12u : 34u;
    }
    return error::missing_node;
}

void test_consistency_size_interval() {
    BOOST_TEST(wi::consistency_size(suffix, 4) == 1u);
    BOOST_TEST(wi::consistency_size(misaligned, 4).error() == error::invalid_parameters);
}

void test_consistency_size_prefix() {
    BOOST_TEST(wi::consistency_size(2, 4) == 1u);
    BOOST_TEST(wi::consistency_size(3, 2).error() == error::invalid_parameters);
}

void test_make_consistency_proof_interval() {
    std::array<unsigned, 1> output{};
    BOOST_TEST(wi::make_consistency_proof(suffix, 4, read_interval, std::span(output)) == 1u);
    BOOST_TEST(output == left_subtree);
    BOOST_TEST(
        wi::make_consistency_proof(misaligned, 4, read_interval, std::span(output)).error() ==
        error::invalid_parameters);
}

void test_make_consistency_proof_prefix() {
    std::array<unsigned, 1> output{};
    BOOST_TEST(wi::make_consistency_proof(2, 4, read_interval, std::span(output)) == 1u);
    BOOST_TEST(output == right_subtree);
    BOOST_TEST(
        wi::make_consistency_proof(2, 4, read_interval, std::span(output).first(0)).error() ==
        error::insufficient_capacity);
}

void test_verify_consistency_interval() {
    BOOST_TEST(wi::verify_consistency(34u, suffix, 154u, 4, left_subtree, join) == true);
    BOOST_TEST(wi::verify_consistency(34u, suffix, 153u, 4, left_subtree, join) == false);
    BOOST_TEST(wi::verify_consistency(34u, suffix, 154u, 4, {}, join).error() ==
               error::invalid_parameters);
}

void test_verify_consistency_prefix() {
    BOOST_TEST(wi::verify_consistency(12u, 2, 154u, 4, right_subtree, join) == true);
    BOOST_TEST(wi::verify_consistency(11u, 2, 154u, 4, right_subtree, join) == false);
    BOOST_TEST(wi::verify_consistency(12u, 2, 154u, 4, right_subtree, reject).error() ==
               error::stale);
}

using record = wi::proof_node<unsigned>;
using proof = wi::multiproof_view<unsigned>;
constexpr wi::proof_context original{.shape = wi::perfect_tree(4), .domain = 7, .generation = 1};
constexpr wi::proof_context revised{.shape = wi::perfect_tree(4), .domain = 7, .generation = 2};
constexpr std::array left_target{record{.position = 0, .value = 1}};
constexpr std::array left_path{
    record{.position = 2, .value = 2},
    record{.position = 5, .value = 34},
};
constexpr std::array right_target{record{.position = 6, .value = 4}};
constexpr std::array right_path{
    record{.position = 1, .value = 12},
    record{.position = 4, .value = 3},
};
constexpr std::array endpoints{left_target[0], right_target[0]};
constexpr std::array interior{left_path[0], right_path[1]};
constexpr proof left_proof{.context = original, .targets = left_target, .siblings = left_path};
constexpr proof right_proof{.context = original, .targets = right_target, .siblings = right_path};
constexpr proof merged{.context = original, .targets = endpoints, .siblings = interior};
constexpr std::array replacement{record{.position = 0, .value = 9}};

void check_records(result<proof> const& actual, proof expected) {
    BOOST_TEST(actual.has_value());
    if (actual) {
        BOOST_TEST(actual->context == expected.context);
        BOOST_TEST(std::ranges::equal(actual->targets, expected.targets));
        BOOST_TEST(std::ranges::equal(actual->siblings, expected.siblings));
    }
}

void test_multiproof_capacity() {
    BOOST_TEST_EQ(wi::multiproof_capacity(wi::perfect_tree(4)), 4u);
    BOOST_TEST_EQ(wi::multiproof_capacity(wi::perfect_tree(3)), 0u);
}

void test_make_multiproof() {
    auto read = [](std::size_t index) -> result<unsigned> {
        constexpr std::array inorder{1u, 12u, 2u, 154u, 3u, 34u, 4u};
        return inorder.at(index);
    };
    constexpr std::array<std::size_t, 2> reversed{6, 0};
    std::array<record, 4> output{};
    check_records(wi::make_multiproof(original, reversed, read, std::span(output)), merged);
    BOOST_TEST(
        wi::make_multiproof(original, reversed, read, std::span(output).first<3>()).error() ==
        error::insufficient_capacity);
}

void test_validate_multiproof() {
    BOOST_TEST(wi::validate_multiproof(original, left_proof));
    BOOST_TEST(wi::validate_multiproof(revised, left_proof).error() == error::stale);
}

void test_verify_multiproof() {
    BOOST_TEST(wi::verify_multiproof(154u, original, left_proof, parent) == true);
    BOOST_TEST(wi::verify_multiproof(153u, original, left_proof, parent) == false);
    BOOST_TEST(wi::verify_multiproof(154u, revised, left_proof, parent).error() == error::stale);
}

void test_normalize_proof() {
    std::array repeated{left_target[0], left_target[0]};
    proof const input{.context = original, .targets = repeated, .siblings = left_path};
    std::array<record, 4> output{};
    check_records(wi::normalize_proof(original, input, std::span(output)), left_proof);
    repeated[1].value = 9;
    BOOST_TEST(wi::normalize_proof(original, input, std::span(output)).error() == error::conflict);
}

void test_merge_proofs() {
    std::array<record, 4> output{};
    check_records(
        wi::merge_proofs(154u, original, left_proof, right_proof, parent, std::span(output)),
        merged);
    BOOST_TEST(wi::merge_proofs(154u, original, left_proof, right_proof, parent,
                                std::span(output).first<3>())
                   .error() == error::insufficient_capacity);
}

void test_extract_proof() {
    constexpr std::array<std::size_t, 1> selected{6};
    constexpr std::array<std::size_t, 1> missing{2};
    std::array<record, 3> output{};
    check_records(wi::extract_proof(154u, original, merged, selected, parent, std::span(output)),
                  right_proof);
    BOOST_TEST(
        wi::extract_proof(154u, original, merged, missing, parent, std::span(output)).error() ==
        error::missing_node);
}

void test_verify_update() {
    BOOST_TEST(wi::verify_update(154u, 954u, original, left_proof, replacement, parent) == true);
    BOOST_TEST(wi::verify_update(154u, 154u, original, left_proof, replacement, parent) == false);
    BOOST_TEST(wi::verify_update(154u, 954u, original, left_proof, {}, parent).error() ==
               error::invalid_parameters);
}

void test_update_proof() {
    constexpr std::array new_path{record{.position = 1, .value = 92}, right_path[1]};
    proof const expected{.context = revised, .targets = right_target, .siblings = new_path};
    std::array<record, 4> work{};
    std::array<record, 3> output{};
    check_records(wi::update_proof(154u, 954u, original, revised, right_proof, left_proof,
                                   replacement, parent, std::span(work), std::span(output)),
                  expected);
    BOOST_TEST(wi::update_proof(154u, 954u, original, original, right_proof, left_proof,
                                replacement, parent, std::span(work), std::span(output))
                   .error() == error::stale);
}

constexpr wi::lsb_path<2> read_bit{};
constexpr wi::lsb_path<2>::key_type zero_key{};
constexpr std::array path{2u, 34u};

result<unsigned> zero(std::size_t /*height*/) {
    return 0u;
}

void test_sparse_storage_size() {
    BOOST_TEST(wi::sparse_storage_size<2>(4) == 7u);
    BOOST_TEST(wi::sparse_storage_size<2>(5).error() == error::invalid_parameters);
}

void test_verify_sparse_inclusion() {
    BOOST_TEST(wi::verify_sparse_inclusion<2>(154u, zero_key, 1u, path, read_bit, zero, parent) ==
               true);
    BOOST_TEST(wi::verify_sparse_inclusion<2>(154u, zero_key, 2u, path, read_bit, zero, parent) ==
               false);
    BOOST_TEST(
        wi::verify_sparse_inclusion<2>(154u, zero_key, 0u, path, read_bit, zero, parent).error() ==
        error::invalid_parameters);
}

void test_verify_sparse_absence() {
    BOOST_TEST(wi::verify_sparse_absence<2>(54u, zero_key, path, read_bit, zero, parent) == true);
    BOOST_TEST(wi::verify_sparse_absence<2>(154u, zero_key, path, read_bit, zero, parent) == false);
    BOOST_TEST(wi::verify_sparse_absence<2>(54u, zero_key, {}, read_bit, zero, parent).error() ==
               error::invalid_parameters);
}

void test_verify_sparse_update() {
    BOOST_TEST(wi::verify_sparse_update<2>(154u, 54u, zero_key, 1u, 0u, path, read_bit, parent) ==
               true);
    BOOST_TEST(wi::verify_sparse_update<2>(154u, 154u, zero_key, 1u, 0u, path, read_bit, parent) ==
               false);
    BOOST_TEST(
        wi::verify_sparse_update<2>(154u, 54u, zero_key, 1u, 0u, {}, read_bit, parent).error() ==
        error::invalid_parameters);
}

void test_compress_sparse_proof() {
    constexpr std::array siblings{2u, 0u};
    std::array<unsigned, 1> explicit_nodes{};
    std::array<std::uint8_t, 1> bitmap{};
    BOOST_TEST(
        (wi::compress_sparse_proof<2, unsigned>(siblings, explicit_nodes, bitmap, zero) == 1u));
    BOOST_TEST_EQ(explicit_nodes[0], 2u);
    BOOST_TEST_EQ(bitmap[0], 2u);
    BOOST_TEST(
        (wi::compress_sparse_proof<2, unsigned>(path, explicit_nodes, bitmap, zero).error() ==
         error::insufficient_capacity));
}

void test_expand_sparse_proof() {
    constexpr std::array explicit_nodes{2u};
    std::array<std::uint8_t, 1> bitmap{2};
    std::array<unsigned, 2> output{};
    BOOST_TEST((wi::expand_sparse_proof<2, unsigned>(explicit_nodes, bitmap, output, zero)));
    BOOST_TEST_EQ(output[0], 2u);
    BOOST_TEST_EQ(output[1], 0u);
    bitmap[0] = 4;
    BOOST_TEST(
        (wi::expand_sparse_proof<2, unsigned>(explicit_nodes, bitmap, output, zero).error() ==
         error::invalid_parameters));
}

constexpr wi::radix_key<1> malformed{.bits = 9};
constexpr std::array<std::string_view, 3> words{"a", "ab", "b"};
constexpr auto dictionary = wi::make_static_trie<words>();

void test_common_prefix_length() {
    BOOST_TEST(wi::common_prefix_length("abc"sv, "abd"sv) == 21u);
    BOOST_TEST(wi::common_prefix_length("abc"sv, "abd"sv, wi::low_bit_first{}) == 16u);
    BOOST_TEST(wi::common_prefix_length(malformed, ""sv).error() == error::invalid_parameters);
}

void test_starts_with() {
    BOOST_TEST(wi::starts_with("a\0b"sv, "a\0"sv) == true);
    BOOST_TEST(wi::starts_with("a"sv, "a\0"sv) == false);
    BOOST_TEST(wi::starts_with("a"sv, malformed).error() == error::invalid_parameters);
}

void test_compare_keys() {
    BOOST_TEST(wi::compare_keys("a"sv, "ab"sv) == -1);
    BOOST_TEST(wi::compare_keys("ab"sv, "ab"sv) == 0);
    BOOST_TEST(wi::compare_keys("b"sv, "ab"sv) == 1);
    BOOST_TEST(wi::compare_keys(malformed, "a"sv).error() == error::invalid_parameters);
}

void test_find() {
    auto tree = dictionary.view();
    auto const* match = wi::find(tree, "ab");
    BOOST_TEST(match && *match == 1);
    BOOST_TEST(wi::find(tree, "abc") == nullptr);
}

void test_longest_prefix() {
    auto tree = dictionary.view();
    auto const* match = wi::longest_prefix(tree, "abc");
    BOOST_TEST(match && *match == 1);
    BOOST_TEST(wi::longest_prefix(tree, "z") == nullptr);
}

void test_common_prefixes() {
    auto tree = dictionary.view();
    constexpr std::array<std::size_t, 2> expected{0, 1};
    BOOST_TEST(std::ranges::equal(wi::common_prefixes(tree, "abc"), expected));
    BOOST_TEST_EQ(std::ranges::distance(wi::common_prefixes(tree, "z")), 0);
}

void test_prefix_range() {
    auto tree = dictionary.view();
    constexpr std::array<std::size_t, 2> expected{0, 1};
    BOOST_TEST(std::ranges::equal(wi::prefix_range(tree, "a"), expected));
    BOOST_TEST_EQ(std::ranges::distance(wi::prefix_range(tree, "abc")), 0);
}

void test_for_each_with_prefix() {
    struct collector {
        std::size_t value = 0;

        void operator()(std::size_t id) { value = (10 * value) + id + 1; }
    };

    auto tree = dictionary.view();
    BOOST_TEST_EQ(wi::for_each_with_prefix(tree, "a", collector{}).value, 12u);
    BOOST_TEST_EQ(wi::for_each_with_prefix(tree, "z", collector{}).value, 0u);
}

void test_required_levels() {
    BOOST_TEST_EQ(wi::required_levels(std::size_t{0}), 0u);
    BOOST_TEST_EQ(wi::required_levels(std::size_t{7}), 3u);
    BOOST_TEST_EQ(wi::required_levels(std::size_t{8}), 4u);
}

template <class Count>
concept wider_counter = requires(Count count) { wi::required_levels<Count>(count); };

void test_required_levels_wide() {
#if SIZE_MAX < UINT64_MAX
    static_assert(wider_counter<std::uint64_t>);
    BOOST_TEST_EQ(wi::required_levels<std::uint64_t>(std::uint64_t{1} << 40u), 41u);
    BOOST_TEST_EQ(wi::required_levels<std::uint64_t>(0), 0u);
#else
    static_assert(!wider_counter<std::uint64_t>);
#endif
}

void test_dense_storage_size() {
    BOOST_TEST(wi::dense_storage_size(3) == 7u);
    BOOST_TEST(wi::dense_storage_size(0).error() == error::invalid_parameters);
}

void test_diff_dense() {
    std::array<wi::dense_slot<unsigned>, 1> original_nodes{};
    std::array<wi::dense_slot<unsigned>, 1> changed_nodes{};
    auto before = wi::dense_tree<unsigned>::bind(1, original_nodes);
    auto after = wi::dense_tree<unsigned>::bind(1, changed_nodes);
    BOOST_TEST(before && after);
    if (!before || !after) {
        return;
    }
    BOOST_TEST(before->update_leaf(0, 1u));
    BOOST_TEST(after->update_leaf(0, 9u));
    unsigned calls = 0;
    auto const sink = [&](std::size_t ordinal, unsigned value) -> result<void> {
        ++calls;
        BOOST_TEST(ordinal == 0 && value == 9);
        return {};
    };
    BOOST_TEST(wi::diff<unsigned>(before->view(), after->view(), sink) == 1u && calls == 1);
    auto const stop = [](std::size_t, unsigned) -> result<void> { return error::stale; };
    BOOST_TEST(wi::diff<unsigned>(before->view(), after->view(), stop).error() == error::stale);
}

void test_compressed_storage_size() {
    BOOST_TEST(wi::compressed_storage_size<3>(2) == 5u);
    BOOST_TEST(wi::compressed_storage_size<3>(9).error() == error::invalid_parameters);
}

void test_compressed_checkpoint_size() {
    using every_two = wi::checkpoint_interval<2>;
    BOOST_TEST((wi::compressed_checkpoint_size<8, every_two>(2) == 6u));
    BOOST_TEST(
        (wi::compressed_checkpoint_size<8, every_two>(257).error() == error::invalid_parameters));
}

void test_compressed_storage_bytes() {
    using rows = wi::compressed_sparse_aos<unsigned, 3, std::uint16_t, std::uint8_t>;
    constexpr auto bytes =
        sizeof(rows::slot_type) + (2 * sizeof(wi::compressed_checkpoint<unsigned>));
    BOOST_TEST(wi::compressed_storage_bytes<rows>(1, 2) == bytes);
    BOOST_TEST(wi::compressed_storage_bytes<rows>(1, limit).error() == error::overflow);
}

void test_make_radix_key() {
    auto key = wi::make_radix_key<2>("a\0"sv);
    BOOST_TEST(key && key->bits == 16 && key->data[0] == 'a' && key->data[1] == 0);
    BOOST_TEST(wi::make_radix_key<2>("a\0b"sv).error() == error::insufficient_capacity);
}

void test_radix_capacity() {
    BOOST_TEST(wi::radix_capacity<std::uint8_t>(128) == 255u);
    BOOST_TEST(wi::radix_capacity<std::uint8_t>(129).error() == error::overflow);
}

void test_succinct_workspace_size() {
    BOOST_TEST(wi::succinct_workspace_size(3) == 12u);
    BOOST_TEST(wi::succinct_workspace_size(limit).error() == error::overflow);
}

void test_succinct_requirements() {
    std::array<std::size_t, 12> work{};
    auto sizes = wi::succinct_requirements(words, work);
    BOOST_TEST(sizes && sizes->labels == 3 && sizes->records == 3 && sizes->tails == 0);
    BOOST_TEST(wi::succinct_requirements(words, std::span(work).first<11>()).error() ==
               error::insufficient_capacity);
}

void test_make_static_trie() {
    static constexpr auto image = wi::make_static_trie<words, true>();
    static_assert(image.view().size() == 3);
    static_assert(*image.view().find("ab") == 1);
    static_assert(image.view().find("x") == nullptr);
}

void test_category() {
    BOOST_TEST(wi::category().name() == "webcpp.intrusive"sv);
    BOOST_TEST(&wi::category() == &wi::category());
}

void test_make_error_code() {
    auto const code = wi::make_error_code(error::stale);
    BOOST_TEST_EQ(code.value(), std::to_underlying(error::stale));
    BOOST_TEST(code.category() == wi::category());
    BOOST_TEST(code.message() == "stale snapshot"sv);
}

template <class Tree>
concept accepts_temporary = requires(Tree&& tree) { wi::as_graph(std::move(tree)); };

void test_as_graph_perfect() {
    static_assert(!accepts_temporary<wi::perfect_tree>);
    wi::perfect_tree const tree(2);
    auto const graph = wi::as_graph(tree);
    BOOST_TEST_EQ(out_degree(0, graph), 0u);
    BOOST_TEST_EQ(out_degree(1, graph), 2u);
    auto const edges = out_edges(1, graph);
    BOOST_TEST(edges.first != edges.second);
    if (edges.first != edges.second) {
        BOOST_TEST_EQ(source(*edges.first, graph), 1u);
        BOOST_TEST_EQ(target(*edges.first, graph), 0u);
    }
}

void test_as_graph_linked() {
    struct item : boost::intrusive::bs_set_base_hook<> {};

    static_assert(!accepts_temporary<wi::linked_tree<item>>);
    item root;
    item child;
    wi::linked_tree<item> tree;
    BOOST_TEST(tree.link_root(root));
    BOOST_TEST(tree.link(root, wi::child_side::right, child));
    auto const graph = wi::as_graph(tree);
    BOOST_TEST_EQ(out_degree(&root, graph), 1u);
    BOOST_TEST_EQ(out_degree(&child, graph), 0u);
    auto const edges = out_edges(&root, graph);
    BOOST_TEST(edges.first != edges.second);
    if (edges.first != edges.second) {
        BOOST_TEST(source(*edges.first, graph) == &root);
        BOOST_TEST(target(*edges.first, graph) == &child);
    }
}

void test_linked_graph_adl() {
    std::array<wi::graph_vertex, 2> entries;
    wi::graph_edge edge;
    wi::linked_graph graph;
    BOOST_TEST(graph.bind(entries));
    BOOST_TEST(graph.connect(0, 1, edge));
    BOOST_TEST_EQ(num_vertices(graph), 2u);
    auto const nodes = vertices(graph);
    BOOST_TEST_EQ(std::distance(nodes.first, nodes.second), 2);
    BOOST_TEST_EQ(out_degree(0, graph), 1u);
    BOOST_TEST_EQ(in_degree(1, graph), 1u);
    BOOST_TEST_EQ(degree(0, graph), 1u);
    auto const outgoing = out_edges(0, graph);
    auto const incoming = in_edges(1, graph);
    BOOST_TEST(outgoing.first != outgoing.second && *outgoing.first == &edge);
    BOOST_TEST(incoming.first != incoming.second && *incoming.first == &edge);
    BOOST_TEST_EQ(source(&edge, graph), 0u);
    BOOST_TEST_EQ(target(&edge, graph), 1u);
}
}  // namespace

int main() {
    return webcpp::test::checked_main([] {
        test_append_external();
        test_append_bound();
        test_append_range_external_iterators();
        test_append_range_external_range();
        test_append_range_bound_iterators();
        test_append_range_bound_range();
        test_append_range_history_iterators();
        test_append_range_history_range();
        test_assign_range();
        test_compute_root_external_iterators();
        test_compute_root_external_range();
        test_compute_root_bound_iterators();
        test_compute_root_bound_range();
        test_root_external();
        test_root_bound();
        test_diff();
        test_fold_hashes();
        test_for_each_out_edge();
        test_visit_graph();
        test_forest_decode();
        test_forest_encode();
        test_forest_workspace();
        test_append_forest();
        test_append_forest_range_iterators();
        test_append_forest_range_range();
        test_verify_forest_proof();
        test_make_forest_proof();
        test_update_forest();
        test_mmr_encode();
        test_mmr_decode();
        test_mmr_ancestor();
        test_inclusion_size();
        test_make_inclusion_proof();
        test_verify_inclusion();
        test_range_proof_size();
        test_make_range_proof();
        test_verify_range_proof();
        test_consistency_size_interval();
        test_consistency_size_prefix();
        test_make_consistency_proof_interval();
        test_make_consistency_proof_prefix();
        test_verify_consistency_interval();
        test_verify_consistency_prefix();
        test_multiproof_capacity();
        test_make_multiproof();
        test_validate_multiproof();
        test_verify_multiproof();
        test_normalize_proof();
        test_merge_proofs();
        test_extract_proof();
        test_verify_update();
        test_update_proof();
        test_sparse_storage_size();
        test_verify_sparse_inclusion();
        test_verify_sparse_absence();
        test_verify_sparse_update();
        test_compress_sparse_proof();
        test_expand_sparse_proof();
        test_common_prefix_length();
        test_starts_with();
        test_compare_keys();
        test_find();
        test_longest_prefix();
        test_common_prefixes();
        test_prefix_range();
        test_for_each_with_prefix();
        test_required_levels();
        test_required_levels_wide();
        test_dense_storage_size();
        test_diff_dense();
        test_compressed_storage_size();
        test_compressed_checkpoint_size();
        test_compressed_storage_bytes();
        test_make_radix_key();
        test_radix_capacity();
        test_succinct_workspace_size();
        test_succinct_requirements();
        test_make_static_trie();
        test_category();
        test_make_error_code();
        test_as_graph_perfect();
        test_as_graph_linked();
        test_linked_graph_adl();
    });
}
