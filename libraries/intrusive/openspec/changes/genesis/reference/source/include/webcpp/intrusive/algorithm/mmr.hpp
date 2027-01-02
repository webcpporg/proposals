// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_ALGORITHM_MMR_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_MMR_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/error.hpp>

#include <boost/system/result.hpp>

#include <bit>
#include <cstdint>
#include <optional>
#include <utility>

namespace webcpp::intrusive {

/**
 Selects the first position number in a Merkle mountain range.

 Postorder records a leaf and then each parent completed by that leaf. For three leaves the
 sequence is the first two leaves, their parent and the third leaf. Changing the base shifts the
 numbers but leaves every height and row offset unchanged.
*/
enum class mmr_base {
    /** Use zero-based numbers, matching the offsets in a materialized node table. */
    zero,
    /** Use one-based numbers, with zero outside the sequence. */
    one,
};

namespace detail {
/** Whether the supplied postorder position can be represented. */
[[nodiscard]] constexpr bool mmr_valid(std::uint64_t leaf_count,
                                       forest_position node_address) noexcept {
    return leaf_count < forest_limit && node_address.height < 63 &&
           node_address.offset < (leaf_count >> node_address.height);
}

// One position for every leaf and one for every successful binary carry.
/** Number of materialized postorder positions for a prefix. */
[[nodiscard]] constexpr std::uint64_t mmr_size(std::uint64_t leaf_count) noexcept {
    return (leaf_count * 2) - static_cast<std::uint64_t>(std::popcount(leaf_count));
}

/** Translate an MMR position to the physical table index. */
[[nodiscard]] constexpr std::uint64_t mmr_index(forest_position node_address) noexcept {
    auto last_count = (node_address.offset + 1) << node_address.height;
    return mmr_size(last_count - 1) + node_address.height;
}
}  // namespace detail

/**
 Converts a forest position to its postorder number.

 At height h each complete subtree covers 2^h consecutive leaves. Its root appears in the append
 that completed the rightmost leaf of that subtree. A later append preserves all earlier position
 numbers. The conversion takes constant time and space.

 @param leaf_count Number of leaves already appended, strictly below 2^63.
 @param node_address Height above the leaves and zero-based offset in that row.
 @param index_base Number assigned to the first leaf.
 @return The number in the selected convention or `error::invalid_parameters` for an unsupported
 count or a position outside the completed subtrees.
*/
[[nodiscard]] inline boost::system::result<std::uint64_t> mmr_encode(std::uint64_t leaf_count,
                                                                     forest_position node_address,
                                                                     mmr_base index_base) {
    if (!detail::mmr_valid(leaf_count, node_address)) {
        return error::invalid_parameters;
    }
    return detail::mmr_index(node_address) +
           static_cast<std::uint64_t>(std::to_underlying(index_base));
}

/**
 Converts a postorder number to a height and row offset.

 A binary search locates the append that created this entry. The distance from the newly inserted
 leaf gives the number of carries that produced the entry. This takes logarithmic time in the leaf
 count and constant space.

 @param leaf_count Number of leaves already appended, strictly below 2^63.
 @param node_number Number of the requested leaf or parent in postorder.
 @param index_base Convention used to encode the number.
 @return The corresponding forest position or `error::invalid_parameters` for an unsupported count
 or a number outside this prefix.
*/
[[nodiscard]] inline boost::system::result<forest_position> mmr_decode(std::uint64_t leaf_count,
                                                                       std::uint64_t node_number,
                                                                       mmr_base index_base) {
    auto const start_index = static_cast<std::uint64_t>(std::to_underlying(index_base));
    if (leaf_count >= detail::forest_limit || node_number < start_index) {
        return error::invalid_parameters;
    }
    auto const post_index = node_number - start_index;
    if (post_index >= detail::mmr_size(leaf_count)) {
        return error::invalid_parameters;
    }
    std::uint64_t low_count = 0;
    std::uint64_t high_count = leaf_count;
    while (low_count + 1 < high_count) {
        auto const mid_count = low_count + ((high_count - low_count) / 2);
        if (detail::mmr_size(mid_count) <= post_index) {
            low_count = mid_count;
        } else {
            high_count = mid_count;
        }
    }
    auto const node_height = static_cast<unsigned>(post_index - detail::mmr_size(low_count));
    return forest_position{.height = node_height, .offset = low_count >> node_height};
}

/**
 Finds the lowest common ancestor within a single mountain.

 The search lifts the lower node until the positions coincide or one reaches a peak. A node is its
 own ancestor. Distinct peaks have no shared parent in the stored forest. The search uses constant
 space and at most twice the maximum mountain height in steps.

 @param leaf_count Number of leaves already appended, strictly below 2^63.
 @param first_node First completed subtree, possibly a leaf.
 @param second_node Second completed subtree, possibly a leaf.
 @return The common position, an empty optional for valid nodes in different mountains, or
 `error::invalid_parameters` for an invalid count or position.
*/
[[nodiscard]] inline boost::system::result<std::optional<forest_position>> mmr_ancestor(
    std::uint64_t leaf_count, forest_position first_node, forest_position second_node) {
    if (!detail::mmr_valid(leaf_count, first_node) || !detail::mmr_valid(leaf_count, second_node)) {
        return error::invalid_parameters;
    }
    while (first_node != second_node) {
        auto& lower_node = first_node.height <= second_node.height ? first_node : second_node;
        ++lower_node.height;
        lower_node.offset >>= 1u;
        if (!detail::mmr_valid(leaf_count, lower_node)) {
            return std::optional<forest_position>{};
        }
    }
    return std::optional{first_node};
}

}  // namespace webcpp::intrusive
#endif
