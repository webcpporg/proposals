// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// COV-006. The driver and the measured functions are separate translation units.
#include <webcpp/intrusive/algorithm/fold_hashes.hpp>
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/multiproof.hpp>
#include <webcpp/intrusive/bucket_tree.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/graph.hpp>
#include <webcpp/intrusive/mmr.hpp>
#include <webcpp/intrusive/snapshot.hpp>
#include <webcpp/intrusive/succinct.hpp>

#include <array>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace wi = webcpp::intrusive;
using boost::system::result;
using size_type = std::size_t;
using stump = wi::forest_stump<unsigned>;
using witness = wi::forest_witness<unsigned>;
using scratch = std::array<wi::forest_cell<unsigned>, 8>;
using frames = std::array<wi::fold_frame<unsigned, unsigned>, 2>;
constexpr auto invalid_size = std::numeric_limits<size_type>::max();

extern "C" {
size_type paired_indices(size_type extent, size_type index);
bool equal_peaks(stump const& first, stump const& second);
size_type plan_dictionary(std::span<std::string_view const> keys, std::span<size_type> work);
size_type work_words(size_type count);
size_type packed_links(size_type count);
size_type dense_links(size_type count);
size_type ancestor(size_type extent, size_type left, size_type right);
bool insert_edge(wi::linked_graph& graph, wi::graph_edge& edge, size_type target);
bool insert_leaf(wi::snapshot_pool<unsigned>& pool, unsigned value);
bool add_history(wi::mmr<unsigned>& tree, unsigned value);
bool verify_peak(stump const& state, witness const& proof, scratch& storage);
bool verify_cover(unsigned root, wi::multiproof_view<unsigned> const& proof);
bool extend_peak(stump const& state, unsigned value, scratch& storage, unsigned& output);
unsigned fold_children(frames& stack, unsigned count);
}

#ifdef WEBCPP_TEST_DRIVER
int main() {
    if (work_words(9) != 36 || work_words(invalid_size) != invalid_size || packed_links(9) != 8 ||
        dense_links(9) != 2304 || packed_links(65536) != invalid_size || packed_links(0) != 0 ||
        ancestor(4, 0, 6) != 3 || ancestor(4, 0, 7) != invalid_size) {
        return 1;
    }
    std::array<wi::graph_vertex, 2> vertices{};
    wi::graph_edge edge;
    wi::linked_graph graph;
    if (!graph.bind(vertices) || !insert_edge(graph, edge, 1) || insert_edge(graph, edge, 1)) {
        return 2;
    }
    std::array<wi::snapshot_slot<unsigned>, 1> slots{};
    wi::snapshot_pool<unsigned> pool(slots);
    if (!insert_leaf(pool, 0) || insert_leaf(pool, 1)) {
        return 3;
    }
    std::array<std::optional<unsigned>, 3> history{};
    wi::mmr<unsigned> tree(history);
    if (!add_history(tree, 1) || !add_history(tree, 2) || history[2] != 12 ||
        add_history(tree, 3)) {
        return 4;
    }
    constexpr stump pair_state{.allocated = 2, .peaks = {12u}};
    constexpr stump singleton{.allocated = 1, .peaks = {1u}};
    constexpr std::array first{wi::forest_claim<unsigned>{{0, 0}, 1}};
    constexpr std::array second{2u};
    scratch storage{};
    unsigned peak = 0;
    if (!verify_peak(pair_state, {first, second}, storage) ||
        !extend_peak(singleton, 2, storage, peak) || peak != 12) {
        return 5;
    }
    constexpr std::array leaves{wi::proof_node<unsigned>{0, 1}};
    constexpr std::array siblings{wi::proof_node<unsigned>{2, 2}};
    wi::multiproof_view<unsigned> const proof{{wi::perfect_tree(2), 1, 1}, leaves, siblings};
    if (!verify_cover(12, proof) || verify_cover(21, proof)) {
        return 6;
    }
    constexpr std::array words{std::string_view("a"), std::string_view("abc")};
    std::array<size_type, 8> work{};
    if (paired_indices(4, 3) != (1u ^ 5u) || paired_indices(4, 2) != invalid_size ||
        !equal_peaks(pair_state, pair_state) || equal_peaks(pair_state, singleton) ||
        plan_dictionary(words, work) != 3 || plan_dictionary(words, {}) != invalid_size) {
        return 8;
    }
    frames stack{};
    return fold_children(stack, 7) == 7 && !stack[0] && !stack[1] ? 0 : 7;
}
#else
namespace {
template <class Shape>
size_type paired(Shape shape, size_type index) {
    if constexpr (requires { shape.children(index); }) {
        auto const links = shape.children(index);
        return links ? links->left ^ links->right : invalid_size;
    } else {
        auto const left = shape.left(index);
        auto const right = shape.right(index);
        return left && right ? *left ^ *right : invalid_size;
    }
}
}  // namespace

size_type paired_indices(size_type extent, size_type index) {
    return paired(wi::perfect_tree(extent), index);
}

bool equal_peaks(stump const& first, stump const& second) {
    return first == second;
}

size_type plan_dictionary(std::span<std::string_view const> keys, std::span<size_type> work) {
    auto const plan = wi::succinct_requirements(keys, work, false);
    return plan ? plan->labels : invalid_size;
}

size_type work_words(size_type count) {
    auto const size = wi::succinct_workspace_size(count);
    return size ? *size : invalid_size;
}

size_type packed_links(size_type count) {
    using store = wi::bucket_arena<unsigned, std::uint16_t>;
    auto const size = wi::basic_burst_trie<unsigned, 8, wi::storage<store>>::requirements(count);
    return size ? size->links : invalid_size;
}

size_type dense_links(size_type count) {
    using layout = wi::node_layout<wi::dense_byte_layout>;
    auto const size = wi::basic_hat_trie<unsigned, 8, layout>::requirements(count);
    return size ? size->links : invalid_size;
}

size_type ancestor(size_type extent, size_type left, size_type right) {
    return wi::perfect_tree(extent).lca(left, right).value_or(invalid_size);
}

bool insert_edge(wi::linked_graph& graph, wi::graph_edge& edge, size_type target) {
    return graph.connect(0, target, edge).has_value();
}

bool insert_leaf(wi::snapshot_pool<unsigned>& pool, unsigned value) {
    return pool.leaf(value).has_value();
}

namespace {
struct ordered {
    result<unsigned> operator()(unsigned left, unsigned right) const { return (left * 10) + right; }

    result<unsigned> operator()(std::uint64_t /*position*/, unsigned left, unsigned right) const {
        return (*this)(left, right);
    }
};
}  // namespace

bool add_history(wi::mmr<unsigned>& tree, unsigned value) {
    return tree.append(value, ordered{}).has_value();
}

bool verify_peak(stump const& state, witness const& proof, scratch& storage) {
    return wi::verify_forest_proof(state, proof, storage, ordered{}) == true;
}

bool verify_cover(unsigned root, wi::multiproof_view<unsigned> const& proof) {
    return wi::verify_multiproof(root, proof.context, proof, ordered{}) == true;
}

bool extend_peak(stump const& state, unsigned value, scratch& storage, unsigned& output) {
    constexpr witness empty{};
    auto const batch = wi::update_forest(state, empty, {&value, 1}, empty,
                                         std::span<size_type const>{}, storage, ordered{});
    if (!batch) {
        return false;
    }
    auto const& peak = batch->after.peaks[0];
    if (!peak) {
        return false;
    }
    output = *peak;
    return true;
}

unsigned fold_children(frames& stack, unsigned count) {
    auto child = [count](unsigned node, size_type ordinal) -> result<std::optional<unsigned>> {
        if (node == 0 && ordinal < count) {
            return 1u;
        }
        return std::nullopt;
    };
    auto start = [](unsigned node) -> result<unsigned> { return node; };
    auto add = [](unsigned& sum, unsigned next) -> result<void> {
        sum += next;
        return {};
    };
    auto const finish = [](unsigned, unsigned sum) -> result<unsigned> { return sum; };
    auto const emit = [](unsigned, unsigned) -> result<void> { return {}; };
    auto const folded = wi::fold_hashes(0u, child, start, add, finish, emit, std::span(stack));
    return folded ? *folded : 0;
}
#endif
