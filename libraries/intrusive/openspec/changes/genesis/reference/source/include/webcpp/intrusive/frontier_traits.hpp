// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Select and constrain ordered reduction state independently of any container. */
#ifndef WEBCPP_INTRUSIVE_FRONTIER_TRAITS_HPP
#define WEBCPP_INTRUSIVE_FRONTIER_TRAITS_HPP

#include <webcpp/intrusive/config.hpp>

#include <bit>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {
/**
    Combines two subtrees of equal height in input order.

    The algorithm calls `combine_nodes(child_height, left_child, right_child)`
    with height zero for two leaves. The earlier subtree is always on the left.
    Return the parent as a `boost::system::result<T>` or propagate the original
    failure. A stateful function may count calls, but the meaning of a pair must
    remain stable for the entire construction.

    The references last only for the call. The operation must not mutate the
    children or the frontier. Neither commutativity nor associativity is required.

    @tparam Parent Callable invoked as an lvalue during append and finalization.
    @tparam T Complete child and parent commitment, including application metadata.
*/
template <class Parent, class T>
concept ordered_parent = requires(Parent& combine_nodes, std::size_t const child_height,
                                  T const& left_child, T const& right_child) {
    {
        std::invoke(combine_nodes, child_height, left_child, right_child)
    } -> std::same_as<boost::system::result<T>>;
};

/**
    Returns the number of levels needed to accept a bounded prefix.

    Use the result as the extent of `storage_for` when the maximum leaf count
    is known at compile time. Each set bit denotes a completed subtree, and
    the highest set bit determines the last slot that can be used. Seven leaves
    fit in three slots. The eighth needs a fourth slot for its new root even
    though only that root remains live.

    @param leaf_total Maximum number of leaves to be accepted.
    @return The bit width of `leaf_total`, or zero for an empty prefix.
    @note Constant time and space. The result counts slots, not bytes.
*/
[[nodiscard]] constexpr std::size_t required_levels(std::size_t leaf_total) noexcept {
    return std::bit_width(leaf_total);
}

/**
    Sizes a frontier whose logical leaf count is wider than a native address.

    A stream on a 32-bit target can contain more leaves than can be addressed
    all at once. This overload measures the full counter before converting
    the small number of levels to `std::size_t`. Choose the same wide count
    for the frontier so that it can use all the supplied slots.

    @tparam Count Unsigned counter wider than `std::size_t` with a bit-width operation.
    @param leaf_total Maximum number of accepted leaves.
    @return The number of bits needed for the count, including zero for no leaves.
    @note Constant time and space for a fixed counter width.
*/
template <std::unsigned_integral Count>
    requires(std::numeric_limits<Count>::digits > std::numeric_limits<std::size_t>::digits &&
             requires(Count leaf_count) { std::bit_width(leaf_count); })
[[nodiscard]] constexpr std::size_t required_levels(Count leaf_total) noexcept {
    return static_cast<std::size_t>(std::bit_width(leaf_total));
}

namespace detail {
/** Counts must support both mutation and the standard bit operations. */
template <class Count>
concept peak_count = std::unsigned_integral<Count> &&
                     std::same_as<Count, std::remove_cv_t<Count>> && requires(Count leaf_count) {
                         std::popcount(leaf_count);
                         std::countr_one(leaf_count);
                     };
}  // namespace detail

/**
    Selects the level table used by the free frontier algorithms.

    An object that already exposes the required table operations needs no
    specialization. For a handle that keeps its slots in a separate member,
    specialize this template on the unqualified handle type and supply
    `access` overloads for mutable and const lvalues. Each must return a
    reference to the same table with the corresponding qualification.

    Selection must take constant time, leave the table unchanged and keep
    its address stable for the operation. Algorithms retain no reference
    after returning. Reduction rules, when present, come from the handle's
    `traits()` observer independently of this selection.

    @tparam State Unqualified level table or handle type.
*/
template <class State>
struct frontier_access {
    /**
        Borrows a table that supplies its own frontier operations.

        @tparam Table The selected state type, optionally const.
        @param state_ref Live table with stable storage.
        @return The original lvalue with its const qualification preserved.
        @note Constant time. The returned reference borrows from `state_ref`.
    */
    template <class Table>
        requires std::same_as<std::remove_const_t<Table>, State>
    [[nodiscard]] static constexpr Table& access(Table& state_ref) noexcept {
        return std::identity{}(state_ref);
    }
};

namespace detail {
/** Strip the reference returned by a table selector. */
template <class State>
using selected_table =
    std::remove_cvref_t<decltype(frontier_access<State>::access(std::declval<State const&>()))>;
}  // namespace detail

/**
    Names the commitment type of the selected level table.

    A table declares `value_type` for the complete value at one occupied
    level. An enclosing handle need not duplicate that alias. A stored
    commitment may include a sum, a flag or other authenticated fields.

    @tparam State Table or handle whose cv and reference qualifiers are ignored.
*/
template <class State>
using frontier_value_t = detail::selected_table<std::remove_cvref_t<State>>::value_type;

/**
    Describes a frontier that can lend its completed subtree roots.

    The const table selected by `frontier_access` reports an unsigned
    `leaf_count()`. Bit `h` of that count is set exactly when the table holds
    a complete subtree of height `h`. Thus a count of thirteen has peaks at
    heights three, two and zero, covering eight, four and one leaves.

    For an occupied height, `peak(h)` returns a pointer to a live, read-only
    commitment. It returns null for a missing peak. The pointer stays valid
    through all callbacks until the next mutation. Both operations take
    constant time. No contiguous storage or leaf history is required.

    The `root` algorithm can use this interface without write access.
    A missing peak required by the count produces `error::invalid_state`.

    @tparam State The table itself or a handle adapted by `frontier_access`.
*/
template <class State>
concept readable_frontier =
    requires(std::remove_cvref_t<State> const& state_ref, std::size_t const child_level) {
        typename frontier_value_t<State>;
        {
            frontier_access<std::remove_cvref_t<State>>::access(state_ref)
        } -> std::same_as<detail::selected_table<std::remove_cvref_t<State>> const&>;
        {
            frontier_access<std::remove_cvref_t<State>>::access(state_ref).leaf_count()
        } -> detail::peak_count;
        {
            frontier_access<std::remove_cvref_t<State>>::access(state_ref).peak(child_level)
        } -> std::same_as<frontier_value_t<State> const*>;
    };

/**
    Names the unsigned counter returned by the selected table.

    This type limits the number of leaves accepted over time. The table may
    use a different, narrower type to index its small set of slots.

    @tparam State Readable table or handle that supplies the logical count.
*/
template <readable_frontier State>
using frontier_count_t = decltype(frontier_access<std::remove_cvref_t<State>>::access(
                                      std::declval<std::remove_cvref_t<State> const&>())
                                      .leaf_count());

/**
    Describes a readable table that can commit a completed append.

    The mutable and const accessors must select the same storage.
    `leaf_capacity()` returns the greatest supported leaf count and must fit
    both the count type and the available levels. The algorithms check this
    limit before computing any parent.

    On success the algorithm calls `publish(h, value)` exactly once. The first
    clear bit of the old count is `h`. Install the result at that level, retire
    every lower peak, retain all higher peaks and increment the count once.
    This operation must succeed without throwing. A store requiring fallible
    preparation must complete that work before publication.

    For the usual amortized append bound, capacity lookup takes constant time
    and publishing a carry through `h` levels takes at most `O(h + 1)` time.

    @tparam State Unqualified writable table or handle with exclusive access.
*/
template <class State>
concept appendable_frontier =
    readable_frontier<State> && std::same_as<State, std::remove_cvref_t<State>> &&
    requires(State& state_ref, std::size_t const child_level,
             frontier_value_t<State>&& next_value) {
        {
            frontier_access<State>::access(state_ref)
        } -> std::same_as<detail::selected_table<State>&>;
        {
            frontier_access<State>::access(state_ref).leaf_capacity()
        } -> std::same_as<frontier_count_t<State>>;
        {
            frontier_access<State>::access(state_ref).publish(child_level, std::move(next_value))
        } noexcept -> std::same_as<void>;
    };

/**
    Describes an appendable frontier that can discard its entire prefix.

    `clear()` must reset the leaf count to zero and retire every live peak
    without throwing. It preserves storage capacity and any configured
    rules. The cost of this operation contributes to both `assign_range` and
    `compute_root`. A table supporting only `append_range` need not offer it.

    @tparam State Writable table or handle whose selected table supports reset.
*/
template <class State>
concept resettable_frontier = appendable_frontier<State> && requires(State& state_ref) {
    { frontier_access<State>::access(state_ref).clear() } noexcept -> std::same_as<void>;
};

/**
    Marks a frontier whose caller supplies the reduction operations.

    This is the default for `frontier<T>`. Append ready commitments with an
    explicit parent function and provide the closing and empty-input rules
    when requesting a root. Keep the meaning of these operations consistent
    until the prefix is cleared.

    @tparam T Commitment accepted and retained by the frontier.
*/
template <class T>
struct external_reduction {
    /** Names the ready commitment supplied by the caller. */
    using value_type = T;
};

/**
    Binds a reduction to a frontier through a named option.

    Pass `frontier_traits<Rules>` among the options of `frontier`. The selected
    object supplies `parent` and, when needed, leaf conversion and finalization.
    The container stores the selected rules by value. This choice is independent
    of the count type and the caller's slot array.

    @tparam Traits Rule set whose `value_type` matches the stored commitment.
*/
template <class Traits>
struct frontier_traits {
    /**
        Replaces the current rule selection while retaining other options.

        @tparam Base Settings from the preceding options in left-to-right order.
    */
    template <class Base>
    struct pack : Base {
        /** Names the rule set selected at this step of option resolution. */
        using traits_type = Traits;
    };
};

/**
    Describes the minimum bound rules for carrying completed subtrees.

    `Rules::value_type` must name `T`. The algorithm calls
    `parent(child_height, left_child, right_child)` through a const rule
    object. The same ordering and lifetime requirements as `ordered_parent`
    apply. The result is a new commitment or an error.

    Leaf conversion is checked separately for each input type. A forest can
    keep every resulting peak without providing operations to close them into
    one root. Supply the additional `root_reduction` operations only when a
    single root has meaning.

    @tparam Rules Rule object with a const or static parent operation.
    @tparam T Type of every stored child and resulting parent.
*/
template <class Rules, class T>
concept frontier_reduction = std::same_as<typename Rules::value_type, T> &&
                             requires(Rules const& tree_rules, std::size_t const child_level,
                                      T const& left_child, T const& right_child) {
                                 {
                                     tree_rules.parent(child_level, left_child, right_child)
                                 } -> std::same_as<boost::system::result<T>>;
                             };

/**
    Describes bound rules for obtaining a single root from a frontier.

    In addition to the ordered parent operation, `unpaired(h, child)` lifts
    a lone rightmost subtree from height `h` to the next height. It can, for
    example, duplicate the child or supply a height-specific empty sibling.
    `empty_root()` determines the result for zero leaves and may return an
    error if this construction has no empty commitment.

    Both calls return `boost::system::result<T>`. Finalization starts from a
    copy of the rightmost live peak, keeping every stored commitment intact
    for repeated queries or further appends.

    @tparam Rules Bound reduction with const or static closing operations.
    @tparam T Copyable commitment shared by the peaks and final result.
*/
template <class Rules, class T>
concept root_reduction =
    frontier_reduction<Rules, T> && std::copy_constructible<T> &&
    requires(Rules const& tree_rules, std::size_t const child_level, T const& right_child) {
        { tree_rules.unpaired(child_level, right_child) } -> std::same_as<boost::system::result<T>>;
        { tree_rules.empty_root() } -> std::same_as<boost::system::result<T>>;
    };

namespace detail {
/** Explicit callbacks are only valid on unconfigured storage. */
template <class State>
concept external_rules =
    !requires(State const& state_ref) { state_ref.traits(); } || requires(State const& state_ref) {
        { state_ref.traits() } -> std::same_as<external_reduction<frontier_value_t<State>> const&>;
    };

/** Select a stable, read-only rule instance through a structural observer. */
template <class State>
concept bound_rules = readable_frontier<State> && requires(State const& state_ref) {
    typename State::traits_type;
    { state_ref.traits() } -> std::same_as<typename State::traits_type const&>;
    requires frontier_reduction<typename State::traits_type, frontier_value_t<State>>;
};

/** A custom conversion is always checked, even when the input resembles a digest. */
template <class Rules, class Ref>
concept converts_leaf = requires(Rules const& tree_rules, Ref&& leaf_input) {
    {
        tree_rules.leaf(std::forward<Ref>(leaf_input))
    } -> std::same_as<boost::system::result<typename Rules::value_type>>;
};

/** A rule without conversion accepts an already formed commitment. */
template <class State, class Ref>
concept accepts_leaf =
    bound_rules<State> && std::is_nothrow_move_constructible_v<frontier_value_t<State>> &&
    (converts_leaf<typename State::traits_type, Ref> ||
     (std::same_as<std::remove_cvref_t<Ref>, frontier_value_t<State>> &&
      std::constructible_from<frontier_value_t<State>, Ref> &&
      !requires { typename State::traits_type::leaf_type; } &&
      !requires(State const& state_ref, Ref&& leaf_input) {
          state_ref.traits().leaf(std::forward<Ref>(leaf_input));
      }));
}  // namespace detail
}  // namespace webcpp::intrusive
#endif
