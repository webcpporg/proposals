// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Prefix consistency for ordered append-only logs with power-of-two splits. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_CONSISTENCY_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_CONSISTENCY_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/error.hpp>

#include <array>
#include <bit>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <span>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {
/**
 Identifies a half-open interval of leaves in an ordered log.

 For a nonempty interval, align the first ordinal to the smallest power of two covering its length.
 For example, the interval from ordinal four up to seven is valid in a seven-leaf log. A zero
 origin selects a prefix, while a singleton selects one leaf for inclusion.
*/
struct log_interval {
    /** Zero-based ordinal of the first included leaf. */
    std::size_t first;
    /** Exclusive end ordinal, equal to the start for an empty interval. */
    std::size_t last;

    /**
     Checks bounds and power-of-two alignment in constant time.

     Empty intervals are allowed at any boundary, including the end of the log. The calculation
     supports lengths whose next power of two would exceed the integer representation.

     @param tree_size Number of entries in the enclosing log.
     @return True if the endpoints are ordered, both are in bounds and the start satisfies the
     alignment required by the length.
    */
    [[nodiscard]] constexpr bool valid_for(std::size_t tree_size) const noexcept {
        if (last > tree_size || first > last) {
            return false;
        }
        return first == last || std::countr_zero(first) >= std::bit_width(last - first - 1);
    }
};

namespace detail {
// Record only intervals. Every descent strictly decreases the maximum subtree height.
/** Intervals needed to authenticate a prefix. */
struct prefix_route {
    /** One half-open interval of log leaves. */
    struct interval {
        /** Zero-based starting leaf of the interval. */
        std::size_t offset;
        /** Number of leaves in the interval. */
        std::size_t count;
    };

    /** Intervals supplying the witness in descent order. */
    std::array<interval, std::numeric_limits<std::size_t>::digits> siblings{};
    /** Number of active levels. */
    std::size_t depth{};
    /** Subtree from which verification starts. */
    interval seed{};

    /** Whether the seed must come from the proof. */
    bool external_seed{};

    /** Intervals needed to authenticate a prefix. */
    constexpr prefix_route(log_interval source_range, std::size_t new_size) noexcept {
        auto const old_size = source_range.last - source_range.first;
        if (old_size == 0u) {
            return;
        }
        std::size_t first_leaf = 0;
        while (first_leaf + new_size > source_range.last || first_leaf < source_range.first) {
            auto const left_count = std::bit_floor(new_size - 1);
            if (source_range.last <= first_leaf + left_count) {
                siblings[depth++] = {
                    .offset = first_leaf + left_count,
                    .count = new_size - left_count,
                };
                new_size = left_count;
            } else {
                siblings[depth++] = {.offset = first_leaf, .count = left_count};
                first_leaf += left_count;
                new_size -= left_count;
            }
        }
        // Once both left endpoints agree the seed is the authenticated old root.
        seed = {.offset = first_leaf, .count = new_size};
        external_seed = first_leaf != source_range.first;
    }

    /** Number of items in this representation. */
    [[nodiscard]] constexpr std::size_t size() const noexcept {
        return depth + static_cast<std::size_t>(external_seed);
    }
};
}  // namespace detail

/**
 Computes the exact witness length for an aligned log interval.

 The size includes a starting subtree commitment when the verifier must reconstruct the interval
 root from smaller subtrees. Empty intervals and the whole log need no witness. The route takes
 logarithmic time in the log size and at most one sibling interval per bit of `size_t`.

 @param source_range Interval whose existing commitment is to be authenticated.
 @param new_size Number of leaves in the enclosing log.
 @return The number of commitment slots required or `error::invalid_parameters` for an unaligned,
 reversed or out-of-bounds interval.
*/
[[nodiscard]] inline boost::system::result<std::size_t> consistency_size(
    log_interval source_range, std::size_t new_size) noexcept {
    if (!source_range.valid_for(new_size)) {
        return error::invalid_parameters;
    }
    return detail::prefix_route(source_range, new_size).size();
}

/**
 Writes an ordered log witness for an aligned interval.

 The log splits each nonsingleton subtree at the largest power of two strictly below its length.
 When needed, the first proof entry seeds both reconstructions. Remaining siblings appear from the
 smallest enclosing subtree towards the root. A singleton produces an inclusion witness.

 The operation checks the interval and capacity before calling the reader. It uses one read per
 output commitment, with logarithmic work and a fixed route bounded by the number of bits in
 `size_t`.

 @tparam T Commitment assignable to an output slot.
 @tparam Extent Fixed size of the output span or `std::dynamic_extent`.
 @tparam Reader Callable returning `boost::system::result<T>` for a first ordinal and a count.
 @param source_range Aligned interval of leaves in the enclosing log.
 @param new_size Number of leaves available in the snapshot.
 @param read_subtree Returns the root of exactly the requested contiguous subtree.
 @param proof_output Disjoint writable storage sized by `consistency_size(source_range, new_size)`.
 @return The written count, `error::invalid_parameters` for an invalid interval,
 `error::insufficient_capacity` for a short output, or the reader's error.
 @pre The reader observes a stable snapshot for the whole operation.
 @note Discard partial output after a failed read.
*/
template <class T, std::size_t Extent, class Reader>
    requires std::same_as<std::invoke_result_t<Reader&, std::size_t, std::size_t>,
                          boost::system::result<T>>
[[nodiscard]] boost::system::result<std::size_t> make_consistency_proof(
    log_interval source_range, std::size_t new_size, Reader&& read_subtree,
    std::span<T, Extent> proof_output) {
    if (!source_range.valid_for(new_size)) {
        return error::invalid_parameters;
    }
    auto proof_route = detail::prefix_route(source_range, new_size);
    if (proof_output.size() < proof_route.size()) {
        return error::insufficient_capacity;
    }
    auto const proof_size = proof_route.size();
    for (std::size_t out_index = 0; out_index < proof_size; ++out_index) {
        auto const node_interval = out_index == 0 && proof_route.external_seed
                                       ? proof_route.seed
                                       : proof_route.siblings[--proof_route.depth];
        auto node_value = std::invoke(read_subtree, node_interval.offset, node_interval.count);
        if (!node_value.has_value()) {
            return node_value.error();
        }
        proof_output[out_index] = std::move(*node_value);
    }
    return proof_size;
}

/**
 Authenticates the root of an aligned interval within a larger ordered log.

 The verifier reconstructs the interval and enclosing roots in parallel. A full interval compares
 the roots directly. A proper empty interval succeeds with no evidence, so the caller must check
 the canonical empty commitment independently. The proof must have exactly the required length even
 in these boundary cases.

 The route holds at most one sibling interval per bit of `size_t`. Each visited level requires at
 most two combinations. Only the two running commitments are accumulated.

 @tparam T Copyable commitment whose equality covers all authenticated fields.
 @tparam Parent Callable returning `boost::system::result<T>` for two child commitments.
 @param old_root Independently established commitment for the selected interval.
 @param source_range Interval covered by the earlier commitment.
 @param new_root Trusted commitment for the entire log.
 @param new_size Number of leaves covered by the new root.
 @param proof_path Borrowed witness in the order produced by `make_consistency_proof`.
 @param combine_nodes Combines the left and right children using the log's parent rule.
 @return True for a consistent pair and false for a well-formed mismatch. An invalid interval or
 inexact proof length gives `error::invalid_parameters`. Combination errors propagate unchanged.
*/
template <std::equality_comparable T, class Parent>
    requires std::copyable<T> && std::same_as<std::invoke_result_t<Parent&, T const&, T const&>,
                                              boost::system::result<T>>
[[nodiscard]] boost::system::result<bool> verify_consistency(
    T const& old_root, log_interval source_range, T const& new_root, std::size_t new_size,
    std::span<std::type_identity_t<T> const> proof_path, Parent&& combine_nodes) {
    if (!source_range.valid_for(new_size)) {
        return error::invalid_parameters;
    }
    auto proof_route = detail::prefix_route(source_range, new_size);
    if (proof_path.size() != proof_route.size()) {
        return error::invalid_parameters;
    }
    if (source_range.first == 0 && source_range.last == new_size) {
        return old_root == new_root;
    }
    if (source_range.first == source_range.last) {
        return true;
    }
    std::size_t next_index = 0;
    auto prior_value = proof_route.external_seed ? proof_path[next_index++] : old_root;
    auto later_value = prior_value;
    while (proof_route.depth) {
        auto const node_interval = proof_route.siblings[--proof_route.depth];
        auto const& sibling_node = proof_path[next_index++];
        bool const on_left = node_interval.offset < proof_route.seed.offset;
        if (on_left && node_interval.offset >= source_range.first) {
            auto merged_prior =
                std::invoke(combine_nodes, sibling_node, std::as_const(prior_value));
            if (!merged_prior.has_value()) {
                return merged_prior.error();
            }
            prior_value = std::move(*merged_prior);
        }
        auto merged_later =
            on_left ? std::invoke(combine_nodes, sibling_node, std::as_const(later_value))
                    : std::invoke(combine_nodes, std::as_const(later_value), sibling_node);
        if (!merged_later.has_value()) {
            return merged_later.error();
        }
        later_value = std::move(*merged_later);
    }
    return prior_value == old_root && later_value == new_root;
}

/**
 Sizes an append-only consistency proof for a prefix starting at ordinal zero.

 The calculation follows the logarithmic split route of the larger log. Equal sizes and an empty
 prefix require no proof entries.

 @param old_size Number of entries committed by the earlier root.
 @param new_size Number of entries committed by the later root.
 @return The exact commitment count or `error::invalid_parameters` if the earlier size exceeds the
 later size.
*/
[[nodiscard]] inline boost::system::result<std::size_t> consistency_size(
    std::size_t old_size, std::size_t new_size) noexcept {
    return consistency_size(log_interval{.first = 0, .last = old_size}, new_size);
}

/**
 Writes a consistency proof for the first entries of an append-only log.

 The prefix rule follows RFC 9162 section 2.1 for nonempty prefixes. A zero-length prefix
 additionally admits an empty witness. The algorithm takes logarithmic time plus the cost of one
 read per output element.

 @tparam T Commitment assignable to an output slot.
 @tparam Extent Fixed size of the output span or `std::dynamic_extent`.
 @tparam Reader Callable returning a fallible commitment for a contiguous interval.
 @param old_size Number of entries in the earlier prefix.
 @param new_size Number of entries in the later snapshot.
 @param read_subtree Reads the root for a zero-based first ordinal and a leaf count.
 @param proof_output Writable buffer of at least `consistency_size(old_size, new_size)` elements.
 @return The number written, `error::invalid_parameters` for reversed sizes,
 `error::insufficient_capacity` for a short buffer, or the first reader error.
 @pre Keep the source stable and disjoint from the output.
 @note Discard any partial proof if a read fails.
*/
template <class T, std::size_t Extent, class Reader>
    requires std::same_as<std::invoke_result_t<Reader&, std::size_t, std::size_t>,
                          boost::system::result<T>>
[[nodiscard]] boost::system::result<std::size_t> make_consistency_proof(
    std::size_t old_size, std::size_t new_size, Reader&& read_subtree,
    std::span<T, Extent> proof_output) {
    return make_consistency_proof(log_interval{.first = 0, .last = old_size}, new_size,
                                  read_subtree, proof_output);
}

/**
 Checks that an earlier log is a prefix of the later log.

 An equal-size proof must be empty and the roots must match. With a nonempty later log, a zero-size
 prefix succeeds for any earlier root when the proof is empty. Enforce any application rule for
 authenticating or rejecting the empty prefix separately. The verifier uses logarithmically many
 combinations and bounded local storage.

 @tparam T Copyable, equality-comparable log commitment.
 @tparam Parent Fallible operation on two ordered child commitments.
 @param old_root Trusted root of the earlier prefix.
 @param old_size Leaf count authenticated with the earlier root.
 @param new_root Trusted root of the later log.
 @param new_size Leaf count authenticated with the later root.
 @param proof_path Exactly the commitments emitted for this pair of sizes.
 @param combine_nodes Computes the parent from its left and right children in order.
 @return True for a consistent prefix and false for a well-shaped mismatch. Reversed sizes or an
 incorrect witness length give `error::invalid_parameters`. Parent errors propagate unchanged.
*/
template <std::equality_comparable T, class Parent>
    requires std::copyable<T> && std::same_as<std::invoke_result_t<Parent&, T const&, T const&>,
                                              boost::system::result<T>>
[[nodiscard]] boost::system::result<bool> verify_consistency(
    T const& old_root, std::size_t old_size, T const& new_root, std::size_t new_size,
    std::span<std::type_identity_t<T> const> proof_path, Parent&& combine_nodes) {
    return verify_consistency(old_root, log_interval{.first = 0, .last = old_size}, new_root,
                              new_size, proof_path, combine_nodes);
}
}  // namespace webcpp::intrusive
#endif
