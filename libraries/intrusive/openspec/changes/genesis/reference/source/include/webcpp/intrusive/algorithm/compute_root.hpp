// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Ordered root from a range or iterator and sentinel. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_COMPUTE_ROOT_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_COMPUTE_ROOT_HPP

#include <webcpp/intrusive/config.hpp>

#include <boost/system/result.hpp>
#include <concepts>
#include <functional>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>
#include <webcpp/intrusive/algorithm/assign_range.hpp>
#include <webcpp/intrusive/algorithm/root.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>

namespace webcpp::intrusive {
/**
    Replaces a frontier from an iterator sequence and returns its ordered root.

    This overload takes the three operations explicitly. It clears the table
    once, projects the input in order and appends each ready commitment.
    It then calls `root` on the retained peaks. A source with a different
    sentinel type works without a preliminary pass or a known length.

    If the frontier fills, the accepted replacement prefix remains available.
    An error during closing leaves the entire new prefix in place, so a caller
    can retry `root` without reading the input again. The old sequence is
    discarded even if the first append fails.

    @tparam Input Iterator supplying the input in a single pass.
    @tparam Sentinel End marker comparable with the input iterator.
    @tparam State Resettable frontier or table accepting explicit operations.
    @tparam Parent Ordered operation on two equal-height commitments.
    @tparam Tail Operation lifting a lone rightmost subtree one level.
    @tparam Empty Operation for the empty sequence.
    @tparam Projection Selector from which a commitment can be constructed.
    @param input_first First input in the half-open sequence.
    @param input_last End marker, never dereferenced.
    @param open_roots Table to clear and use for the new sequence.
    @param combine_nodes Operation taking child height, left child and right child.
    @param close_right Operation taking child height and a lone commitment.
    @param empty_root Nullary operation invoked only when there are no inputs.
    @param project_leaf Projection applied once to each attempted input.
    @pre Inputs and their projections are disjoint from the writable slots.
    Callbacks must preserve the table and the meaning of stored commitments.
    @return The root by value, the first append error, or the first finalization error.
    @note Clearing invalidates all old iterators and references. In addition to
    the reset, processing `n` leaves takes linear work in reduction calls and
    requires `required_levels(n)` slots plus constant temporary commitment storage.
*/
template <std::input_iterator Input, std::sentinel_for<Input> Sentinel, resettable_frontier State,
          ordered_parent<frontier_value_t<State>> Parent, class Tail, class Empty,
          class Projection = std::identity>
    requires detail::external_rules<State> &&
             detail::finishes_ordered_tree<Tail, Empty, frontier_value_t<State>> &&
             std::is_nothrow_move_constructible_v<frontier_value_t<State>> &&
             std::constructible_from<
                 frontier_value_t<State>,
                 std::invoke_result_t<Projection&, std::iter_reference_t<Input>>>
[[nodiscard]] boost::system::result<frontier_value_t<State>> compute_root(
    Input input_first, Sentinel input_last, State& open_roots, Parent&& combine_nodes,
    Tail&& close_right, Empty&& empty_root, Projection project_leaf = {}) {
    if (auto const read_result = webcpp::intrusive::assign_range(
            open_roots, std::move(input_first), input_last, combine_nodes, std::move(project_leaf));
        !read_result) {
        return read_result.error();
    }
    return webcpp::intrusive::root(open_roots, combine_nodes, close_right, empty_root);
}

/**
    Builds a root from a range of ready commitments with explicit reduction rules.

    For a range of records, pass a member pointer as the last argument to
    select a stored commitment. Size the level table with `required_levels`
    when a maximum length is known. The algorithm accepts a single-pass
    range and never materializes all its elements.

    The supplied operations distinguish combining a real pair from closing
    a lone rightmost subtree. Only the latter may need padding or duplication.
    For an empty range the table is cleared and only the empty rule is invoked.

    @tparam Range Input range visited in iteration order.
    @tparam State Resettable frontier or table accepting explicit operations.
    @tparam Parent Ordered parent operation.
    @tparam Tail Operation advancing an unpaired subtree to the next height.
    @tparam Empty Rule for zero leaves.
    @tparam Projection Callable or pointer selecting a ready commitment.
    @param leaf_range Source of ordered records, possibly a temporary.
    @param open_roots Destination that retains the new peaks after finalization.
    @param combine_nodes Operation receiving a child height and two ordered commitments.
    @param close_right Operation receiving a child height and the lone rightmost commitment.
    @param empty_root Nullary operation defining the empty result.
    @param project_leaf Selection applied once per attempted element.
    @pre Input storage is disjoint from the table. Any data borrowed by stored
    commitments must remain alive while those commitments are used.
    @return The root, or the original append or closing error. An append error
    leaves the accepted replacement prefix. A closing error preserves all new peaks.
    @note Old iterators and references are invalidated by the reset. For `n`
    leaves the algorithm makes one pass, uses logarithmic table space and
    performs a linear number of reduction calls in addition to the reset.
*/
template <std::ranges::input_range Range, resettable_frontier State,
          ordered_parent<frontier_value_t<State>> Parent, class Tail, class Empty,
          class Projection = std::identity>
    requires detail::external_rules<State> &&
             detail::finishes_ordered_tree<Tail, Empty, frontier_value_t<State>> &&
             std::is_nothrow_move_constructible_v<frontier_value_t<State>> &&
             std::constructible_from<
                 frontier_value_t<State>,
                 std::invoke_result_t<Projection&, std::ranges::range_reference_t<Range>>>
[[nodiscard]] boost::system::result<frontier_value_t<State>> compute_root(
    Range&& leaf_range, State& open_roots, Parent&& combine_nodes, Tail&& close_right,
    Empty&& empty_root, Projection project_leaf = {}) {
    return webcpp::intrusive::compute_root(std::ranges::begin(leaf_range),
                                           std::ranges::end(leaf_range), open_roots, combine_nodes,
                                           close_right, empty_root, std::move(project_leaf));
}

/**
    Consumes a sequence once and finalizes it with the frontier's bound rules.

    The projection selects what the leaf rule sees. A compatible `leaf`
    operation converts that input before a carry. The parent operation then
    combines completed subtrees in input order. When the sentinel is reached,
    the bound closing rules determine the result for the retained peaks.

    The algorithm stops at the first unsuccessful append, without advancing
    past that element or trying to close an incomplete input. A single-pass
    iterator may already have consumed the failing record.

    @tparam Input Iterator over input values, references or proxies.
    @tparam Sentinel End marker, possibly of a different type.
    @tparam State Resettable frontier with bound leaf and single-root rules.
    @tparam Projection Callable or member pointer selecting a rule input.
    @param input_first First record of the half-open input sequence.
    @param input_last End marker for the sequence.
    @param open_roots Frontier whose previous prefix is discarded.
    @param project_leaf Selection performed before the bound conversion.
    @pre The sequence remains valid and disjoint from the frontier's slots.
    @return The completed root or the first storage, conversion or reduction error.
    A failed append retains the accepted prefix. A failed close retains all peaks.
    @note Reset invalidates all old iterators and references. The number of
    rule calls is linear in the input length plus one for an empty sequence.
    The frontier supplies the levels and only constant extra storage is used.
*/
template <std::input_iterator Input, std::sentinel_for<Input> Sentinel, resettable_frontier State,
          class Projection = std::identity>
    requires detail::accepts_leaf<
                 State, std::invoke_result_t<Projection&, std::iter_reference_t<Input>>> &&
             root_reduction<typename State::traits_type, frontier_value_t<State>>
[[nodiscard]] boost::system::result<frontier_value_t<State>> compute_root(
    Input input_first, Sentinel input_last, State& open_roots, Projection project_leaf = {}) {
    if (auto const read_result = webcpp::intrusive::assign_range(
            open_roots, std::move(input_first), input_last, std::move(project_leaf));
        !read_result) {
        return read_result.error();
    }
    return webcpp::intrusive::root(open_roots);
}

/**
    Computes the root of an input range with one configured frontier.

    This is the one-call form of `assign_range` followed by `root`. It starts
    a new prefix on every call. To extend an existing prefix across batches,
    call `append_range` for each batch and `root` when a result is needed.

    For a range of records, use the optional projection to select the field
    accepted by the leaf rule. No input iterator is returned or retained.
    The completed peaks remain available for inspection or further appends.
    An empty range calls `empty_root()` after clearing the old prefix.

    @tparam Range Ordered input range, including single-pass ranges.
    @tparam State Resettable frontier whose bound rules can produce a single root.
    @tparam Projection Callable or pointer to a member of the input record.
    @param leaf_range Records to consume in order.
    @param open_roots Frontier supplying storage, count and rules.
    @param project_leaf Optional selection applied once per attempted record.
    @pre The range does not refer to slots cleared by this operation.
    Any data retained by a commitment outlives that commitment.
    @return The root by value or the first error. On ingestion failure the
    accepted part of the new sequence remains. On finalization failure the
    entire new sequence is represented and `root` may be retried.
    @note One table reset invalidates all previous iterators and references.
    For `n` leaves allow `required_levels(n)` slots. There are `n` projections
    on success and a linear number of reduction calls, with constant internal
    commitment storage.
*/
template <std::ranges::input_range Range, resettable_frontier State,
          class Projection = std::identity>
    requires detail::accepts_leaf<
                 State, std::invoke_result_t<Projection&, std::ranges::range_reference_t<Range>>> &&
             root_reduction<typename State::traits_type, frontier_value_t<State>>
[[nodiscard]] boost::system::result<frontier_value_t<State>> compute_root(
    Range&& leaf_range, State& open_roots, Projection project_leaf = {}) {
    return webcpp::intrusive::compute_root(std::ranges::begin(leaf_range),
                                           std::ranges::end(leaf_range), open_roots,
                                           std::move(project_leaf));
}
}  // namespace webcpp::intrusive
#endif
