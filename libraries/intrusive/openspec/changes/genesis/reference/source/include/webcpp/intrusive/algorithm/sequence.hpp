// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Ordered inclusion witnesses and aligned range responses. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_SEQUENCE_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_SEQUENCE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/algorithm/append.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier_buffer.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {
/**
 Reads a commitment at a given height and horizontal offset.

 The operation `read_node(height, index)` returns `boost::system::result<T>`. Height zero contains
 the leaves. Each row starts at index zero on the left. Repeated reads during proof construction
 must describe the same snapshot. A reader for a padded tree supplies virtual nodes as well as
 stored nodes. Each call receives private coordinates. Changes through reference parameters
 do not affect the traversal.

 @tparam Reader Callable used as an lvalue and allowed to report a lookup error.
 @tparam T Complete commitment returned by a successful read.
*/
template <class Reader, class T>
concept level_reader =
    requires(Reader& read_node, std::size_t node_height, std::size_t node_index) {
        {
            std::invoke(read_node, node_height, node_index)
        } -> std::same_as<boost::system::result<T>>;
    };

namespace detail {
/// Read through private lvalue coordinates without exposing the loop counters.
template <class Reader>
[[nodiscard]] auto read_level(Reader& read_node, std::size_t node_height, std::size_t node_index) {
    return std::invoke(read_node, node_height, node_index);
}
}  // namespace detail

/**
 Counts siblings on a duplicate-last authentication path.

 This constant-time calculation includes a slot for each synthetic sibling. A tree of five leaves
 requires three siblings for every leaf, including the last.

 @param leaf_count Number of real leaves before any duplication.
 @return The ceiling of the base-two logarithm of the count, or zero for an empty or singleton
 tree. An empty tree has no valid leaf position.
*/
[[nodiscard]] constexpr std::size_t inclusion_size(std::size_t leaf_count) noexcept {
    return (leaf_count != 0u) ? std::bit_width(leaf_count - 1) : 0;
}

/**
 Writes an explicit inclusion path from the selected leaf towards the root.

 For an unpaired rightmost node, the reader supplies the node's own commitment again. All other
 positions use their actual siblings. The operation checks the position and output capacity before
 reading, uses constant scratch space and performs one lookup per path element.

 @tparam T Commitment assignable to a slot of the output span.
 @tparam Extent Fixed size of the output span or `std::dynamic_extent`.
 @tparam Reader Source indexed by height and offset within that row.
 @param leaf_index Zero-based position among the real leaves.
 @param leaf_count Number of leaves before duplicate-last completion.
 @param read_node Reads a commitment from the snapshot being proved.
 @param proof_output Destination with at least `inclusion_size(leaf_count)` slots.
 @return The written count, `error::invalid_parameters` for an out-of-range leaf,
 `error::insufficient_capacity` for a short buffer, or the reader's error.
 @pre The source is stable and disjoint from the output.
 @note Discard the written prefix if a read fails. Pass only the written prefix to verification.
*/
template <class T, std::size_t Extent, level_reader<T> Reader>
[[nodiscard]] boost::system::result<std::size_t> make_inclusion_proof(
    std::size_t leaf_index, std::size_t leaf_count, Reader&& read_node,
    std::span<T, Extent> proof_output) {
    if (leaf_index >= leaf_count) {
        return error::invalid_parameters;
    }
    auto const path_size = inclusion_size(leaf_count);
    if (proof_output.size() < path_size) {
        return error::insufficient_capacity;
    }
    for (std::size_t child_height = 0; child_height < path_size; ++child_height) {
        auto const sibling_index = std::min(leaf_index ^ 1u, leaf_count - 1);
        auto node_value = detail::read_level(read_node, child_height, sibling_index);
        if (!node_value.has_value()) {
            return node_value.error();
        }
        proof_output[child_height] = std::move(*node_value);
        leaf_count = (leaf_count / 2) + (leaf_count % 2);
        leaf_index /= 2;
    }
    return path_size;
}

namespace detail {
/** Combine a path node with its sibling in the indicated orientation. */
template <class T, ordered_parent<T> Parent>
[[nodiscard]] boost::system::result<T> ordered_step(std::size_t child_height,
                                                    std::size_t child_index, T const& current_node,
                                                    T const& sibling_node, Parent& combine_nodes) {
    if (child_index % 2) {
        return std::invoke(combine_nodes, child_height, sibling_node, current_node);
    }
    return std::invoke(combine_nodes, child_height, current_node, sibling_node);
}
}  // namespace detail

/**
 Checks a duplicate-last inclusion path against an independent root.

 The leaf index selects left or right orientation at each step. When a row has an unpaired final
 node, its explicit sibling must equal the running commitment. A one-leaf tree compares the leaf to
 the root with an empty proof. Verification uses constant scratch space and at most one combination
 per supplied sibling.

 @tparam T Equality-comparable commitment assignable from a computed parent.
 @tparam Parent Fallible operation on an absolute child height and two ordered commitments.
 @param trusted_root Root authenticated independently of the witness.
 @param leaf_value Commitment at the asserted position, already computed by the caller.
 @param leaf_index Zero-based ordinal of the claimed leaf.
 @param leaf_count Trusted number of real leaves in the snapshot.
 @param proof_path Exactly `inclusion_size(leaf_count)` siblings, starting at height zero.
 @param combine_nodes Receives the child height, left child and right child in that order.
 @return True if the reconstructed root matches and false for a well-shaped mismatch. An invalid
 index or length gives `error::invalid_parameters`, an inconsistent duplicate gives
 `error::conflict`, and a combination failure propagates unchanged.
*/
template <std::equality_comparable T, ordered_parent<T> Parent>
[[nodiscard]] boost::system::result<bool> verify_inclusion(
    T const& trusted_root, T leaf_value, std::size_t leaf_index, std::size_t leaf_count,
    std::span<std::type_identity_t<T> const> proof_path, Parent&& combine_nodes) {
    if (leaf_index >= leaf_count || proof_path.size() != inclusion_size(leaf_count)) {
        return error::invalid_parameters;
    }
    std::size_t child_height = 0;
    for (auto const& sibling_node : proof_path) {
        if ((leaf_index ^ 1u) == leaf_count && sibling_node != leaf_value) {
            return error::conflict;
        }
        auto next_value = detail::ordered_step(child_height++, leaf_index, leaf_value, sibling_node,
                                               combine_nodes);
        if (!next_value.has_value()) {
            return next_value.error();
        }
        leaf_value = std::move(*next_value);
        leaf_index /= 2;
        leaf_count = (leaf_count / 2) + (leaf_count % 2);
    }
    return trusted_root == leaf_value;
}

/**
 Describes a contiguous, aligned block of commitments in a perfect binary tree.

 An aligned block of four nodes already determines their two immediate parents and one subtree
 root. Increasing the requested proof depth beyond this subtree adds one external sibling per
 level. The caller authenticates the snapshot and determines which subtree root is trusted
 independently of these coordinates.
*/
struct range_request {
    /** Height of the requested row, with zero at the leaves. */
    std::size_t base;
    /** Zero-based offset of the first requested node, divisible by the block length. */
    std::size_t index;
    /** Number of consecutive nodes in the block, a power of two of at least two. */
    std::size_t length;
    /** Requested levels above the first pairing, including those derivable from the block. */
    std::size_t proof_layers;
    /**
     Checks whether a response describes exactly the requested block and depth.

     @return True when all four coordinates match, regardless of their validity in a particular
     tree.
    */
    friend constexpr bool operator==(range_request const&, range_request const&) = default;
};

/**
 Checks the requested geometry and computes the exact response size.

 For a block of length 2^k, the first k - 1 proof layers follow from the block. Each further layer
 needs one external sibling. For example, four values and two requested proof layers require five
 commitments. This constant-time calculation leaves application limits on response sizes to the
 caller.

 @param node_range Aligned block and requested proof depth.
 @param tree_height Number of edges from the root to a leaf of the complete layout.
 @return The number of base values plus uncovered siblings, `error::overflow` for a height at least
 the bit width of `size_t`, or `error::invalid_parameters` for invalid coordinates or a depth
 beyond the root.
*/
[[nodiscard]] inline boost::system::result<std::size_t> range_proof_size(
    range_request node_range, std::size_t tree_height) noexcept {
    if (tree_height >= std::numeric_limits<std::size_t>::digits) {
        return error::overflow;
    }
    if (node_range.base >= tree_height || node_range.length < 2 ||
        !std::has_single_bit(node_range.length) || node_range.index % node_range.length != 0) {
        return error::invalid_parameters;
    }
    auto const remaining_height = tree_height - node_range.base;
    auto const level_size = std::size_t{1} << remaining_height;
    if (node_range.length > level_size || node_range.index > level_size - node_range.length ||
        node_range.proof_layers >= remaining_height) {
        return error::invalid_parameters;
    }
    auto const covered_layers = static_cast<std::size_t>(std::bit_width(node_range.length) - 2);
    return node_range.length +
           (node_range.proof_layers - std::min(covered_layers, node_range.proof_layers));
}

/**
 Copies an aligned block and the missing siblings needed to authenticate it.

 The response starts with the requested values from left to right. Siblings then follow in order of
 increasing height. No value derivable from the block is repeated. The operation checks the
 geometry and capacity before reading and uses one lookup per written slot and constant scratch
 space.

 @tparam T Commitment assignable to the output span.
 @tparam Extent Fixed size of the output span or `std::dynamic_extent`.
 @tparam Reader Source indexed by absolute height and row offset.
 @param node_range Requested block and number of proof layers.
 @param tree_height Height of the full layout, including virtual leaves.
 @param read_node Reads real or implicit commitments from the same stable snapshot.
 @param proof_output Disjoint storage with at least the count given by `range_proof_size`.
 @return The written count, the sizing error, `error::insufficient_capacity` for a short buffer, or
 the first read error.
 @note A read error may leave a partial response. Discard it before retrying.
*/
template <class T, std::size_t Extent, level_reader<T> Reader>
[[nodiscard]] boost::system::result<std::size_t> make_range_proof(
    range_request node_range, std::size_t tree_height, Reader&& read_node,
    std::span<T, Extent> proof_output) {
    auto proof_length = range_proof_size(node_range, tree_height);
    if (!proof_length) {
        return proof_length.error();
    }
    if (proof_output.size() < *proof_length) {
        return error::insufficient_capacity;
    }
    auto relative_height = static_cast<std::size_t>(std::bit_width(node_range.length) - 1);
    for (std::size_t out_index = 0; out_index < *proof_length; ++out_index) {
        bool const base_value = out_index < node_range.length;
        auto const node_height = node_range.base + (base_value ? 0 : relative_height);
        auto const node_index = base_value ? node_range.index + out_index
                                           : ((node_range.index >> relative_height) ^ 1u);
        auto next_value = detail::read_level(read_node, node_height, node_index);
        if (!next_value.has_value()) {
            return next_value.error();
        }
        proof_output[out_index] = std::move(*next_value);
        if (!base_value) {
            ++relative_height;
        }
    }
    return *proof_length;
}

/**
 Verifies a range response against the commitment reached by its proof layers.

 The request and response coordinates must agree. The verifier reduces the base values as one
 complete subtree, then consumes the uncovered siblings. For a length of 2^k, the anchor height is
 `base + max(k, proof_layers + 1)`. Only a path reaching the top authenticates the full root.

 Work is linear in the response length. Temporary storage holds at most one optional commitment per
 bit of `size_t`. No borrowed data escapes the call.

 @tparam T Copyable, equality-comparable commitment assignable from a computed parent. Move
 construction must not throw.
 @tparam Parent Fallible operation combining two ordered commitments.
 @param trusted_anchor Independently authenticated commitment at the reached height and offset.
 @param tree_height Height of the complete tree measured from the leaves.
 @param requested_range Coordinates originally requested by the verifier.
 @param returned_range Coordinates accompanying the received response.
 @param proof_path Exactly the base block followed by uncovered siblings in ascending height.
 @param combine_nodes Receives the absolute child height and both children in left-to-right order.
 @return True for a matching anchor and false for a well-shaped mismatch. A malformed request,
 mismatched response, incorrect length or failed combination returns an error.
*/
template <std::equality_comparable T, ordered_parent<T> Parent>
    requires std::copy_constructible<T> && std::is_nothrow_move_constructible_v<T>
[[nodiscard]] boost::system::result<bool> verify_range_proof(
    T const& trusted_anchor, std::size_t tree_height, range_request requested_range,
    range_request returned_range, std::span<std::type_identity_t<T> const> proof_path,
    Parent&& combine_nodes) {
    auto proof_length = range_proof_size(requested_range, tree_height);
    if (!proof_length) {
        return proof_length.error();
    }
    if (returned_range != requested_range || proof_path.size() != *proof_length) {
        return error::invalid_parameters;
    }
    std::array<std::optional<T>, std::numeric_limits<std::size_t>::digits> root_slots{};
    detail::peak_buffer<T> open_roots(
        std::span{root_slots}.first(required_levels(requested_range.length)));
    auto base_parent = [&](std::size_t child_height, T const& left_child, T const& right_child) {
        return std::invoke(combine_nodes, child_height + requested_range.base, left_child,
                           right_child);
    };
    if (auto const read_result =
            append_range(open_roots, proof_path.first(requested_range.length), base_parent);
        !read_result) {
        return read_result.error();
    }
    auto const relative_height =
        static_cast<std::size_t>(std::bit_width(requested_range.length) - 1);
    auto child_index = requested_range.index >> relative_height;
    auto child_height = requested_range.base + relative_height;
    // A complete power-of-two range leaves exactly one occupied slot.
    auto& range_root = root_slots[relative_height];
    if (!range_root.has_value()) {
        return error::invalid_state;
    }
    auto current_root = std::move(*range_root);
    for (auto const& sibling_node : proof_path.subspan(requested_range.length)) {
        auto next_value = detail::ordered_step(child_height++, child_index, current_root,
                                               sibling_node, combine_nodes);
        if (!next_value.has_value()) {
            return next_value.error();
        }
        current_root = std::move(*next_value);
        child_index /= 2;
    }
    return trusted_anchor == current_root;
}
}  // namespace webcpp::intrusive
#endif
