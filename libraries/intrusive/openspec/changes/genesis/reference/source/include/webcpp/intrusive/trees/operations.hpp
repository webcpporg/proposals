// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Define the vocabulary and the static operations shared by tree bindings. */
#ifndef WEBCPP_INTRUSIVE_TREES_OPERATIONS_HPP
#define WEBCPP_INTRUSIVE_TREES_OPERATIONS_HPP

#include <webcpp/intrusive/config.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace webcpp::intrusive {
/** Pair consecutive children in their original order. */
struct binary_topology {};

/** Select a left or right child by the next decision of a key. */
struct binary_trie {};

/** Select an edge by an unsigned byte. */
struct byte_trie {};

/** Retain a complete label only at splits and record endpoints. */
struct compressed_paths {};

/** Follow child links between compressed prefix labels. */
struct compressed_layout {};

/** Keep a common byte path followed by buckets of borrowed suffixes. */
struct bucketed_paths {};

/** Store immutable topology and terminal bits in breadth-first order. */
struct compact_nodes {};

/** Permit queries only. */
struct immutable_growth {};

/** Navigate unary degree sequences in level order. */
struct louds_layout {};

/** Retain only roots of completed subtrees, one per occupied height. */
struct subtree_roots {};

/** Retain each leaf and internal node, including the history of a growing forest. */
struct all_nodes {};

/** Retain just the prefixes needed to reach occupied keys. */
struct occupied_paths {};

/** Add leaves at the right edge without replacing earlier inputs. */
struct append_only {};

/** Reserve positions once and permit replacement by leaf ordinal. */
struct fixed_extent {};

/** Insert, replace and erase complete paths by key. */
struct keyed_growth {};

/** Borrow an array of optional commitments indexed by subtree height. */
struct level_storage {};

/** Map logical in-order positions to identical dense record offsets. */
struct indexed_storage {};

/** Store dense nodes by level, with the root in slot zero. */
struct heap_storage {};

/** Store each leaf followed by the parents completed by that insertion. */
struct postorder_storage {};

/** Address one completed subtree by its height. */
using level_layout = level_storage;

/** Map in-order positions to identical offsets. */
using inorder_layout = indexed_storage;

/** Number the root first and then each row from left to right. */
using heap_layout = heap_storage;

/** Append completed parents after both children. */
using postorder_layout = postorder_storage;

/** Resolve each key decision by following an explicit child link. */
struct linked_layout {};

namespace trees {
/**
 Interpret an edge or carry independently of the backing records.

 @tparam Topology Logical relation between positions.
*/
template <class Topology>
struct topology_traits;

/** Pair consecutive inputs in a binary forest. */
template <>
struct topology_traits<binary_topology> {
    /**
     Count completed pairs when adding the next leaf.

     The caller checks capacity before increasing the count. A full counter
     reports its width, without incrementing the counter or shifting by that width.

     @tparam Count Unsigned counter supporting bit operations.
     @param leaf_count Number of leaves before the append.
     @return Number of consecutive occupied levels starting at height zero.
    */
    template <class Count>
        requires requires(Count input_count) { std::countr_one(input_count); }
    [[nodiscard]] static constexpr std::size_t carries(Count leaf_count) noexcept {
        return static_cast<std::size_t>(std::countr_one(leaf_count));
    }
};

/** Translate a byte offset to an unsigned edge label. */
template <>
struct topology_traits<byte_trie> {
    /**
     Read a symbol inside the supplied key.
     @param key_bytes Input including any embedded zeros.
     @param byte_id Offset strictly less than the key length.
     @return Unsigned symbol at the offset.
    */
    [[nodiscard]] static constexpr std::uint8_t symbol(std::string_view key_bytes,
                                                       std::size_t byte_id) noexcept {
        return static_cast<std::uint8_t>(key_bytes[byte_id]);
    }
};

/** Follow root-first key decisions without prescribing bit order. */
template <>
struct topology_traits<binary_trie> {
    /**
     Select the outgoing edge for one step of a key.

     @tparam Bits Path accessor chosen by the caller.
     @tparam Key Key understood by the accessor.
     @param path_bits Configured accessor.
     @param leaf_key Complete key for the path.
     @param node_depth Number of decisions already taken.
     @return True for the right child.
    */
    template <class Bits, class Key>
    [[nodiscard]] static constexpr bool right(Bits const& path_bits, Key const& leaf_key,
                                              std::size_t node_depth) {
        return path_bits(leaf_key, std::move(node_depth));
    }
};

/**
 Map logical positions to offsets or links in a binding.

 @tparam Layout Address rule selected independently of the record format.
*/
template <class Layout>
struct layout_traits;

/**
 Access the fields of a borrowed record without selecting its position.

 @tparam Store Physical adapter supplied by a binding.
*/
template <class Store>
struct storage_traits;

/**
 Retain the values needed by a particular representation.

 @tparam Materialization Retention rule.
 @tparam Layout Address rule.
*/
template <class Materialization, class Layout>
struct materialization_traits;

/**
 Select the transaction permitted by a binding.

 @tparam Growth Permitted change to the extent.
 @tparam Layout Address rule.
*/
template <class Growth, class Layout>
struct growth_traits;

/**
 Visit the records retained by a binding.

 @tparam Materialization Retention rule.
 @tparam Layout Address rule.
*/
template <class Materialization, class Layout>
struct traversal_traits;

/**
 Supply the correct position and child order to a caller's reduction.

 @tparam Layout Address rule of the operands.
*/
template <class Layout>
struct reduction_traits;
}  // namespace trees
}  // namespace webcpp::intrusive

#endif
