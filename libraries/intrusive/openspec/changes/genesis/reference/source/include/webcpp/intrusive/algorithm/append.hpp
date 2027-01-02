// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Ordered binary carry and one-pass input ingestion. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_APPEND_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_APPEND_HPP

#include <webcpp/intrusive/config.hpp>

#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/trees/concepts/mutation.hpp>
#include <webcpp/intrusive/trees/operations.hpp>

namespace webcpp::intrusive::trees {
/** Extend a level table by one ordered leaf with a single publication. */
template <>
struct growth_traits<append_only, level_layout> {
    /**
     Locate the free level reached after combining every lower peak.

     @tparam Count Unsigned leaf counter.
     @param leaf_total Count before the insertion.
     @param leaf_limit Largest prefix supported by the table.
     @return The destination height, overflow for an exhausted counter or
     insufficient capacity for a full table.
    */
    template <webcpp::intrusive::detail::peak_count Count>
    [[nodiscard]] static boost::system::result<std::size_t> next_level(Count leaf_total,
                                                                       Count leaf_limit) {
        if (leaf_total == std::numeric_limits<Count>::max()) {
            return error::overflow;
        }
        if (leaf_total >= leaf_limit) {
            return error::insufficient_capacity;
        }
        return topology_traits<binary_topology>::carries(leaf_total);
    }

    /**
     Append one input to a frontier selected through `frontier_access`.

     Check capacity before converting the leaf. Combine the lower occupied
     peaks as left children in increasing height order. Publish the final
     carry once, after every conversion and combination has succeeded.

     @tparam State Writable table or adapted frontier.
     @tparam Ref Input accepted by the bound rules or a ready commitment.
     @tparam Parent Ordered operation on two commitments at the same height.
     @param open_roots Prefix to extend.
     @param leaf_input Input forwarded to the conversion or commitment constructor.
     @param combine_nodes Operation receiving child height, left child and right child.
     @pre The operation agrees with the existing peaks and any bound rules.
     Neither the input nor the callbacks may mutate the table or retain child references.
     @return Success, the count or capacity error from `next_level`, invalid state
     for a missing peak, or the original conversion or parent error.
     @post Failure preserves the prefix and its iterators. Success adds one leaf
     and invalidates prior peak references and iterators.
     @note Constant temporary storage and one combination per trailing one bit.
    */
    template <appendable_frontier State, class Ref, ordered_parent<frontier_value_t<State>> Parent>
        requires webcpp::intrusive::detail::accepts_leaf<State, Ref> ||
                 (webcpp::intrusive::detail::external_rules<State> &&
                  std::constructible_from<frontier_value_t<State>, Ref> &&
                  std::is_nothrow_move_constructible_v<frontier_value_t<State>>)
    [[nodiscard]] static boost::system::result<void> append(State& open_roots, Ref&& leaf_input,
                                                            Parent&& combine_nodes) {
        auto& peak_table = frontier_access<State>::access(open_roots);
        auto const leaf_total = std::as_const(peak_table).leaf_count();
        auto const destination = next_level(leaf_total, peak_table.leaf_capacity());
        if (!destination) {
            return destination.error();
        }
        auto const carry_level = *destination;
        std::optional<frontier_value_t<State>> carried_value;
        if constexpr (requires {
                          std::as_const(open_roots).traits().leaf(std::forward<Ref>(leaf_input));
                      }) {
            auto next_leaf = std::as_const(open_roots).traits().leaf(std::forward<Ref>(leaf_input));
            if (!next_leaf.has_value()) {
                return next_leaf.error();
            }
            carried_value.emplace(std::move(*next_leaf));
        } else {
            carried_value.emplace(std::forward<Ref>(leaf_input));
        }
        for (std::size_t child_level = 0; child_level < carry_level; ++child_level) {
            auto const* left_child = std::as_const(peak_table).peak(std::as_const(child_level));
            if (!left_child) {
                return error::invalid_state;
            }
            auto next_parent = std::invoke(combine_nodes, std::as_const(child_level), *left_child,
                                           std::as_const(*carried_value));
            if (!next_parent.has_value()) {
                return next_parent.error();
            }
            carried_value.emplace(std::move(*next_parent));
        }
        peak_table.publish(carry_level, std::move(*carried_value));
        return {};
    }
};
}  // namespace webcpp::intrusive::trees

namespace webcpp::intrusive {
/**
    Appends a ready commitment using an explicit parent operation.

    Think of the leaf count as a binary counter. Each trailing one bit
    identifies an occupied height that must be combined with the incoming
    right subtree. At a count of three the fourth leaf first joins its
    neighbor at height zero. Their parent then joins the earlier pair at
    height one. Only the final root is published, in slot two.

    Capacity is checked before any parent call. A failed carry leaves the
    table and all previous iterators intact. The input is taken by value,
    so this guarantee does not undo a move from the caller's argument.

    @tparam State Appendable table or handle without bound reduction rules.
    @tparam Parent Callable combining two commitments of the same height.
    @param open_roots Prefix to extend, selected through `frontier_access`.
    @param next_leaf New rightmost leaf commitment.
    @param combine_nodes Operation taking child height, earlier child and later child.
    @pre All existing peaks use the same reduction. The callback must not
    modify the table or retain child references.
    @post Success adds one leaf and invalidates existing peak references and iterators.
    @return Success, `error::overflow` for an exhausted counter,
    `error::insufficient_capacity` for a full table, `error::invalid_state`
    for a missing required peak, or the original parent error.
    @note One parent operation per trailing one bit on success. This is
    logarithmic in the worst case and amortized constant over a sequence
    starting empty. Only a constant number of temporary commitments is needed.
*/
template <appendable_frontier State, ordered_parent<frontier_value_t<State>> Parent>
    requires detail::external_rules<State> &&
             std::is_nothrow_move_constructible_v<frontier_value_t<State>>
[[nodiscard]] boost::system::result<void> append(
    State& open_roots, std::type_identity_t<frontier_value_t<State>> next_leaf,
    Parent&& combine_nodes) {
    return trees::growth_traits<append_only, level_layout>::append(open_roots, std::move(next_leaf),
                                                                   combine_nodes);
}

/**
    Appends one input using the reduction stored in the frontier.

    After checking the count and capacity, the algorithm calls `traits().leaf`
    when the rules provide a compatible conversion. With no declared leaf
    type or applicable conversion, an input of the exact commitment type
    can be used directly. A declared leaf type prevents silently bypassing
    a required conversion.

    Each occupied low level contributes its root as a left child. The
    incoming result is the right child. A single call to `publish` commits
    the entire carry only after all conversions and parents succeed.

    @tparam State Writable frontier exposing a stable const rule object.
    @tparam Ref Input reference, value or proxy accepted by the selected rules.
    @param open_roots Prefix whose count and completed peaks are updated together.
    @param leaf_input Leaf forwarded to the selected conversion or commitment constructor.
    @pre Neither the input nor the rules may mutate the level table.
    @return Success, `error::overflow` if the count is exhausted,
    `error::insufficient_capacity` if no level is available,
    `error::invalid_state` if a required peak is absent, or the original
    leaf or parent error.
    @note Only success invalidates existing peak references and iterators.
    Failure cannot undo side effects on a forwarded input or instrumentation.
    At most one conversion and one parent per trailing one bit are needed,
    with constant extra commitment storage.
*/
template <appendable_frontier State, class Ref>
    requires detail::accepts_leaf<State, Ref>
[[nodiscard]] boost::system::result<void> append(State& open_roots, Ref&& leaf_input) {
    using value_type = frontier_value_t<State>;
    auto const& tree_rules = std::as_const(open_roots).traits();
    auto const combine_nodes = [&tree_rules](std::size_t const child_level,
                                             value_type const& left_child,
                                             value_type const& right_child) {
        return tree_rules.parent(child_level, left_child, right_child);
    };
    return trees::growth_traits<append_only, level_layout>::append(
        open_roots, std::forward<Ref>(leaf_input), combine_nodes);
}

namespace detail {
/** Projects one input at a time and stops before advancing past a failed attempt. */
template <class Input, class Sentinel, class Projection, class Consumer>
[[nodiscard]] boost::system::result<void> ingest(Input input_first, Sentinel input_last,
                                                 Projection& project_leaf, Consumer consume_leaf) {
    for (; input_first != input_last; ++input_first) {
        if (auto const next_result = consume_leaf(std::invoke(project_leaf, *input_first));
            !next_result) {
            return next_result.error();
        }
    }
    return {};
}
}  // namespace detail

/**
    Extends a prefix from an iterator and sentinel using an explicit parent.

    Each projected input constructs one ready commitment. The algorithm
    attempts its append before advancing the iterator and performs no
    preliminary distance calculation. An empty input makes no change.

    On failure the successful insertions remain visible. The failing element
    has already been projected, even when capacity is exhausted. The loop
    does not increment past it. A single-pass source may already have been
    consumed by dereference or conversion.

    @tparam State Appendable table or unconfigured frontier handle.
    @tparam Input Iterator read in a single forward pass.
    @tparam Sentinel End marker, possibly of a different type.
    @tparam Parent Ordered operation for two equal-height commitments.
    @tparam Projection Callable or member pointer selecting a ready commitment.
    @param open_roots Existing prefix to extend.
    @param input_first First input in the half-open sequence.
    @param input_last End of the sequence, never dereferenced.
    @param combine_nodes Operation receiving height, left child and right child.
    @param project_leaf Selection applied once per attempted input, identity by default.
    @pre The input is disjoint from the writable slots and remains readable
    during the call. Callbacks must preserve the existing reduction semantics.
    @return Success or the first append error, with all preceding leaves retained.
    @note Each successful append invalidates prior iterators and references.
    Work is linear in attempted inputs plus carries, with constant internal
    storage beyond the caller's level table.
*/
template <appendable_frontier State, std::input_iterator Input, std::sentinel_for<Input> Sentinel,
          ordered_parent<frontier_value_t<State>> Parent, class Projection = std::identity>
    requires detail::external_rules<State> &&
             std::is_nothrow_move_constructible_v<frontier_value_t<State>> &&
             std::constructible_from<
                 frontier_value_t<State>,
                 std::invoke_result_t<Projection&, std::iter_reference_t<Input>>>
[[nodiscard]] boost::system::result<void> append_range(State& open_roots, Input input_first,
                                                       Sentinel input_last, Parent&& combine_nodes,
                                                       Projection project_leaf = {}) {
    return detail::ingest(std::move(input_first), input_last, project_leaf, [&](auto&& leaf_input) {
        return webcpp::intrusive::append(
            open_roots, frontier_value_t<State>(std::forward<decltype(leaf_input)>(leaf_input)),
            combine_nodes);
    });
}

/**
    Appends a range of records using an explicit parent and optional projection.

    Pass a pointer to a record member to read an existing commitment without
    first building an intermediate array. The range is visited once in
    iteration order. No iterator into it escapes, so a temporary range works
    when the resulting commitments own their data.

    @tparam State Appendable table or unconfigured frontier handle.
    @tparam Range Input range, which need not have a known size.
    @tparam Parent Callable combining ordered, equal-height subtrees.
    @tparam Projection Selection from which a stored commitment can be constructed.
    @param open_roots Prefix to preserve and extend.
    @param leaf_range Ordered source of new leaves.
    @param combine_nodes Parent operation consistent with all previously accepted leaves.
    @param project_leaf Selection invoked once for each attempted element.
    @pre The input does not alias the level table. Borrowed data retained
    inside a commitment must outlive that commitment.
    @return Success or the first append error. Earlier insertions remain visible.
    @note Each accepted leaf invalidates previous peak iterators and references.
    One pass costs the sum of projection and append costs. No range is materialized.
*/
template <appendable_frontier State, std::ranges::input_range Range,
          ordered_parent<frontier_value_t<State>> Parent, class Projection = std::identity>
    requires detail::external_rules<State> &&
             std::is_nothrow_move_constructible_v<frontier_value_t<State>> &&
             std::constructible_from<
                 frontier_value_t<State>,
                 std::invoke_result_t<Projection&, std::ranges::range_reference_t<Range>>>
[[nodiscard]] boost::system::result<void> append_range(State& open_roots, Range&& leaf_range,
                                                       Parent&& combine_nodes,
                                                       Projection project_leaf = {}) {
    return webcpp::intrusive::append_range(open_roots, std::ranges::begin(leaf_range),
                                           std::ranges::end(leaf_range), combine_nodes,
                                           std::move(project_leaf));
}

/**
    Feeds an iterator sequence to the frontier's configured leaf and parent rules.

    Projection runs before each append. The rules then convert that input
    when needed. With an input iterator the algorithm consumes each element
    before incrementing, so a proxy may refer to a reusable input buffer.
    The algorithm never measures the sequence by traversing it in advance.

    @tparam State Writable frontier with a compatible bound reduction.
    @tparam Input Single-pass iterator over the source records.
    @tparam Sentinel End marker comparable with the iterator.
    @tparam Projection Callable or member pointer selecting the input to the rules.
    @param open_roots Prefix to extend without clearing it.
    @param input_first First element of the half-open sequence.
    @param input_last End marker, possibly of a different type.
    @param project_leaf Selection applied once per attempted record.
    @pre Inputs are disjoint from the slots. A rule must not retain a proxy
    that becomes invalid on the next increment.
    @return Success or the first capacity, state, conversion or parent error.
    The accepted prefix survives failure. No increment follows a failed append.
    @note Any accepted leaf invalidates prior iterators and references.
    The cost is one pass plus the conversions and carries actually attempted.
*/
template <appendable_frontier State, std::input_iterator Input, std::sentinel_for<Input> Sentinel,
          class Projection = std::identity>
    requires detail::accepts_leaf<State,
                                  std::invoke_result_t<Projection&, std::iter_reference_t<Input>>>
[[nodiscard]] boost::system::result<void> append_range(State& open_roots, Input input_first,
                                                       Sentinel input_last,
                                                       Projection project_leaf = {}) {
    return detail::ingest(std::move(input_first), input_last, project_leaf, [&](auto&& leaf_input) {
        return webcpp::intrusive::append(open_roots,
                                         std::forward<decltype(leaf_input)>(leaf_input));
    });
}

/**
    Continues a configured frontier with the next range of input leaves.

    Use one call per incoming batch. Appending consecutive batches has the
    same ordering as appending their concatenation. An empty batch neither
    clears the existing peaks nor invokes the rules. To start over, use
    `assign_range` instead.

    @tparam State Appendable frontier with rules for the projected inputs.
    @tparam Range Input range, including temporary or single-pass ranges.
    @tparam Projection Selector applied before the rule set's leaf conversion.
    @param open_roots Destination retaining all previously accepted leaves.
    @param leaf_range Batch to consume in its original order.
    @param project_leaf Optional projection, defaulting to the element itself.
    @pre The batch does not alias the slots. Stored commitments must remain
    valid after the source range expires.
    @return Success or the first append error. The failing element has been
    projected but its commitment has not been published.
    @note Any successful insertion invalidates peak iterators and references.
    The algorithm visits each attempted record once and uses constant
    temporary commitment storage.
*/
template <appendable_frontier State, std::ranges::input_range Range,
          class Projection = std::identity>
    requires detail::accepts_leaf<
        State, std::invoke_result_t<Projection&, std::ranges::range_reference_t<Range>>>
[[nodiscard]] boost::system::result<void> append_range(State& open_roots, Range&& leaf_range,
                                                       Projection project_leaf = {}) {
    return webcpp::intrusive::append_range(open_roots, std::ranges::begin(leaf_range),
                                           std::ranges::end(leaf_range), std::move(project_leaf));
}

/**
 Append to a history that publishes its own postorder records.

 Each operation takes the next projected leaf and a parent callback. The
 binding determines the position of a newly completed parent. The algorithm
 consumes each input once and uses constant storage in addition to the
 binding's own append requirements.

 @tparam State Postorder state with checked insertion.
 @tparam Input Single-pass source iterator.
 @tparam Sentinel End of the source.
 @tparam Parent Operation called with postorder position and two children.
 @tparam Projection Selection of one input commitment.
 @param node_history Caller-managed append history.
 @param input_first First input record.
 @param input_last End of input.
 @param node_parent Parent operation valid for the entire prefix.
 @param project_leaf Projection applied before insertion.
 @pre Inputs are disjoint from the destination records.
 @return Success or the first failure, keeping the successful prefix.
*/
template <trees::appendable State, std::input_iterator Input, std::sentinel_for<Input> Sentinel,
          class Parent, class Projection = std::identity>
    requires(!appendable_frontier<State>) &&
            requires(State& state_ref, Input& source_it, Parent const& combine_nodes,
                     Projection& project_item) {
                {
                    state_ref.append(std::invoke(project_item, *source_it), combine_nodes)
                } -> std::same_as<boost::system::result<void>>;
            }
[[nodiscard]] boost::system::result<void> append_range(State& node_history, Input input_first,
                                                       Sentinel input_last,
                                                       Parent const& node_parent,
                                                       Projection project_leaf = {}) {
    return detail::ingest(std::move(input_first), input_last, project_leaf, [&](auto&& next_leaf) {
        return node_history.append(std::forward<decltype(next_leaf)>(next_leaf), node_parent);
    });
}

/**
 Extend a postorder history from one disjoint input range.

 @tparam State Checked history with a postorder parent callback.
 @tparam Range Single-pass source of records.
 @tparam Parent Operation combining two completed children.
 @tparam Projection Selection of one input commitment.
 @param node_history Table to extend in input order.
 @param leaf_range Source of new leaves.
 @param node_parent Parent operation consistent with earlier insertions.
 @param project_leaf Projection applied once per attempted record.
 @return Success or the first failure. Accepted leaves remain in the history.
*/
template <trees::appendable State, std::ranges::input_range Range, class Parent,
          class Projection = std::identity>
    requires(!appendable_frontier<State>) &&
            requires(State& state_ref, Range& source_range, Parent const& combine_nodes,
                     Projection& project_item) {
                webcpp::intrusive::append_range(state_ref, std::ranges::begin(source_range),
                                                std::ranges::end(source_range), combine_nodes,
                                                std::move(project_item));
            }
[[nodiscard]] boost::system::result<void> append_range(State& node_history, Range&& leaf_range,
                                                       Parent const& node_parent,
                                                       Projection project_leaf = {}) {
    return webcpp::intrusive::append_range(node_history, std::ranges::begin(leaf_range),
                                           std::ranges::end(leaf_range), node_parent,
                                           std::move(project_leaf));
}
}  // namespace webcpp::intrusive
#endif
