// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Compare ordered commitments across independent physical representations. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_DIFF_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_DIFF_HPP
#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/trees/concepts/traversal.hpp>

#include <boost/system/result.hpp>

#include <bit>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>

namespace webcpp::intrusive {
/// Expose two snapshots to the same comparison algorithm.
///
/// A read-only view supplies a leaf count, a domain identifier and a pointer lookup by
/// in-order position. The actual layout can differ on each side. For example, compare a dense
/// table in heap order with an external store indexed by position.
///
/// Provide a nonempty prefix of a perfect tree rounded up to the next power of two. Supply
/// clean values including padding. A null pointer indicates an unavailable value. Include
/// every rule and piece of context affecting equality in the domain.
///
/// @tparam View Borrowed source with a stable domain, extent and const lookup.
template <class View>
concept commitment_view = requires(View const& snapshot_view, std::size_t const node_id) {
    typename trees::stored_value_t<View>;
    { snapshot_view.leaf_count() } -> std::same_as<std::size_t>;
    snapshot_view.domain();
    { snapshot_view.find(node_id) } -> std::same_as<trees::stored_value_t<View> const*>;
};

namespace detail {
/// Shared constraints for heterogeneous views and the dense compatibility overload.
template <class Old, class New, class Sink>
concept comparable_views =
    commitment_view<Old> && commitment_view<New> &&
    requires(Old const& old_view, New const& new_view, Sink& copy_leaf, std::size_t const node_id) {
        { old_view.domain() == new_view.domain() } -> std::convertible_to<bool>;
        { *old_view.find(node_id) == *new_view.find(node_id) } -> std::convertible_to<bool>;
        {
            std::invoke(copy_leaf, node_id / 2, *new_view.find(node_id))
        } -> std::same_as<boost::system::result<void>>;
    };
}  // namespace detail

/// Report changed leaves in order while skipping equal subtrees.
///
/// Compare two clean snapshots of the same extent and domain. An equal root ends the walk
/// after one pair of reads. Equality compares complete commitments. It does not compare the
/// original payloads. A mismatch in extent, domain or padding is a conflict.
///
/// The sink receives the zero-based leaf ordinal and the replacement commitment by reference.
/// It may update the emitted source leaf but must preserve all pending reads. On failure the
/// sink retains its successful prefix. A caller requiring atomic application can stage edits
/// until the walk succeeds.
///
/// The traversal uses constant auxiliary space and two lookups per inspected pair. The result
/// counts pairs visited, including internal positions and skipped subtree roots.
///
/// @tparam Old Original snapshot representation.
/// @tparam New Replacement snapshot representation.
/// @tparam Sink Consumer of changed leaf ordinals and new commitments.
/// @param old_view Readable original commitments.
/// @param new_view Readable replacement commitments.
/// @param copy_leaf Called once per differing real leaf in ascending order.
/// @return The number of examined position pairs, or the first error.
template <commitment_view Old, commitment_view New, class Sink>
    requires detail::comparable_views<Old, New, Sink>
[[nodiscard]] boost::system::result<std::size_t> diff(Old const& old_view, New const& new_view,
                                                      Sink&& copy_leaf) {
    auto const leaf_count = old_view.leaf_count();
    if (!(old_view.domain() == new_view.domain()) || leaf_count != new_view.leaf_count()) {
        return error::conflict;
    }
    if (leaf_count == 0) {
        return error::invalid_parameters;
    }
    if (leaf_count > std::bit_floor(std::numeric_limits<std::size_t>::max())) {
        return error::overflow;
    }
    std::size_t visited_count = 0;
    auto const tree_width = std::bit_ceil(leaf_count);
    std::size_t first_leaf = 0;
    auto leaf_width = tree_width;
    for (;;) {
        // A subtree covering [first_leaf, first_leaf + leaf_width) is
        // rooted between the two halves of this aligned interval.
        auto const node_id = (first_leaf * 2) + (leaf_width - 1);
        auto const* left_value = old_view.find(node_id);
        auto const* right_value = new_view.find(node_id);
        ++visited_count;
        if (left_value == nullptr || right_value == nullptr) {
            return error::missing_node;
        }
        if (!(*left_value == *right_value)) {
            if (first_leaf >= leaf_count) {
                return error::conflict;
            }
            if (leaf_width > 1) {
                leaf_width /= 2;
                continue;
            }
            if (auto const written = std::invoke(copy_leaf, node_id / 2, *right_value); !written) {
                return written.error();
            }
        }
        first_leaf += leaf_width;
        if (first_leaf == tree_width) {
            break;
        }
        // The low set bit is the width of the next unvisited right subtree.
        // The cursor is now strictly between zero and the checked tree width.
        leaf_width = std::size_t{1} << static_cast<unsigned>(std::countr_zero(first_leaf));
    }
    return visited_count;
}
}  // namespace webcpp::intrusive
#endif
