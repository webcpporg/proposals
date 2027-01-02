// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Arithmetic binary geometry in the public in-order numbering of RFC 9420. */
#ifndef WEBCPP_INTRUSIVE_GEOMETRY_HPP
#define WEBCPP_INTRUSIVE_GEOMETRY_HPP
#include <webcpp/intrusive/config.hpp>

#include <bit>
#include <cstddef>
#include <optional>
#include <ranges>

namespace webcpp::intrusive {
/**
    Pair one ancestor with the root of the subtree across the path.

    Each step describes the edge from the current node up to `parent`. Its `sibling` is the other
    child of that parent. Keeping the pair together lets a filter discard a step without losing
    alignment between the direct path and the copath.
*/
struct path_step {
    std::size_t parent;   ///< Parent of the node just visited.
    std::size_t sibling;  ///< Root of the other child subtree.
    /**
        Compare the two ordered pairs of indices.

        @return True if both parent indices and both sibling indices match.
    */
    constexpr bool operator==(path_step const&) const = default;
};

/** Ordered children of one internal position in a perfect binary tree. */
struct child_pair {
    std::size_t left;   ///< Root of the left subtree.
    std::size_t right;  ///< Root of the right subtree.
};

/**
    Locate positions in a perfect binary tree using in-order numbering.

    A tree of `L` leaves has `2 * L - 1` logical positions. Leaves occupy the even positions,
    including any blank leaves. The root is at `L - 1`. For example, four leaves occupy positions 0,
    2, 4 and 6 under root 3.

    The object stores just the leaf count. Position queries and view construction take constant
    time, except `lca` and `distance` which walk up the tree. All operations use constant auxiliary
    space. Payloads and occupancy belong to the caller.
*/
class perfect_tree {
    std::size_t extent_;
    using index_result = std::optional<std::size_t>;

    static constexpr std::size_t scale(std::size_t node_id) noexcept {
        return std::size_t{1} << static_cast<unsigned>(std::countr_one(node_id));
    }

    // For a valid nonroot the scale is at most half the leaf count.
    static constexpr std::size_t parent_of_nonroot(std::size_t node_id) noexcept {
        auto const node_scale = scale(node_id);
        return ((node_id & (node_scale * 2)) != 0u) ? node_id - node_scale : node_id + node_scale;
    }

public:
    /**
        Construct a shape from its logical leaf count.

        @param leaf_count Requested capacity, including blank leaves.
        @post A positive power of two yields a valid shape. Every other count yields an invalid
            shape with zero positions.
    */
    explicit constexpr perfect_tree(std::size_t leaf_count) noexcept
        : extent_(std::has_single_bit(leaf_count) ? leaf_count : 0) {}

    /**
        Check whether construction produced a usable shape.

        @return True if the leaf count is a positive power of two.
    */
    [[nodiscard]] constexpr bool valid() const noexcept { return extent_ != 0; }

    /**
        Count positions at the bottom level.

        @return The logical leaf capacity, or zero for an invalid shape.
    */
    [[nodiscard]] constexpr std::size_t leaf_count() const noexcept { return extent_; }

    /**
        Count all leaf and internal positions.

        @return The exclusive upper bound on in-order indices, or zero for an invalid shape.
    */
    [[nodiscard]] constexpr std::size_t size() const noexcept {
        return (extent_ != 0u) ? extent_ + (extent_ - 1) : 0;
    }

    /**
        Locate the top of the tree.

        @return The middle in-order index, or `size()` for an invalid shape.
        @note A singleton and an invalid shape both return zero. Use `valid()` to distinguish them.
    */
    [[nodiscard]] constexpr std::size_t root() const noexcept {
        return (extent_ != 0u) ? extent_ - 1 : 0;
    }

    /**
        Test membership in the logical shape regardless of occupancy.

        @param node_id In-order position to test.
        @return True if `node_id` is less than `size()`, including at a blank position.
    */
    [[nodiscard]] constexpr bool contains(std::size_t node_id) const noexcept {
        return node_id < size();
    }

    /**
        Translate a left-to-right leaf ordinal to a node position.

        @param leaf_id Zero-based leaf ordinal.
        @return Twice the ordinal if it is below `leaf_count()`, otherwise an empty optional.
    */
    [[nodiscard]] constexpr index_result leaf(std::size_t leaf_id) const noexcept {
        if (leaf_id >= extent_) {
            return {};
        }
        return leaf_id * 2;
    }

    /**
        Enumerate every logical position in order.

        @return A self-contained view over the half-open interval `[0, size())`. The view can
            outlive the shape.
    */
    [[nodiscard]] constexpr auto nodes() const noexcept {
        return std::views::iota(std::size_t{}, size());
    }

    /**
        Resolve both children in constant time with one check of the parent.

        @param node_id In-order position to inspect.
        @return Both indices in left-to-right order, or an empty optional at a leaf or outside
            the shape. Payload occupancy does not affect this query.
    */
    [[nodiscard]] constexpr std::optional<child_pair> children(std::size_t node_id) const noexcept {
        if (!contains(node_id) || (node_id & 1u) == 0u) {
            return {};
        }
        auto const half_width = scale(node_id) / 2;
        return child_pair{.left = node_id - half_width, .right = node_id + half_width};
    }

    /**
        Locate the root of the left subtree.

        @param node_id In-order parent position.
        @return The left child index, or an empty optional at a leaf or outside the shape.
    */
    [[nodiscard]] constexpr index_result left(std::size_t node_id) const noexcept {
        auto const child_ids = children(node_id);
        return child_ids ? index_result{child_ids->left} : std::nullopt;
    }

    /**
        Locate the root of the right subtree.

        @param node_id In-order parent position.
        @return The right child index, or an empty optional at a leaf or outside the shape.
    */
    [[nodiscard]] constexpr index_result right(std::size_t node_id) const noexcept {
        auto const child_ids = children(node_id);
        return child_ids ? index_result{child_ids->right} : std::nullopt;
    }

    /**
        Move one edge towards the root.

        @param node_id In-order position to ascend from.
        @return The parent index, or an empty optional at the root or outside the shape.
    */
    [[nodiscard]] constexpr index_result parent(std::size_t node_id) const noexcept {
        if (!contains(node_id) || node_id == root()) {
            return {};
        }
        return parent_of_nonroot(node_id);
    }

    /**
        Locate the other child of the same parent.

        @param node_id In-order position of one child.
        @return The sibling index, or an empty optional at the root or outside the shape.
    */
    [[nodiscard]] constexpr index_result sibling(std::size_t node_id) const noexcept {
        if (!contains(node_id) || node_id == root()) {
            return {};
        }
        return node_id ^ (scale(node_id) * 2);
    }

    /**
        Measure a position from the root.

        @param node_id In-order position to measure.
        @return The number of edges to the root, zero at the root, or an empty optional outside the
            shape.
    */
    [[nodiscard]] constexpr index_result depth(std::size_t node_id) const noexcept {
        if (!contains(node_id)) {
            return {};
        }
        return std::countr_zero(extent_) - std::countr_one(node_id);
    }

    /**
        Walk from a position to the root with the matching sibling at each step.

        For four leaves, starting at position 0 gives the pairs `(1, 2)` and `(3, 5)`. The view
        calculates each pair in constant time and can outlive the shape. Keep the view alive when
        retaining its iterators.

        @param node_id Starting in-order position.
        @return A lazy range of `path_step` values, nearest parent first and root last. The range is
            empty at the root or outside the shape.
    */
    [[nodiscard]] constexpr auto path_steps(std::size_t node_id) const noexcept {
        return std::views::iota(std::size_t{}, depth(node_id).value_or(0)) |
               std::views::transform([node_id](std::size_t step_index) {
                   auto const node_scale = scale(node_id) << step_index;
                   auto const child_index = (node_id & ~((node_scale * 2) - 1)) | (node_scale - 1);
                   return path_step{
                       .parent = (child_index & (node_scale * 2)) ? child_index - node_scale
                                                                  : child_index + node_scale,
                       .sibling = child_index ^ (node_scale * 2),
                   };
               });
    }

    /**
        Find the deepest ancestor common to two positions.

        Each endpoint counts as its own ancestor. The search makes at most twice the tree height in
        parent steps.

        @param left_id First in-order position.
        @param right_id Second in-order position.
        @return The common ancestor index, or an empty optional if either position lies outside the
            shape.
    */
    [[nodiscard]] constexpr index_result lca(std::size_t left_id,
                                             std::size_t right_id) const noexcept {
        if (!contains(left_id) || !contains(right_id)) {
            return {};
        }
        while (left_id != right_id) {
            auto& lower_id = scale(left_id) <= scale(right_id) ? left_id : right_id;
            // The root alone has maximal scale, so the lower endpoint is never the root.
            lower_id = parent_of_nonroot(lower_id);
        }
        return left_id;
    }

    /**
        Measure the unique path between two positions.

        The calculation finds the lowest common ancestor in time proportional to the tree height in
        the worst case.

        @param left_id First in-order position.
        @param right_id Second in-order position.
        @return The number of edges between the positions, or an empty optional if either position
            lies outside the shape.
    */
    [[nodiscard]] constexpr index_result distance(std::size_t left_id,
                                                  std::size_t right_id) const noexcept {
        auto common_id = lca(left_id, right_id);
        if (!common_id) {
            return {};
        }
        // A valid common ancestor establishes all three positions. The
        // extent cancels in the difference of the three depths.
        auto const common_height = static_cast<std::size_t>(std::countr_one(*common_id));
        return (2 * common_height) - std::countr_one(left_id) - std::countr_one(right_id);
    }
};
}  // namespace webcpp::intrusive
#endif
