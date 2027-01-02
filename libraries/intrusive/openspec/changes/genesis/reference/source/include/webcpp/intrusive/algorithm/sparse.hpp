// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Checked prefix capacity, path verification and sparse witness compression. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_SPARSE_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_SPARSE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/error.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {

namespace detail {
/** Index with an independent absent state. */
template <class Index>
concept sparse_index = std::unsigned_integral<Index> && !std::same_as<Index, bool> &&
                       std::same_as<Index, std::remove_cv_t<Index>>;

/** Ordered branch operation for sparse commitments. */
template <class Parent, class T>
concept sparse_combiner = requires(Parent const& node_parent, T const& child_value) {
    {
        node_parent(std::size_t{}, child_value, child_value)
    } -> std::same_as<boost::system::result<T>>;
};

/** Access to canonical empty commitments. */
template <class Empty, class T>
concept sparse_empties = requires(Empty const& empty_at) {
    { empty_at(std::size_t{}) } -> std::same_as<boost::system::result<T>>;
};

/** Access to the next key bit. */
template <class Bits, class Key, std::size_t Depth>
concept sparse_path =
    (!requires { Bits::max_depth; } || (requires {
        typename std::integral_constant<std::size_t, Bits::max_depth>;
    } && (Depth <= Bits::max_depth))) && requires(Bits const& at_bit, Key const& leaf_key) {
        { at_bit(leaf_key, std::size_t{}) } -> std::same_as<bool>;
    };

}  // namespace detail

/**
 Bounds the number of materialized prefix slots for a fixed-depth binary trie.

 At root-first depth d, at most `min(leaf_count, 2^d)` prefixes can be occupied. Summing this bound
 from zero through Depth includes the root and leaves. Shared paths can reduce the actual
 occupancy. An empty trie needs no slots. A single key needs Depth + 1.

 The calculation uses constant space and at most Depth + 1 checked additions. It works even when
 the full key space would exceed the width of `size_t`.

 @tparam Depth Positive number of branch decisions per key.
 @tparam Index Unsigned link type whose largest value denotes a missing child.
 @param leaf_count Maximum number of distinct keys to hold at the same time.
 @return A slot count, `error::invalid_parameters` if the requested key count exceeds the path
 space, or `error::overflow` if the bound exceeds the usable index count or the size type.
*/
template <std::size_t Depth, detail::sparse_index Index = std::size_t>
    requires(Depth > 0 && Depth < std::numeric_limits<std::size_t>::max())
[[nodiscard]] boost::system::result<std::size_t> sparse_storage_size(std::size_t leaf_count) {
    if (leaf_count == 0) {
        return 0u;
    }
    if constexpr (Depth < std::numeric_limits<std::size_t>::digits) {
        if (leaf_count > (std::size_t{1} << Depth)) {
            return error::invalid_parameters;
        }
    }
    constexpr auto limit_value = static_cast<std::size_t>(std::numeric_limits<Index>::max());
    std::size_t prefix_count = 1;
    std::size_t total_count = 0;
    for (std::size_t node_level = 0; node_level <= Depth; ++node_level) {
        if (prefix_count > limit_value - total_count) {
            return error::overflow;
        }
        total_count += prefix_count;
        prefix_count += std::min(prefix_count, leaf_count - prefix_count);
    }
    return total_count;
}

/**
 Interprets bytes as a root-first binary path with the low bit first.

 Depths zero through seven select bits zero through seven of the first byte. Depth eight starts at
 the low bit of the second byte. If the final byte contains unused high bits, keys differing only
 in these bits identify the same path.

 @tparam Depth Number of branch decisions represented by the key.
*/
template <std::size_t Depth>
struct lsb_path {
    /** Maximum number of decisions this reader supports, checked by the path algorithms. */
    static constexpr std::size_t max_depth = Depth;
    /** Key stored in the smallest whole number of bytes that holds all decisions. */
    using key_type =
        std::array<std::uint8_t, (Depth / 8) + static_cast<std::size_t>(Depth % 8 != 0)>;

    /**
     Selects a child at the requested depth in constant time.

     @param leaf_key Bytes of the path from the root to the leaf.
     @param node_depth Zero-based depth of the branching node, starting at the root.
     @return True for the right child and false for the left child.
     @pre The depth is strictly less than Depth. The reader performs no bounds check.
    */
    [[nodiscard]] constexpr bool operator()(key_type const& leaf_key,
                                            std::size_t node_depth) const noexcept {
        auto const key_byte = static_cast<unsigned>(leaf_key[node_depth / 8]);
        return ((key_byte >> (node_depth % 8)) & 1u) != 0;
    }
};

namespace detail {
/** Validate the key and supplied authentication path. */
template <std::size_t Depth, class T, class Key, class Bits, class Parent>
[[nodiscard]] boost::system::result<bool> check_path(T const& trusted_root, Key const& leaf_key,
                                                     T current_value, std::span<T const> path_nodes,
                                                     Bits const& path_bits,
                                                     Parent const& node_parent) {
    if (path_nodes.size() != Depth) {
        return error::invalid_parameters;
    }
    std::size_t node_depth = Depth;
    for (auto const& sibling_value : path_nodes) {
        --node_depth;
        bool const take_right = path_bits(leaf_key, auto(node_depth));
        auto const& child_value = std::as_const(current_value);
        auto parent_value =
            node_parent(Depth - node_depth, take_right ? sibling_value : child_value,
                        take_right ? child_value : sibling_value);
        if (!parent_value.has_value()) {
            return parent_value.error();
        }
        current_value = std::move(*parent_value);
    }
    return trusted_root == current_value;
}
}  // namespace detail

/**
 Checks that a key has the supplied nonempty commitment under a trusted root.

 The proof lists siblings from the leaf upwards. The verifier reads key decisions in the opposite
 direction, starting at depth Depth - 1. It performs one empty-leaf lookup and at most Depth
 combinations using constant extra space.

 @tparam Depth Exact number of decisions on every root-to-leaf path.
 @tparam T Copyable commitment whose equality includes all authenticated metadata.
 @tparam Key Identifier understood by the path reader.
 @tparam Bits Const callable selecting a branch from a key and root-first depth.
 @tparam Empty Source of canonical empty commitments by height.
 @tparam Parent Fallible ordered branch operation receiving the parent height.
 @param trusted_root Root established separately from the witness.
 @param leaf_key Key claimed to be present.
 @param leaf_value Already computed commitment of the occupied leaf.
 @param path_nodes Exactly Depth siblings, beginning with the adjacent leaf.
 @param path_bits Returns true when the path takes the right child at a depth.
 @param empty_at Supplies the empty leaf at height zero.
 @param node_parent Combines the ordered children at heights one through Depth.
 @return True for a matching root and false for a well-formed mismatch. A canonical empty leaf or
 an inexact path length gives `error::invalid_parameters`. Empty lookup and parent errors propagate
 unchanged.
*/
template <std::size_t Depth, class T, class Key, class Bits, class Empty, class Parent>
    requires(Depth > 0 && detail::sparse_path<Bits, Key, Depth> &&
             detail::sparse_combiner<Parent, T> && detail::sparse_empties<Empty, T> &&
             std::copyable<T> && std::equality_comparable<T>)
[[nodiscard]] boost::system::result<bool> verify_sparse_inclusion(
    T const& trusted_root, Key const& leaf_key, T const& leaf_value,
    std::span<std::type_identity_t<T> const> path_nodes, Bits const& path_bits,
    Empty const& empty_at, Parent const& node_parent) {
    if (path_nodes.size() != Depth) {
        return error::invalid_parameters;
    }
    auto empty_leaf = empty_at(std::size_t{0});
    if (!empty_leaf.has_value()) {
        return empty_leaf.error();
    }
    if (leaf_value == *empty_leaf) {
        return error::invalid_parameters;
    }
    return detail::check_path<Depth>(trusted_root, leaf_key, leaf_value, path_nodes, path_bits,
                                     node_parent);
}

/**
 Checks that a key leads to the canonical empty leaf under a trusted root.

 The verifier starts with the empty commitment at height zero. It then reconstructs the path
 exactly as for inclusion. The proof must disclose each sibling, even when that sibling is also
 empty. Expand compressed witnesses before calling this function.

 The operation requires one empty lookup and at most Depth combinations with constant scratch
 space.

 @tparam Depth Exact number of root-to-leaf decisions.
 @tparam T Copyable commitment compared in full against the anchor.
 @tparam Key Identifier understood by the path reader.
 @tparam Bits Const callable selecting the next branch from the key.
 @tparam Empty Fallible source of canonical empty commitments.
 @tparam Parent Fallible ordered operation on a parent height and two commitments.
 @param trusted_root Independently authenticated root of the snapshot.
 @param leaf_key Key claimed to be absent.
 @param path_nodes Exactly Depth sibling commitments in ascending order of height.
 @param path_bits Reads the root-first key bits in reverse depth order during reconstruction.
 @param empty_at Supplies the canonical empty leaf for the selected construction.
 @param node_parent Combines left and right children at each successive parent height.
 @return True if the empty leaf reconstructs the anchor and false for a different root. An
 incorrect path length gives `error::invalid_parameters`. Callback errors propagate unchanged.
*/
template <std::size_t Depth, class T, class Key, class Bits, class Empty, class Parent>
    requires(Depth > 0 && detail::sparse_path<Bits, Key, Depth> &&
             detail::sparse_combiner<Parent, T> && detail::sparse_empties<Empty, T> &&
             std::copyable<T> && std::equality_comparable<T>)
[[nodiscard]] boost::system::result<bool> verify_sparse_absence(
    T const& trusted_root, Key const& leaf_key, std::span<std::type_identity_t<T> const> path_nodes,
    Bits const& path_bits, Empty const& empty_at, Parent const& node_parent) {
    if (path_nodes.size() != Depth) {
        return error::invalid_parameters;
    }
    auto empty_leaf = empty_at(std::size_t{0});
    if (!empty_leaf.has_value()) {
        return empty_leaf.error();
    }
    return detail::check_path<Depth>(trusted_root, leaf_key, *empty_leaf, path_nodes, path_bits,
                                     node_parent);
}

/**
 Authenticates a change at one key using the same siblings for both snapshots.

 Use the construction's empty leaf as the old commitment for insertion or as the new commitment for
 removal. The caller chooses these commitments. The verifier imposes no occupancy rule and permits
 an unchanged leaf.

 The old path is checked first. An error or mismatch stops verification before any work on the new
 path. The operation performs at most twice Depth combinations with constant extra storage.

 @tparam Depth Number of siblings in each reconstructed path.
 @tparam T Copyable, equality-comparable commitment.
 @tparam Key Identifier of the single affected path.
 @tparam Bits Stable key-to-branch mapping used in both snapshots.
 @tparam Parent Fallible ordered combination rule shared by both snapshots.
 @param old_root Trusted root before the change.
 @param new_root Trusted root after the change.
 @param leaf_key Key whose commitment may differ.
 @param old_value Commitment at the key before the change.
 @param new_value Commitment at the same key after the change.
 @param path_nodes Exactly Depth unchanged siblings, starting with the leaf sibling.
 @param path_bits Returns the direction at a root-first depth, with true selecting the right child.
 @param node_parent Receives the parent height above the leaves, left child and right child.
 @return True if both roots match and false if either reconstruction differs. An incorrect path
 length gives `error::invalid_parameters`. A failed combination returns its error.
*/
template <std::size_t Depth, class T, class Key, class Bits, class Parent>
    requires(Depth > 0 && detail::sparse_path<Bits, Key, Depth> &&
             detail::sparse_combiner<Parent, T> && std::copyable<T> && std::equality_comparable<T>)
[[nodiscard]] boost::system::result<bool> verify_sparse_update(
    T const& old_root, T const& new_root, Key const& leaf_key, T const& old_value,
    T const& new_value, std::span<std::type_identity_t<T> const> path_nodes, Bits const& path_bits,
    Parent const& node_parent) {
    auto prior_match = detail::check_path<Depth>(old_root, leaf_key, old_value, path_nodes,
                                                 path_bits, node_parent);
    if (!prior_match || !*prior_match) {
        return prior_match;
    }
    return detail::check_path<Depth>(new_root, leaf_key, new_value, path_nodes, path_bits,
                                     node_parent);
}

/**
 Compresses a sparse authentication path by omitting canonical empty siblings.

 Height zero corresponds to the leaf sibling. Bit `h % 8` of bitmap byte `h / 8` is set when the
 sibling at height h equals its canonical empty commitment. The first height uses the low bit.
 Unused high bits are cleared. Explicit values retain path order.

 The operation uses constant scratch space and at most Depth empty lookups. Pass only the written
 prefix of the explicit values to expansion.

 @tparam Depth Positive number of siblings in the original path.
 @tparam T Copyable commitment compared in full with each canonical empty value.
 @tparam Empty Fallible source of empty subtree commitments.
 @param path_nodes Exactly Depth sibling commitments in ascending height order.
 @param explicit_nodes Destination for the nonempty siblings. Depth slots always suffice.
 @param empty_bits Writable bitmap of exactly `1 + (Depth - 1) / 8` bytes.
 @param empty_at Returns the canonical empty commitment at a given height above the leaves.
 @return The number of explicit siblings, `error::invalid_parameters` for incorrect path or bitmap
 sizes, `error::insufficient_capacity` for a short destination, or the first lookup error.
 @pre All buffers are disjoint.
 @note Discard both outputs on failure.
*/
template <std::size_t Depth, class T, class Empty>
    requires(Depth > 0 && detail::sparse_empties<Empty, T> && std::copyable<T> &&
             std::equality_comparable<T>)
[[nodiscard]] boost::system::result<std::size_t> compress_sparse_proof(
    std::span<T const> path_nodes, std::span<T> explicit_nodes, std::span<std::uint8_t> empty_bits,
    Empty const& empty_at) {
    if (path_nodes.size() != Depth || empty_bits.size() != 1 + ((Depth - 1) / 8)) {
        return error::invalid_parameters;
    }
    std::ranges::fill(empty_bits, 0);
    std::size_t explicit_count = 0;
    for (std::size_t node_height = 0; node_height < Depth; ++node_height) {
        auto zero_value = empty_at(auto(node_height));
        if (!zero_value.has_value()) {
            return zero_value.error();
        }
        if (path_nodes[node_height] == *zero_value) {
            empty_bits[node_height / 8] |= static_cast<std::uint8_t>(1u << (node_height % 8));
        } else {
            if (explicit_count == explicit_nodes.size()) {
                return error::insufficient_capacity;
            }
            explicit_nodes[explicit_count++] = path_nodes[node_height];
        }
    }
    return explicit_count;
}

/**
 Restores every sibling of a canonically compressed sparse path.

 A set bit selects the canonical empty value at that height. A clear bit consumes the next explicit
 commitment. Explicit empties, set spare bits and any missing or leftover records are rejected.
 Expansion checks the representation only. Verify the resulting path against the intended root
 separately.

 The operation uses constant scratch space and at most Depth empty lookups.

 @tparam Depth Exact number of sibling positions to reconstruct.
 @tparam T Copyable commitment whose equality distinguishes every authenticated field.
 @tparam Empty Source of canonical empty subtree commitments.
 @param explicit_nodes Exact sequence of nonempty siblings in ascending height order.
 @param empty_bits Bitmap of exactly `1 + (Depth - 1) / 8` bytes, low bit first.
 @param path_nodes Destination of exactly Depth slots, starting with the leaf sibling.
 @param empty_at Returns the canonical empty commitment at the given height.
 @return Success, `error::insufficient_capacity` for a short destination,
 `error::invalid_parameters` for a long destination or malformed encoding, or the first lookup
 error.
 @pre All buffers are disjoint.
 @note Discard any partially expanded path on error.
*/
template <std::size_t Depth, class T, class Empty>
    requires(Depth > 0 && detail::sparse_empties<Empty, T> && std::copyable<T> &&
             std::equality_comparable<T>)
[[nodiscard]] boost::system::result<void> expand_sparse_proof(
    std::span<T const> explicit_nodes, std::span<std::uint8_t const> empty_bits,
    std::span<T> path_nodes, Empty const& empty_at) {
    if (path_nodes.size() < Depth) {
        return error::insufficient_capacity;
    }
    if (path_nodes.size() != Depth || empty_bits.size() != 1 + ((Depth - 1) / 8) ||
        explicit_nodes.size() > Depth) {
        return error::invalid_parameters;
    }
    if constexpr (Depth % 8 != 0) {
        if (empty_bits.back() >> (Depth % 8)) {
            return error::invalid_parameters;
        }
    }
    for (std::size_t node_height = 0; node_height < Depth; ++node_height) {
        auto zero_value = empty_at(auto(node_height));
        if (!zero_value.has_value()) {
            return zero_value.error();
        }
        if ((static_cast<unsigned>(empty_bits[node_height / 8]) >> (node_height % 8)) & 1u) {
            path_nodes[node_height] = std::move(*zero_value);
        } else {
            if (explicit_nodes.empty() || explicit_nodes.front() == *zero_value) {
                return error::invalid_parameters;
            }
            path_nodes[node_height] = explicit_nodes.front();
            explicit_nodes = explicit_nodes.subspan(1);
        }
    }
    if (!explicit_nodes.empty()) {
        return error::invalid_parameters;
    }
    return {};
}
}  // namespace webcpp::intrusive
#endif
