// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Canonical ordered covers of multiple leaves in perfect binary trees. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_MULTIPROOF_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_MULTIPROOF_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/geometry.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {
/**
 Identifies the tree geometry, commitment rules and snapshot used by a proof.

 The verifier obtains the expected context independently of the proof. These identifiers are
 compared as values. The caller is responsible for binding them to the trusted root and choosing a
 distinct domain whenever the tree or commitment rules change.
*/
struct proof_context {
    /** Perfect binary geometry giving every leaf and parent its in-order position. */
    perfect_tree shape{0};
    /** Application-defined identity of the tree, commitment scheme and rule version. */
    std::uint64_t domain{};
    /** Identifier of this snapshot, unique among generations of the same domain. */
    std::uint64_t generation{};

    /**
     Compares the geometry and both application-defined identities in constant time.

     @param other_context Context associated with the other snapshot or proof.
     @return True when the leaf counts, domains and generations agree. Equality alone does not
     validate a shape or authenticate a root.
    */
    [[nodiscard]] constexpr bool operator==(proof_context const& other_context) const noexcept {
        return shape.leaf_count() == other_context.shape.leaf_count() &&
               domain == other_context.domain && generation == other_context.generation;
    }
};

/**
 Associates one commitment with its in-order tree position.

 For leaf ordinal j the position is `2 * j`. Odd positions hold internal nodes. Keep the position
 and value together when reordering statements.

 @tparam T Complete commitment, including any metadata needed by the parent operation.
*/
template <class T>
struct proof_node {
    /** In-order index within the shape identified by the proof context. */
    std::size_t position;
    /** Leaf or subtree commitment at this exact index. */
    T value;
    /**
     Compares a positioned statement with another statement.

     @return True if both positions and both complete commitments compare equal.
    */
    bool operator==(proof_node const&) const = default;
};

/**
 Borrows leaf statements and the minimum set of subtrees needed to authenticate them.

 A canonical proof lists each target once. Each maximal subtree containing no target contributes
 its root once to the sibling list. Together these records cover all leaves with no overlap. For
 example, selecting both leaves of one pair needs no sibling inside that pair.

 The context is copied. Both record sequences are borrowed and must remain live and unchanged for
 the duration of every use. Constructing the view performs no validation.

 @tparam T Commitment shared by the leaf statements and boundary subtrees.
*/
template <class T>
struct multiproof_view {
    /** Declared geometry and identities to check against an independently supplied context. */
    proof_context context;
    /** Nonempty sequence of target leaves in strictly increasing in-order position. */
    std::span<proof_node<T> const> targets;
    /** Roots of the uncovered subtrees in strictly increasing in-order position. */
    std::span<proof_node<T> const> siblings;

    /**
     Counts the records borrowed by the view in constant time.

     @return The sum of the target and sibling counts. A valid cover has at most one record per
     leaf.
    */
    [[nodiscard]] constexpr std::size_t size() const noexcept {
        return targets.size() + siblings.size();
    }
};

/**
 Combines commitments at a known in-order parent position.

 The expression `combine_nodes(position, left, right)` must return `boost::system::result<T>`. The
 position identifies the destination parent. The operation must use the same commitment rules
 whenever a subtree is evaluated again.

 @tparam Parent Callable used as an lvalue with two read-only child commitments.
 @tparam T Type shared by leaves and computed parents.
*/
template <class Parent, class T>
concept positioned_parent = requires(Parent& combine_nodes, std::size_t node_index,
                                     T const& left_child, T const& right_child) {
    {
        std::invoke(combine_nodes, node_index, left_child, right_child)
    } -> std::same_as<boost::system::result<T>>;
};

namespace detail {
// Both partitions use the same order, so a split at the parent isolates each child.
/** Position at the boundary of a covered subtree. */
template <class T>
[[nodiscard]] std::size_t cut_position(std::span<proof_node<T> const> records_in,
                                       std::size_t split_index) {
    auto const cut_point = std::lower_bound(records_in.begin(), records_in.end(), split_index,
                                            [](auto const& node_record, std::size_t node_index) {
                                                return node_record.position < node_index;
                                            });
    return static_cast<std::size_t>(cut_point - records_in.begin());
}

/** Locate a witness commitment by position. */
template <class T>
[[nodiscard]] proof_node<T> const* find_record(std::span<proof_node<T> const> records_in,
                                               std::size_t node_index) {
    auto const next_slot = cut_position(records_in, node_index);
    if (next_slot == records_in.size() || records_in[next_slot].position != node_index) {
        return nullptr;
    }
    return std::addressof(records_in[next_slot]);
}

/** Reconcile two ordered boundary tables without assuming either one is complete. */
template <class T>
[[nodiscard]] boost::system::result<T> read_boundary(std::span<proof_node<T> const> first_nodes,
                                                     std::span<proof_node<T> const> second_nodes,
                                                     std::size_t node_index) {
    auto const* first_node = find_record(first_nodes, node_index);
    auto const* second_node = find_record(second_nodes, node_index);
    if (first_node && second_node && first_node->value != second_node->value) {
        return error::conflict;
    }
    if (first_node) {
        return first_node->value;
    }
    if (second_node) {
        return second_node->value;
    }
    return error::missing_node;
}

/** Reject malformed target positions before reading auxiliary nodes. */
template <class T>
[[nodiscard]] boost::system::result<void> check_targets(perfect_tree node_shape,
                                                        std::span<proof_node<T> const> leaf_nodes) {
    if (!node_shape.valid() || leaf_nodes.empty()) {
        return error::invalid_parameters;
    }
    for (std::size_t node_index = 0; node_index < leaf_nodes.size(); ++node_index) {
        auto const current_id = leaf_nodes[node_index].position;
        if (!node_shape.contains(current_id) || current_id % 2) {
            return error::invalid_parameters;
        }
        if (node_index && leaf_nodes[node_index - 1].position >= current_id) {
            return error::conflict;
        }
    }
    return {};
}

/** Enumerate uncovered siblings of the target paths. */
template <class T, class Visitor>
[[nodiscard]] boost::system::result<void> visit_boundary(perfect_tree node_shape,
                                                         std::size_t node_index,
                                                         std::span<proof_node<T> const> leaf_nodes,
                                                         Visitor& on_boundary) {
    // Every descent halves the leaf count. Retain just the unvisited right side.
    struct pending {
        std::size_t position;
        std::span<proof_node<T> const> targets;
    };

    std::array<pending, std::numeric_limits<std::size_t>::digits> right_sides{};
    std::size_t depth_count = 0;
    for (;;) {
        if (leaf_nodes.empty()) {
            if (auto const emitted = std::invoke(on_boundary, node_index); !emitted) {
                return emitted.error();
            }
        } else if (auto const child_ids = node_shape.children(node_index)) {
            auto const cut_point = cut_position(leaf_nodes, node_index);
            right_sides[depth_count++] = {child_ids->right, leaf_nodes.subspan(cut_point)};
            node_index = child_ids->left;
            leaf_nodes = leaf_nodes.first(cut_point);
            continue;
        }
        if (!depth_count) {
            return {};
        }
        auto const& next_part = right_sides[--depth_count];
        node_index = next_part.position;
        leaf_nodes = next_part.targets;
    }
}

/** Order position and value records together. */
template <class T>
void order_records(std::span<proof_node<T>> node_records) {
    auto const compare_position = [](auto const& first_record, auto const& second_record) {
        return first_record.position < second_record.position;
    };
    std::make_heap(node_records.begin(), node_records.end(), compare_position);
    std::sort_heap(node_records.begin(), node_records.end(), compare_position);
}

// The sorted target prefix is already in the output. Add each maximal sibling once.
/** Write the minimal ordered witness for the selected targets. */
template <class T, class Reader>
[[nodiscard]] boost::system::result<multiproof_view<T>> emit_cover(
    proof_context tree_context, std::size_t target_count, Reader& read_node,
    std::span<proof_node<T>> proof_output) {
    std::span<proof_node<T> const> const leaf_nodes = proof_output.first(target_count);
    if (auto const shape_result = check_targets(tree_context.shape, leaf_nodes); !shape_result) {
        return shape_result.error();
    }
    auto next_slot = target_count;
    auto include_node = [&](std::size_t node_index) -> boost::system::result<void> {
        if (next_slot == proof_output.size()) {
            return error::insufficient_capacity;
        }
        auto node_value = std::invoke(read_node, node_index);
        if (!node_value.has_value()) {
            return node_value.error();
        }
        proof_output[next_slot++] = {node_index, std::move(*node_value)};
        return {};
    };
    auto const emitted_nodes =
        visit_boundary(tree_context.shape, tree_context.shape.root(), leaf_nodes, include_node);
    if (!emitted_nodes) {
        return emitted_nodes.error();
    }
    return multiproof_view<T>{
        tree_context,
        leaf_nodes,
        proof_output.subspan(target_count, next_slot - target_count),
    };
}

/** Compute the commitment authenticated by the witness. */
template <class T, positioned_parent<T> Parent>
[[nodiscard]] boost::system::result<T> evaluate_cover(multiproof_view<T> proof_view,
                                                      std::size_t node_index,
                                                      Parent& combine_nodes) {
    // A valid perfect tree has fewer internal levels than size_t has bits.
    // Each open level holds at most one completed left commitment.
    struct pending {
        std::size_t parent;
        std::size_t right;
        std::optional<T> left;
    };

    std::array<pending, std::numeric_limits<std::size_t>::digits> open_levels{};
    std::size_t depth_count = 0;
    std::optional<T> current_value;
    for (;;) {
        if (!current_value) {
            auto const* known_node = find_record(proof_view.targets, node_index);
            if (!known_node) {
                known_node = find_record(proof_view.siblings, node_index);
            }
            if (!known_node) {
                auto const child_ids = proof_view.context.shape.children(node_index);
                if (!child_ids) {
                    return error::missing_node;
                }
                auto& next_level = open_levels[depth_count++];
                next_level.parent = node_index;
                next_level.right = child_ids->right;
                node_index = child_ids->left;
                continue;
            }
            current_value.emplace(known_node->value);
        }
        if (!depth_count) {
            return std::move_if_noexcept(*current_value);
        }
        auto& top_level = open_levels[depth_count - 1];
        if (!top_level.left) {
            top_level.left.emplace(std::move_if_noexcept(*current_value));
            current_value.reset();
            node_index = top_level.right;
            continue;
        }
        auto parent_value =
            std::invoke(combine_nodes, top_level.parent, std::as_const(*top_level.left),
                        std::as_const(*current_value));
        if (!parent_value.has_value()) {
            return parent_value.error();
        }
        top_level.left.reset();
        --depth_count;
        current_value.emplace(std::move_if_noexcept(*parent_value));
    }
}
}  // namespace detail

/**
 Bounds the output storage for a canonical multiproof in constant time.

 Each target covers one leaf and each sibling covers one or more distinct remaining leaves. Their
 total record count cannot exceed the leaf count. The bound is exact when every leaf is selected. A
 noncanonical input with repeated records can require more space during normalization.

 @param node_shape Geometry containing all requested leaves.
 @return The number of `proof_node<T>` slots sufficient for a valid shape or zero for an invalid
 shape.
*/
[[nodiscard]] constexpr std::size_t multiproof_capacity(perfect_tree node_shape) noexcept {
    return node_shape.leaf_count();
}

/**
 Builds a canonical multiproof for distinct leaves supplied in any order.

 The reader supplies targets in request order. The algorithm sorts the resulting position-value
 pairs and appends each missing subtree root once. On success there is one read per output record.
 For m records, sorting and boundary discovery use O(m log(m + 1)) comparisons and a traversal
 stack bounded by the bit width of `size_t`.

 @tparam T Commitment that can be moved and reordered with its position.
 @tparam Extent Fixed size of the output span or `std::dynamic_extent`.
 @tparam Reader Callable returning `boost::system::result<T>` for one in-order position.
 @param tree_context Geometry and snapshot identity associated with the reader.
 @param target_indices Nonempty set of distinct even in-order indices, with two times the leaf
 ordinal for each target.
 @param read_node Reads a leaf or an entire subtree commitment from a stable snapshot.
 @param proof_output Writable records for sorted targets followed by siblings. The bound from
 `multiproof_capacity` suffices.
 @return A view borrowing the written prefix, or an error for invalid geometry or positions,
 duplicate targets, insufficient capacity or a failed lookup.
 @pre Keep the output disjoint from the input indices and source records.
 @note Keep the output live and unchanged while using the view. Discard partial output on failure.
*/
template <class T, std::size_t Extent, class Reader>
    requires std::same_as<std::invoke_result_t<Reader&, std::size_t>, boost::system::result<T>>
[[nodiscard]] boost::system::result<multiproof_view<T>> make_multiproof(
    proof_context tree_context, std::span<std::size_t const> target_indices, Reader&& read_node,
    std::span<proof_node<T>, Extent> proof_output) {
    if (target_indices.empty() || !tree_context.shape.valid()) {
        return error::invalid_parameters;
    }
    if (target_indices.size() > proof_output.size()) {
        return error::insufficient_capacity;
    }
    auto const target_nodes = proof_output.first(target_indices.size());
    std::size_t next_slot = 0;
    for (auto const node_index : target_indices) {
        if (!tree_context.shape.contains(node_index) || node_index % 2) {
            return error::invalid_parameters;
        }
        auto node_value = std::invoke(read_node, node_index);
        if (!node_value.has_value()) {
            return node_value.error();
        }
        target_nodes[next_slot++] = {node_index, std::move(*node_value)};
    }
    detail::order_records(target_nodes);
    return detail::emit_cover<T>(tree_context, next_slot, read_node,
                                 std::span<proof_node<T>>(proof_output));
}

/**
 Checks the context and exact canonical boundary without computing commitments.

 Targets must be distinct leaves in increasing in-order position. The algorithm derives the
 required sibling positions and consumes the supplied sequence in that order. It does not
 authenticate any value. Use `verify_multiproof` with a trusted root before accepting statements.

 For m records, validation takes O(m log(m + 1)) comparisons and a traversal stack bounded by the
 bit width of `size_t`.

 @tparam T Commitment carried unchanged through structural validation.
 @param trusted_context Expected geometry, domain and generation established by the caller.
 @param proof_view Borrowed target and sibling sequences to inspect.
 @return Success for the exact cover, `error::stale` for a context mismatch,
 `error::invalid_parameters` for an invalid shape or target set, `error::missing_node` for a
 truncated boundary, or `error::conflict` for order, duplicate or surplus records.
*/
template <class T>
[[nodiscard]] boost::system::result<void> validate_multiproof(proof_context trusted_context,
                                                              multiproof_view<T> proof_view) {
    if (trusted_context != proof_view.context) {
        return error::stale;
    }
    if (auto const valid_targets = detail::check_targets(trusted_context.shape, proof_view.targets);
        !valid_targets) {
        return valid_targets.error();
    }
    auto remaining_nodes = proof_view.siblings;
    auto match_node = [&](std::size_t node_index) -> boost::system::result<void> {
        if (remaining_nodes.empty()) {
            return error::missing_node;
        }
        if (remaining_nodes.front().position != node_index) {
            return error::conflict;
        }
        remaining_nodes = remaining_nodes.subspan(1);
        return {};
    };
    auto const tree_shape = trusted_context.shape;
    if (auto const boundary_result =
            detail::visit_boundary(tree_shape, tree_shape.root(), proof_view.targets, match_node);
        !boundary_result) {
        return boundary_result.error();
    }
    if (!remaining_nodes.empty()) {
        return error::conflict;
    }
    return {};
}

/**
 Authenticates every disclosed target against one trusted root.

 Verification first validates the context and boundary. It then folds the covered subtrees in
 order. The caller must separately check that the targets are the positions and values it
 requested. A valid proof about a different set of leaves can share the same root.

 A complete check of m records uses m - 1 parent calls, O(m log(m + 1)) position comparisons and
 a fixed stack of one optional commitment and two indices per value bit of `size_t`.

 @tparam T Copyable commitment whose equality covers all authenticated fields.
 @tparam Parent Fallible operation on a parent index and its ordered children.
 @param trusted_root Expected commitment obtained independently of the proof.
 @param trusted_context Expected shape, tree identity and snapshot generation.
 @param proof_view Borrowed canonical leaf statements and boundary subtrees.
 @param combine_nodes Computes the parent at the supplied in-order position.
 @return True if the reconstructed root matches and false for a well-formed mismatch. Structural
 and parent errors propagate unchanged.
*/
template <std::equality_comparable T, positioned_parent<T> Parent>
[[nodiscard]] boost::system::result<bool> verify_multiproof(T const& trusted_root,
                                                            proof_context trusted_context,
                                                            multiproof_view<T> proof_view,
                                                            Parent&& combine_nodes) {
    if (auto const valid_proof = validate_multiproof(trusted_context, proof_view); !valid_proof) {
        return valid_proof.error();
    }
    auto new_root = detail::evaluate_cover(proof_view, trusted_context.shape.root(), combine_nodes);
    if (!new_root.has_value()) {
        return new_root.error();
    }
    return *new_root == trusted_root;
}

namespace detail {
/** Check the trusted anchor before transforming a witness. */
template <class T, class Parent>
[[nodiscard]] boost::system::result<void> require_authenticated(T const& trusted_root,
                                                                proof_context trusted_context,
                                                                multiproof_view<T> proof_view,
                                                                Parent& combine_nodes) {
    auto verification_result =
        verify_multiproof(trusted_root, trusted_context, proof_view, combine_nodes);
    if (!verification_result) {
        return verification_result.error();
    }
    if (!*verification_result) {
        return error::conflict;
    }
    return {};
}

/** Write a normalized copy into disjoint output storage. */
template <class T>
[[nodiscard]] boost::system::result<std::size_t> canonical_copy(
    std::span<proof_node<T> const> input_nodes, std::span<proof_node<T>> output_nodes) {
    if (input_nodes.size() > output_nodes.size()) {
        return error::insufficient_capacity;
    }
    std::copy(input_nodes.begin(), input_nodes.end(), output_nodes.begin());
    auto const node_records = output_nodes.first(input_nodes.size());
    order_records(node_records);
    std::size_t kept_nodes = 0;
    for (auto const& node_record : node_records) {
        if (kept_nodes && node_records[kept_nodes - 1].position == node_record.position) {
            if (node_records[kept_nodes - 1] != node_record) {
                return error::conflict;
            }
        } else {
            if (std::addressof(node_records[kept_nodes]) != std::addressof(node_record)) {
                node_records[kept_nodes] = node_record;
            }
            ++kept_nodes;
        }
    }
    return kept_nodes;
}
}  // namespace detail

/**
 Sorts each record sequence and removes identical repetitions.

 Both parts are copied separately. Two commitments for the same position in one sequence must
 agree. The result must still have the exact canonical boundary. No hashes are computed, so the
 result needs independent verification before it is trusted.

 Sorting and checking m input records take O(m log(m + 1)) comparisons. A buffer as large as the
 original input suffices even if duplicates make that input larger than the canonical capacity.

 @tparam T Copyable commitment compared for equality when two records share a position.
 @tparam Extent Fixed size of the output span or `std::dynamic_extent`.
 @param trusted_context Expected shape, domain and generation.
 @param proof_view Source whose target and sibling records may be out of order or repeated.
 @param proof_output Disjoint writable storage for the copied records.
 @return A canonical view borrowing the output, or a context, capacity, conflict or structural
 error.
 @note Keep output records unchanged for the lifetime of the view. Discard partial output on
 failure.
*/
template <std::equality_comparable T, std::size_t Extent>
[[nodiscard]] boost::system::result<multiproof_view<T>> normalize_proof(
    proof_context trusted_context, multiproof_view<T> proof_view,
    std::span<proof_node<T>, Extent> proof_output) {
    if (trusted_context != proof_view.context) {
        return error::stale;
    }
    auto target_count = detail::canonical_copy<T>(proof_view.targets, proof_output);
    if (!target_count) {
        return target_count.error();
    }
    auto const remaining_nodes = proof_output.subspan(*target_count);
    auto sibling_count = detail::canonical_copy<T>(proof_view.siblings, remaining_nodes);
    if (!sibling_count) {
        return sibling_count.error();
    }
    multiproof_view<T> normalized_view{
        trusted_context,
        proof_output.first(*target_count),
        remaining_nodes.first(*sibling_count),
    };
    if (auto const valid_proof = validate_multiproof(trusted_context, normalized_view);
        !valid_proof) {
        return valid_proof.error();
    }
    return normalized_view;
}

namespace detail {
/** Copy the ordered union of two authenticated target lists, rejecting conflicts. */
template <class T>
[[nodiscard]] boost::system::result<std::size_t> merge_targets(
    multiproof_view<T> first_proof, multiproof_view<T> second_proof,
    std::span<proof_node<T>> proof_output) {
    auto first_nodes = first_proof.targets;
    auto second_nodes = second_proof.targets;
    std::size_t target_count = 0;
    while (!first_nodes.empty() || !second_nodes.empty()) {
        if (target_count == proof_output.size()) {
            return error::insufficient_capacity;
        }
        if (!first_nodes.empty() && !second_nodes.empty() &&
            first_nodes.front().position == second_nodes.front().position) {
            if (first_nodes.front() != second_nodes.front()) {
                return error::conflict;
            }
            second_nodes = second_nodes.subspan(1);
        }
        auto& selected_nodes =
            second_nodes.empty() || (!first_nodes.empty() &&
                                     first_nodes.front().position < second_nodes.front().position)
                ? first_nodes
                : second_nodes;
        proof_output[target_count++] = selected_nodes.front();
        selected_nodes = selected_nodes.subspan(1);
    }
    return target_count;
}

/** Check every previously hidden commitment exposed by the union. */
template <class T, class Parent>
[[nodiscard]] boost::system::result<void> check_expansion(multiproof_view<T> const& merged_proof,
                                                          multiproof_view<T> first_proof,
                                                          multiproof_view<T> second_proof,
                                                          Parent& combine_nodes) {
    // A previous sibling can become a target or a newly opened subtree.
    // Check every such statement explicitly, even for non-injective parents.
    for (auto const source_view : {first_proof, second_proof}) {
        for (auto const& old_sibling : source_view.siblings) {
            auto expanded_node = evaluate_cover(merged_proof, old_sibling.position, combine_nodes);
            if (!expanded_node.has_value()) {
                return expanded_node.error();
            }
            if (*expanded_node != old_sibling.value) {
                return error::conflict;
            }
        }
    }
    return {};
}
}  // namespace detail

/**
 Authenticates two proofs and combines their target sets into a single canonical proof.

 Both proofs must authenticate against the same root and context. Shared targets must agree. If one
 proof expands a subtree hidden in the other, the algorithm also checks its reconstructed
 commitment against the original sibling. It verifies the merged root before returning.

 For m total input records the operation uses O(m) parent calls, O(m log(m + 1)) position
 comparisons and a traversal stack bounded by the bit width of `size_t`.

 @tparam T Copyable commitment compared with every overlapping statement.
 @tparam Extent Fixed size of the output span or `std::dynamic_extent`.
 @tparam Parent Fallible operation on a parent position and two ordered children.
 @param trusted_root Expected root for both inputs and the union.
 @param trusted_context Expected shape, domain and generation shared by both proofs.
 @param first_proof First borrowed canonical proof.
 @param second_proof Second borrowed canonical proof, possibly with overlapping targets.
 @param combine_nodes Recomputes disclosed branches at their in-order parent positions.
 @param proof_output Disjoint storage for the union. The bound from `multiproof_capacity` suffices.
 @return A view borrowing the output. A root mismatch or conflicting statement gives
 `error::conflict`. Context, structure, capacity and parent errors propagate.
 @note Keep the output live and unchanged while using the result. Discard any partial output on
 failure.
*/
template <std::equality_comparable T, std::size_t Extent, positioned_parent<T> Parent>
[[nodiscard]] boost::system::result<multiproof_view<T>> merge_proofs(
    T const& trusted_root, proof_context trusted_context, multiproof_view<T> first_proof,
    multiproof_view<T> second_proof, Parent&& combine_nodes,
    std::span<proof_node<T>, Extent> proof_output) {
    for (auto const source_view : {first_proof, second_proof}) {
        if (auto const valid_source = detail::require_authenticated(trusted_root, trusted_context,
                                                                    source_view, combine_nodes);
            !valid_source) {
            return valid_source.error();
        }
    }
    auto const target_count = detail::merge_targets<T>(first_proof, second_proof, proof_output);
    if (!target_count) {
        return target_count.error();
    }
    auto read_known = [&](std::size_t node_index) -> boost::system::result<T> {
        return detail::read_boundary<T>(first_proof.siblings, second_proof.siblings, node_index);
    };
    auto merged_proof = detail::emit_cover<T>(trusted_context, *target_count, read_known,
                                              std::span<proof_node<T>>(proof_output));
    if (!merged_proof.has_value()) {
        return merged_proof.error();
    }
    if (auto const check_result =
            detail::check_expansion(*merged_proof, first_proof, second_proof, combine_nodes);
        !check_result) {
        return check_result.error();
    }
    if (auto const valid_merge = detail::require_authenticated(trusted_root, trusted_context,
                                                               *merged_proof, combine_nodes);
        !valid_merge) {
        return valid_merge.error();
    }
    return merged_proof;
}

/**
 Derives a smaller authenticated proof for a selection of existing targets.

 The source is verified first. Newly hidden branches are folded into boundary commitments for the
 selected leaves. The result can only disclose leaves retained as targets. To later extract a
 pruned leaf, keep the original proof or another source for it.

 For m source records and a valid subset, the operation takes O(m) parent calls and O(m log(m + 1))
 comparisons. Traversal storage is bounded by the bit width of `size_t`.

 @tparam T Copyable commitment compared in full against the anchor.
 @tparam Extent Fixed size of the output span or `std::dynamic_extent`.
 @tparam Parent Fallible ordered composition at an in-order parent position.
 @param trusted_root Independently established root for the source and result.
 @param trusted_context Expected geometry, domain and generation.
 @param proof_view Source proof containing every leaf to retain.
 @param keep_indices Nonempty set of distinct in-order target positions in any order.
 @param combine_nodes Computes parents while authenticating or hiding branches.
 @param proof_output Writable storage disjoint from the proof and selector. The source record count
 suffices.
 @return A view into the output, `error::missing_node` for a position outside the original target
 list, `error::conflict` for an anchor mismatch or duplicate, or a structural, capacity or parent
 error.
 @note Keep the output unchanged while the view is in use. Discard partial output after any error.
*/
template <std::equality_comparable T, std::size_t Extent, positioned_parent<T> Parent>
[[nodiscard]] boost::system::result<multiproof_view<T>> extract_proof(
    T const& trusted_root, proof_context trusted_context, multiproof_view<T> proof_view,
    std::span<std::size_t const> keep_indices, Parent&& combine_nodes,
    std::span<proof_node<T>, Extent> proof_output) {
    if (auto const valid_source =
            detail::require_authenticated(trusted_root, trusted_context, proof_view, combine_nodes);
        !valid_source) {
        return valid_source.error();
    }
    for (auto const leaf_index : keep_indices) {
        if (!detail::find_record(proof_view.targets, leaf_index)) {
            return error::missing_node;
        }
    }
    auto read_branch = [&](std::size_t node_index) {
        return detail::evaluate_cover(proof_view, node_index, combine_nodes);
    };
    return make_multiproof(trusted_context, keep_indices, read_branch, proof_output);
}

/**
 Verifies a fixed-shape replacement of all targets in an edit proof.

 The positions must match in canonical order. The verifier authenticates the original values and
 then reuses the unchanged boundary with the replacements. It stops at the first mismatch or
 failure. No input record is modified.

 For m records the two checks require at most `2 * (m - 1)` parent calls, O(m log(m + 1)) position
 comparisons and stack space bounded by the bit width of `size_t`.

 @tparam T Copyable commitment whose equality covers any authenticated metadata.
 @tparam Parent Fallible ordered composition at a given in-order position.
 @param old_root Trusted commitment before editing.
 @param new_root Trusted commitment after editing.
 @param trusted_context Expected geometry and identities of the original proof.
 @param edit_proof Original leaf statements with the common sibling boundary.
 @param replacements Exactly one new record per target in the same position and order.
 @param combine_nodes Parent operation shared by both snapshots.
 @return True if both roots match and false for a well-shaped mismatch. A count mismatch gives
 `error::invalid_parameters`, a position mismatch gives `error::conflict`, and validation or parent
 errors propagate.
*/
template <std::equality_comparable T, positioned_parent<T> Parent>
[[nodiscard]] boost::system::result<bool> verify_update(
    T const& old_root, T const& new_root, proof_context trusted_context,
    multiproof_view<T> edit_proof,
    std::span<std::type_identity_t<proof_node<T>> const> replacements, Parent&& combine_nodes) {
    if (replacements.size() != edit_proof.targets.size()) {
        return error::invalid_parameters;
    }
    for (std::size_t node_index = 0; node_index < replacements.size(); ++node_index) {
        if (replacements[node_index].position != edit_proof.targets[node_index].position) {
            return error::conflict;
        }
    }
    auto prior_verdict = verify_multiproof(old_root, trusted_context, edit_proof, combine_nodes);
    if (!prior_verdict || !*prior_verdict) {
        return prior_verdict;
    }
    edit_proof.targets = replacements;
    return verify_multiproof(new_root, trusted_context, edit_proof, combine_nodes);
}

/**
 Refreshes a retained proof across an independently authenticated change of generation.

 The old proofs are authenticated and merged in scratch storage. Replacement commitments are
 applied to the union, then the new root is checked. The output retains precisely the original
 selection, including the new values of edited targets in that selection.

 For m total input records the algorithm uses O(m) combinations and O(m log(m + 1)) position
 comparisons. The bound from `multiproof_capacity` suffices separately for the workspace and
 output. The inputs remain unchanged on failure.

 @tparam T Copyable, equality-comparable commitment.
 @tparam Scratch Fixed record count of the workspace or `std::dynamic_extent`.
 @tparam Extent Fixed record count of the output or `std::dynamic_extent`.
 @tparam Parent Fallible operation on a parent position and two ordered children.
 @param old_root Trusted root shared by both original proofs.
 @param new_root Trusted root of the replacement snapshot.
 @param old_context Expected geometry, domain and generation before editing.
 @param new_context Same geometry and domain with a different generation.
 @param retained_view Original proof whose selected positions must remain available.
 @param edit_proof Original proof of every position being replaced.
 @param replacements New commitments at the edit targets in exactly their canonical order.
 @param combine_nodes Computes parents under the rules common to both contexts.
 @param work_space Exclusive staging buffer for the union, reusable after return.
 @param proof_output Independent destination for the refreshed proof.
 @return A view borrowing only the output. Incompatible contexts give `error::stale`. Root or
 position mismatches give `error::conflict`. Structural, capacity and combination errors propagate.
 @pre Scratch, output and input records must occupy disjoint storage.
 @note Keep the output live and unchanged while using the view. Discard both writable buffers'
 contents on failure.
*/
template <std::equality_comparable T, std::size_t Scratch, std::size_t Extent,
          positioned_parent<T> Parent>
[[nodiscard]] boost::system::result<multiproof_view<T>> update_proof(
    T const& old_root, T const& new_root, proof_context old_context, proof_context new_context,
    multiproof_view<T> retained_view, multiproof_view<T> edit_proof,
    std::span<std::type_identity_t<proof_node<T>> const> replacements, Parent&& combine_nodes,
    std::span<proof_node<T>, Scratch> work_space, std::span<proof_node<T>, Extent> proof_output) {
    if (old_context.domain != new_context.domain ||
        old_context.shape.leaf_count() != new_context.shape.leaf_count() ||
        old_context.generation == new_context.generation) {
        return error::stale;
    }
    if (replacements.size() != edit_proof.targets.size()) {
        return error::invalid_parameters;
    }
    auto union_view =
        merge_proofs(old_root, old_context, retained_view, edit_proof, combine_nodes, work_space);
    if (!union_view.has_value()) {
        return union_view.error();
    }
    for (std::size_t edit_index = 0; edit_index < replacements.size(); ++edit_index) {
        auto const& replacement_node = replacements[edit_index];
        if (replacement_node.position != edit_proof.targets[edit_index].position) {
            return error::conflict;
        }
        auto const target_index =
            detail::cut_position(union_view->targets, replacement_node.position);
        work_space[target_index] = replacement_node;
    }
    union_view->context = new_context;
    if (auto const valid_union =
            detail::require_authenticated(new_root, new_context, *union_view, combine_nodes);
        !valid_union) {
        return valid_union.error();
    }
    auto const target_count = retained_view.targets.size();
    if (proof_output.size() < target_count) {
        return error::insufficient_capacity;
    }
    for (std::size_t target_index = 0; target_index < target_count; ++target_index) {
        auto const leaf_index = retained_view.targets[target_index].position;
        proof_output[target_index] = *detail::find_record(union_view->targets, leaf_index);
    }
    auto read_updated = [&](std::size_t node_index) {
        return detail::evaluate_cover(*union_view, node_index, combine_nodes);
    };
    return detail::emit_cover<T>(new_context, target_count, read_updated,
                                 std::span<proof_node<T>>(proof_output));
}
}  // namespace webcpp::intrusive
#endif
