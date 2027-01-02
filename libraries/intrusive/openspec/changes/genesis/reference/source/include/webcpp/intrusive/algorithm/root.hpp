// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Non-destructive finalization of an ordered prefix. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_ROOT_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_ROOT_HPP

#include <webcpp/intrusive/config.hpp>

#include <bit>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/trees/operations.hpp>

namespace webcpp::intrusive {
namespace detail {
/** Requires a copyable peak and checked operations for lone and absent roots. */
template <class Tail, class Empty, class T>
concept finishes_ordered_tree =
    std::copy_constructible<T> && requires(Tail& close_right, Empty& empty_root,
                                           T const& right_child, std::size_t const child_level) {
        {
            std::invoke(close_right, child_level, right_child)
        } -> std::same_as<boost::system::result<T>>;
        { std::invoke(empty_root) } -> std::same_as<boost::system::result<T>>;
    };
}  // namespace detail

namespace detail {
/** Folds peaks from right to left without publishing intermediate values. */
template <readable_frontier State, ordered_parent<frontier_value_t<State>> Parent, class Tail,
          class Empty>
    requires detail::finishes_ordered_tree<Tail, Empty, frontier_value_t<State>>
[[nodiscard]] boost::system::result<frontier_value_t<State>> final_root(State const& open_roots,
                                                                        Parent&& combine_nodes,
                                                                        Tail&& close_right,
                                                                        Empty&& empty_root) {
    auto const& peak_table = frontier_access<State>::access(open_roots);
    auto const leaf_total = peak_table.leaf_count();
    if (leaf_total == 0) {
        return std::invoke(empty_root);
    }
    auto child_level = static_cast<std::size_t>(std::countr_zero(leaf_total));
    auto const* first_peak = peak_table.peak(std::as_const(child_level));
    if (!first_peak) {
        return error::invalid_state;
    }
    std::optional<frontier_value_t<State>> right_child(*first_peak);
    using mask_type = std::common_type_t<frontier_count_t<State>, unsigned>;
    auto const occupied_levels = static_cast<mask_type>(leaf_total);
    auto const last_level = static_cast<std::size_t>(std::bit_width(leaf_total) - 1);
    for (std::size_t next_level = child_level + 1; next_level <= last_level; ++next_level) {
        if (((occupied_levels >> next_level) & 1u) == 0u) {
            continue;
        }
        auto const* left_child = peak_table.peak(std::as_const(next_level));
        if (!left_child) {
            return error::invalid_state;
        }
        while (child_level < next_level) {
            auto padded_node =
                std::invoke(close_right, std::as_const(child_level), std::as_const(*right_child));
            if (!padded_node.has_value()) {
                return padded_node.error();
            }
            right_child.emplace(std::move(*padded_node));
            ++child_level;
        }
        auto next_parent = std::invoke(combine_nodes, std::as_const(child_level), *left_child,
                                       std::as_const(*right_child));
        if (!next_parent.has_value()) {
            return next_parent.error();
        }
        right_child.emplace(std::move(*next_parent));
        ++child_level;
    }
    return std::move(*right_child);
}
}  // namespace detail

namespace trees {
/** Close a reduced prefix according to the rules bound to its level table. */
template <>
struct reduction_traits<level_layout> {
    /**
     Fold live peaks from right to left without changing the stored prefix.

     @tparam State Readable level table with a bound single-root reduction.
     @param open_roots Stable table or handle retaining the complete subtrees.
     @return A final commitment by value or the first lookup or reduction failure.
     @note One temporary right subtree suffices for every missing level.
    */
    template <readable_frontier State>
        requires webcpp::intrusive::detail::bound_rules<State> &&
                 root_reduction<typename State::traits_type, frontier_value_t<State>>
    [[nodiscard]] static boost::system::result<frontier_value_t<State>> fold(
        State const& open_roots) {
        auto const& tree_rules = open_roots.traits();
        using value_type = frontier_value_t<State>;
        return webcpp::intrusive::detail::final_root(
            open_roots,
            [&tree_rules](std::size_t const child_level, value_type const& left_child,
                          value_type const& right_child) {
                return tree_rules.parent(child_level, left_child, right_child);
            },
            [&tree_rules](std::size_t const child_level, value_type const& right_child) {
                return tree_rules.unpaired(child_level, right_child);
            },
            [&tree_rules] { return tree_rules.empty_root(); });
    }
};
}  // namespace trees

/**
    Computes a root from the existing peaks with explicit closing rules.

    Begin with a copy of the rightmost peak. When it is lower than the next
    peak on its left, call `close_right` once per missing height. At equal
    heights, pass the earlier peak first to `combine_nodes` and the running
    result second. Continue until every occupied level has contributed.

    For five leaves, the peaks cover four leaves and one leaf. The lone
    leaf rises from height zero to height two through two closing calls.
    A final parent joins the four-leaf peak on the left to that result.
    With just one peak the algorithm copies it directly. An empty prefix
    calls only `empty_root`.

    @tparam State Readable table or unconfigured handle with copyable commitments.
    @tparam Parent Operation combining ordered subtrees of the same height.
    @tparam Tail Operation raising a lone subtree by one height.
    @tparam Empty Nullary operation defining the result for zero leaves.
    @param open_roots Prefix to inspect, with one peak per set count bit.
    @param combine_nodes Parent operation consistent with the stored commitments.
    @param close_right Operation taking the child height and the unpaired commitment.
    @param empty_root Operation returning an empty commitment or an error.
    @pre The table remains stable and callbacks do not retain child references.
    @post The prefix, its iterators and its element references remain valid.
    @return The completed commitment, `error::invalid_state` if a required
    peak is absent, or the first callback error unchanged.
    @note For a successful nonempty prefix with `p` peaks there are exactly
    `p - 1` parent calls. The total number of parent and closing calls is
    logarithmic in the leaf count. Extra commitment storage is constant.
*/
template <readable_frontier State, ordered_parent<frontier_value_t<State>> Parent, class Tail,
          class Empty>
    requires detail::external_rules<State> &&
             detail::finishes_ordered_tree<Tail, Empty, frontier_value_t<State>>
[[nodiscard]] boost::system::result<frontier_value_t<State>> root(State const& open_roots,
                                                                  Parent&& combine_nodes,
                                                                  Tail&& close_right,
                                                                  Empty&& empty_root) {
    return detail::final_root(open_roots, combine_nodes, close_right, empty_root);
}

/**
    Queries a configured frontier without consuming its completed subtrees.

    The stored rules decide how to close incomplete right subtrees. For
    example, `unpaired(h, child)` may duplicate the child, combine it with
    an empty sibling at height `h`, or promote it unchanged. This operation
    runs only when the rightmost partial tree must rise to meet an earlier
    peak. Real siblings always use `parent` in their original order.

    For an empty prefix the result comes from `empty_root()`. A single
    peak is copied with no parent call. The result is returned by value,
    so the caller can retain it while continuing to append.

    @tparam State Readable frontier with a bound single-root reduction.
    @param open_roots Prefix to inspect through its const rules and level table.
    @pre The table and reduction semantics remain stable during the call.
    @post The table, iterators and references are unchanged even on failure.
    @return The computed commitment, `error::invalid_state` for a missing
    required peak, or the first error returned by the rules.
    @note At most one closing or parent operation per visited height and
    constant extra commitment storage. Repeating a query repeats the work.
*/
template <readable_frontier State>
    requires detail::bound_rules<State> &&
             root_reduction<typename State::traits_type, frontier_value_t<State>>
[[nodiscard]] boost::system::result<frontier_value_t<State>> root(State const& open_roots) {
    return trees::reduction_traits<level_layout>::fold(open_roots);
}
}  // namespace webcpp::intrusive
#endif
