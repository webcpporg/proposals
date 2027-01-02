// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** A borrowed container of completed subtree roots. */
#ifndef WEBCPP_INTRUSIVE_FRONTIER_HPP
#define WEBCPP_INTRUSIVE_FRONTIER_HPP

#include <webcpp/intrusive/config.hpp>

#include <array>
#include <boost/intrusive/options.hpp>
#include <boost/intrusive/pack_options.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>
#include <webcpp/intrusive/algorithm/append.hpp>
#include <webcpp/intrusive/algorithm/assign_range.hpp>
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/algorithm/root.hpp>
#include <webcpp/intrusive/frontier_buffer.hpp>
#include <webcpp/intrusive/frontier_iterator.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/trees/operations.hpp>

namespace webcpp::intrusive {
namespace detail {
/** The unconfigured form accepts explicit callbacks without assuming a protocol. */
template <class T>
struct frontier_defaults {
    /** Count leaves with the native unsigned size by default. */
    using size_type = std::size_t;
    /** No reduction is inferred from a digest. */
    using traits_type = external_reduction<T>;
};
/** Deduce one effective setting for each option. */
template <class T, class... Options>
using frontier_settings = boost::intrusive::pack_options<frontier_defaults<T>, Options...>::type;

/** Accept explicit callbacks or one checked set of bound rules. */
template <class Traits, class T>
concept applicable_rules = std::same_as<Traits, external_reduction<T>> ||
                           (std::is_object_v<Traits> && frontier_reduction<Traits, T>);
}  // namespace detail

/**
    Stores the completed binary subtrees of a growing sequence in caller-owned slots.

    A frontier is the boundary between leaves already accepted and leaves
    still to come. Each root on that boundary is called a peak. Height zero
    holds one leaf. At height one a root covers two leaves, at height two it
    covers four, and each higher level doubles that coverage.

    Consider thirteen leaves. Their count in binary is `1101`. The peaks at
    heights three, two and zero cover the first eight leaves, the next four
    and the last leaf. Iteration returns those three peaks in that order.
    Appending one more leaf combines the last pair into a height-one peak.
    No earlier input needs to be read again.

    Use `required_levels` to size an array of optional slots. For a limit of
    `n` leaves the table requires `O(log(n + 1))` slots. The count describes
    which heights are occupied. Each optional controls the lifetime of its
    value, including for types without a default constructor. The binding
    stores no leaf history and cannot reconstruct arbitrary past paths.

    With bound rules, use `append` or `append_range` to continue a stream and
    `assign_range` to start a replacement. The corresponding free algorithms
    also accept compatible external tables. A single-root construction can
    call `root` repeatedly and resume appending. For multiple roots, iterate
    the frontier or borrow its `roots()` view.

    The caller keeps the slots stable and exclusive throughout the binding's
    lifetime. Destruction releases the binding and leaves any live values in
    the caller's slots. Call `clear()` first to destroy them immediately.
    Successful appends and clears invalidate all element references and
    iterators, including the end iterator. Synchronize writes and any shared
    callback state externally.

    @tparam T Commitment retained for one completed subtree.
    @tparam Traits Bound reduction or `external_reduction<T>` for explicit callbacks.
    @tparam SizeType Unsigned leaf counter independent of address width.
*/
template <class T, detail::applicable_rules<T> Traits, detail::peak_count SizeType = std::size_t>
class basic_frontier {
    friend struct webcpp::intrusive::frontier_access<basic_frontier>;
    /** Construct the rules before resetting the caller's slots. */
    [[no_unique_address]] Traits rules_;
    /** One count for the exclusively borrowed table. */
    detail::peak_buffer<T, SizeType> table_;

public:
    /** Commitment stored at an occupied height, preserving slot qualifications. */
    using stored_type = T;
    /** Unqualified commitment obtained by iterating completed roots. */
    using value_type = std::remove_cv_t<T>;
    /** Names the unsigned counter used for both leaves and live roots. */
    using size_type = SizeType;
    /** Names the signed distance between iterators over occupied levels. */
    using difference_type = std::ptrdiff_t;
    /** Borrows a root without granting write access to an occupied level. */
    using reference = stored_type const&;
    /** Names the same read-only reference returned by both iterator types. */
    using const_reference = reference;
    /** Points to a live commitment inside an occupied slot. */
    using pointer = stored_type const*;
    /** Names the pointer type returned by a const iterator. */
    using const_pointer = pointer;
    /**
        Visits completed roots from the oldest subtree to the newest.

        Copies advance independently. Increment and decrement skip unused levels
        by inspecting the leaf count. Dereferencing yields a const reference to
        the stored value. The iterator and the end sentinel have the same type.
    */
    using const_iterator = detail::peak_iterator<T, SizeType>;
    /** Provides the same read-only traversal for a mutable frontier. */
    using iterator = const_iterator;
    /** Visits live roots from the smallest subtree to the largest. */
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    /** Names the read-only reverse iterator of a mutable frontier. */
    using reverse_iterator = const_reverse_iterator;
    /** Names the stored reduction or the marker for explicit operations. */
    using traits_type = Traits;
    /**
        Manages the lifetime of the commitment at one height.

        An unoccupied slot contains no value. This permits commitments with no
        default constructor and distinguishes an unused level from any valid
        commitment, including an all-zero value.
    */
    using slot_type = std::optional<stored_type>;
    /** Describes a borrowed sequence with slot zero at leaf height. */
    using storage_type = std::span<slot_type>;
    /**
        Reserves a fixed number of optional slots in a caller-owned array.

        For a known upper bound of thirteen leaves, choose
        `storage_for<required_levels(13)>`. Its four slots also allow fourteen
        and fifteen leaves if the count type can represent them. Keep this array
        at a stable address for the lifetime of the binding.

        @tparam Levels Number of heights, starting at zero, for which to reserve space.
    */
    template <std::size_t Levels>
    using storage_for = std::array<slot_type, Levels>;

    /**
        Starts an empty frontier with default-constructed rules.

        Construction disengages every optional in the usable prefix, including
        any existing value. Slots beyond the bit width of `size_type` remain
        untouched. An empty span produces an empty, full frontier.

        @param caller_slots Mutable slots in increasing order of subtree height.
        @pre The storage is exclusive and remains at a stable address until destruction.
        @post Both `size()` and `leaf_count()` are zero.
        @note Linear in `capacity()`, plus the cost of constructing the rules.
    */
    explicit basic_frontier(storage_type caller_slots) noexcept(
        std::is_nothrow_default_constructible_v<Traits>)
        requires std::default_initializable<Traits>
        : rules_{}, table_(caller_slots) {}

    /**
        Starts an empty frontier with a supplied instance of the reduction rules.

        Use this constructor for rules that refer to application context or
        instrumentation. The binding moves the rules into place before it resets
        the usable slots. If rule construction throws, the slots are untouched.

        @param caller_slots Exclusive storage in increasing order of subtree height.
        @param tree_rules Rules moved into the binding and observed through const access.
        @pre The storage and all borrowed context remain valid for the binding's lifetime.
        @post All representable slots are disengaged. Extra slots are untouched.
        @note Linear in `capacity()`, plus the cost of moving the rules.
    */
    explicit basic_frontier(storage_type caller_slots, Traits tree_rules) noexcept(
        std::is_nothrow_move_constructible_v<Traits>)
        requires std::move_constructible<Traits>
        : rules_(std::move(tree_rules)), table_(caller_slots) {}

    /** Forbids copying a count independently of its borrowed slots. */
    basic_frontier(basic_frontier const&) = delete;
    /** Forbids overwriting a live binding with another table and count. */
    basic_frontier& operator=(basic_frontier const&) = delete;

    /**
        Counts the roots available for iteration.

        A carry can reduce this number. Appending the eighth leaf replaces
        three peaks with one, so the size falls from three to one.

        @return The population count of `leaf_count()`, equal to the iterator distance.
        @note Constant time for the chosen counter width.
    */
    [[nodiscard]] size_type size() const noexcept {
        return trees::materialization_traits<subtree_roots, level_layout>::size(leaf_count());
    }

    /**
        Reports how many levels this binding can use.

        Each level can hold one root. To plan input length instead of slot count,
        use `leaf_capacity()`.

        @return The smaller of the supplied slot count and the count type's bit width.
        @note Constant time. This limit does not change after construction.
    */
    [[nodiscard]] size_type capacity() const noexcept {
        return static_cast<size_type>(table_.levels().size());
    }

    /**
        Reports the maximum number of roots that can coexist.

        @return The fixed value of `capacity()`, reached when every level is occupied.
        @note Constant time.
    */
    [[nodiscard]] size_type max_size() const noexcept { return capacity(); }

    /**
        Counts the accepted leaves represented by the current peaks.

        After a failed range append, subtract the count taken before the call to
        find how many additional leaves were accepted. This does not rewind a
        single-pass source.

        @return The number of successful insertions since construction or the last reset.
        @note Constant time.
    */
    [[nodiscard]] size_type leaf_count() const noexcept { return table_.leaf_count(); }

    /**
        Reports the largest prefix representable by this binding.

        With `k` usable levels the maximum is two to the power `k` minus one.
        For example, four levels accept fifteen leaves, and a sixteenth would
        require a fifth level. The full-width case uses the counter maximum.

        @return The greatest permitted value of `leaf_count()`.
        @note Constant time, including for a zero-length table.
    */
    [[nodiscard]] size_type leaf_capacity() const noexcept { return table_.leaf_capacity(); }

    /**
        Tests whether the current prefix contains any leaves.

        @return True when `begin() == end()`.
        @note Constant time. A zero-capacity binding is both empty and full.
    */
    [[nodiscard]] bool empty() const noexcept { return leaf_count() == 0; }

    /**
        Tests whether another leaf would exceed this binding's limit.

        @return True when `leaf_count() == leaf_capacity()`.
        @note Constant time. An available slot alone cannot guarantee successful reduction.
    */
    [[nodiscard]] bool full() const noexcept { return leaf_count() == leaf_capacity(); }

    /**
        Starts a left-to-right traversal of the completed subtrees.

        For thirteen leaves the successive roots cover the first eight leaves,
        the next four and the final leaf. Empty levels never appear.

        @return A read-only iterator to the largest subtree, or `end()` if empty.
        @note Constant time. Reacquire the iterator after a successful append or clear.
    */
    [[nodiscard]] const_iterator begin() const& noexcept {
        auto const first_level =
            trees::traversal_traits<subtree_roots, level_layout>::first(leaf_count());
        return {table_.levels().data(), leaf_count(), first_level};
    }

    /**
        Marks the end of the current sequence of completed roots.

        @return The common end iterator, decrementable when the prefix is nonempty.
        @note Constant time. A successful append or clear also invalidates this sentinel.
    */
    [[nodiscard]] const_iterator end() const& noexcept {
        return {table_.levels().data(), leaf_count(), -1};
    }

    /**
        Starts explicit const traversal of the occupied levels.

        @return The same read-only iterator as `begin()`, in constant time.
    */
    [[nodiscard]] const_iterator cbegin() const& noexcept { return begin(); }

    /**
        Ends explicit const traversal of the occupied levels.

        @return The same end iterator as `end()`, in constant time.
    */
    [[nodiscard]] const_iterator cend() const& noexcept { return end(); }

    /**
        Starts a traversal from the most recently completed rightmost subtree.

        @return A reverse iterator based on `end()`, equal to `rend()` when empty.
        @note Constant time. Successful append and clear invalidate reverse iterators.
    */
    [[nodiscard]] const_reverse_iterator rbegin() const& noexcept {
        return const_reverse_iterator(end());
    }

    /**
        Marks the end of right-to-left traversal.

        @return A reverse iterator based on `begin()`, in constant time.
    */
    [[nodiscard]] const_reverse_iterator rend() const& noexcept {
        return const_reverse_iterator(begin());
    }

    /**
        Starts explicit const traversal from the rightmost root.

        @return The same reverse iterator as `rbegin()`, in constant time.
    */
    [[nodiscard]] const_reverse_iterator crbegin() const& noexcept { return rbegin(); }

    /**
        Ends explicit const traversal from the rightmost root.

        @return The same reverse sentinel as `rend()`, in constant time.
    */
    [[nodiscard]] const_reverse_iterator crend() const& noexcept { return rend(); }

    /** Disallows obtaining the first iterator from a temporary binding. */
    void begin() const&& = delete;
    /** Disallows obtaining the end iterator from a temporary binding. */
    void end() const&& = delete;
    /** Disallows obtaining the first const iterator from a temporary binding. */
    void cbegin() const&& = delete;
    /** Disallows obtaining the const end iterator from a temporary binding. */
    void cend() const&& = delete;
    /** Disallows starting reverse traversal from a temporary binding. */
    void rbegin() const&& = delete;
    /** Disallows borrowing a reverse sentinel from a temporary binding. */
    void rend() const&& = delete;
    /** Disallows starting const reverse traversal from a temporary binding. */
    void crbegin() const&& = delete;
    /** Disallows borrowing a const reverse sentinel from a temporary binding. */
    void crend() const&& = delete;

    /**
        Borrows the root of the leftmost completed subtree.

        This root covers the longest power-of-two prefix. It covers all accepted
        leaves only when the frontier holds one root.

        @pre `!empty()`.
        @return A const reference to the first root in iteration order.
        @note Constant time. A successful append or clear invalidates the reference.
    */
    [[nodiscard]] const_reference front() const& noexcept { return *begin(); }

    /**
        Borrows the root of the rightmost completed subtree.

        For an odd leaf count this is the commitment of the last accepted leaf.

        @pre `!empty()`.
        @return A const reference to the last root in iteration order.
        @note Constant time. A successful append or clear invalidates the reference.
    */
    [[nodiscard]] const_reference back() const& noexcept { return *--end(); }

    /**
        Inspects the rules that govern this prefix.

        @return A const reference to the stored rules, valid until destruction.
        @note Constant time. Clearing the frontier preserves the rules.
    */
    [[nodiscard]] traits_type const& traits() const& noexcept { return rules_; }

    /**
        Borrows the ordered sequence of currently completed subtree roots.

        Use this view when an application keeps multiple roots. Creating it
        neither copies commitments nor invokes a reduction. It is a live view.
        After appending or clearing, start a new traversal to see the new state.

        @return A sized, bidirectional view referring to this binding.
        @note Constant time. The binding must outlive the view and its iterators.
    */
    [[nodiscard]] auto roots() const& noexcept { return std::ranges::ref_view(*this); }

    /** Prevents a view from outliving a temporary binding. */
    void roots() const&& = delete;
    /** Prevents a reference to the rule object of a temporary binding. */
    void traits() const&& = delete;
    /** Prevents borrowing the first peak from a temporary binding. */
    void front() const&& = delete;
    /** Prevents borrowing the last peak from a temporary binding. */
    void back() const&& = delete;

    /**
        Discards all commitments while retaining the storage and rules.

        Use this before starting a new independent sequence. Each live value is
        destroyed through its optional. Clearing performs no parent operations.

        @post Both counts are zero. All element references and iterators are invalid.
        @note Visits every usable slot once, including empty slots.
    */
    void clear() noexcept { table_.clear(); }

    /**
        Appends one leaf with the configured reduction rules.

        The optional leaf conversion runs once, followed by one parent operation
        per trailing one bit in the old count. An existing peak is the left child
        and the incoming commitment is the right child. The prefix changes only
        after every operation succeeds.

        @tparam Ref Leaf reference, value or proxy accepted by the selected rules.
        @param leaf_input Input forwarded to the conversion or used as a ready commitment.
        @pre The input and callbacks do not modify any borrowed slot.
        @return Success, a capacity or counter error, or the original reduction error.
        @note A successful append invalidates iterators and references. A failed
        append preserves them, but cannot undo effects on a forwarded input.
        The worst case costs one carry per occupied level. Over a stream from
        empty, the number of carries is amortized constant per leaf.
    */
    template <class Ref>
        requires detail::accepts_leaf<basic_frontier, Ref>
    [[nodiscard]] boost::system::result<void> append(Ref&& leaf_input) {
        return webcpp::intrusive::append(*this, std::forward<Ref>(leaf_input));
    }

    /**
        Append a ready commitment using an explicit ordered parent.

        @tparam Parent Operation receiving the child height and two commitments.
        @param next_leaf New rightmost commitment.
        @param node_parent Operation consistent with the existing prefix.
        @return Success or the first failure. A failed carry preserves earlier roots.
    */
    template <ordered_parent<T> Parent>
        requires std::same_as<Traits, external_reduction<T>> &&
                 std::is_nothrow_move_constructible_v<T>
    [[nodiscard]] boost::system::result<void> append(T next_leaf, Parent&& node_parent) {
        return webcpp::intrusive::append(*this, std::move(next_leaf),
                                         std::forward<Parent>(node_parent));
    }

    /**
        Extends the current prefix from an input range or iterator pair.

        For explicit rules pass the parent after the source. An optional projection comes last. A
       single pass suffices, even if the iterator and sentinel have different types. A failed
        element stops the operation. Earlier successful insertions remain visible.

        @tparam Args Arguments of the bound `append_range` overload.
        @param input_args Range or iterator and sentinel, followed by an optional projection.
        @pre The source is disjoint from the slots and valid for the call.
        @return Success or the first append error.
        @note Any accepted leaf invalidates previous iterators and references.
        The cost is one projection per attempt plus the corresponding append costs.
    */
    template <class... Args>
        requires requires(basic_frontier& state_ref, Args&&... range_args) {
            webcpp::intrusive::append_range(state_ref, std::forward<Args>(range_args)...);
        }
    [[nodiscard]] boost::system::result<void> append_range(Args&&... input_args) {
        return webcpp::intrusive::append_range(*this, std::forward<Args>(input_args)...);
    }

    /**
        Replaces the prefix without requesting a final root.

        The old sequence is cleared first. This form is useful for a forest
        whose complete subtrees remain separate or when more inputs will follow.

        @tparam Args Arguments of the bound `assign_range` overload.
        @param input_args Range or iterator and sentinel, followed by an optional projection.
        @pre The input does not refer to any slot of this frontier.
        @return Success or the first append error, retaining the accepted replacement prefix.
        @note Invalidates all iterators and references even on empty input.
        The cost is one clear followed by one pass through the attempted inputs.
    */
    template <class... Args>
        requires detail::bound_rules<basic_frontier> &&
                 requires(basic_frontier& state_ref, Args&&... range_args) {
                     webcpp::intrusive::assign_range(state_ref, std::forward<Args>(range_args)...);
                 }
    [[nodiscard]] boost::system::result<void> assign_range(Args&&... input_args) {
        return webcpp::intrusive::assign_range(*this, std::forward<Args>(input_args)...);
    }

    /**
        Computes a single root without consuming the stored peaks.

        The rules define how to lift a lone child and how to handle zero leaves.
        A single peak is copied directly. Querying again repeats finalization.
        Further appends continue from the original peaks.

        @return The final commitment or the first closing or parent error.
        @note At most one operation per level and constant extra commitment storage.
        No iterator or reference is invalidated, including on error.
    */
    [[nodiscard]] boost::system::result<T> root() const
        requires root_reduction<Traits, T>
    {
        return webcpp::intrusive::root(*this);
    }

    /**
        Appends a ready commitment using the caller's parent operation.

        Use this member on an unconfigured frontier. It forwards to the explicit
        callback overload of `append`. A failed carry preserves the previous
        prefix, while a successful one invalidates iterators and references.

        @tparam Parent Callable for two children at the same height.
        @param next_leaf New rightmost commitment, taken by value.
        @param combine_nodes Stable operation used for every real pair in this prefix.
        @pre The operation may read its children only during the call.
        @return Success, a capacity or counter error, or the original parent error.
        @note One parent call per trailing one bit of the old leaf count on success.
    */
    template <ordered_parent<T> Parent>
        requires std::same_as<Traits, external_reduction<T>> &&
                 std::is_nothrow_move_constructible_v<T>
    [[nodiscard]] boost::system::result<void> carry(T next_leaf, Parent& combine_nodes) {
        return webcpp::intrusive::append(*this, std::move(next_leaf), combine_nodes);
    }

    /**
        Computes the root of an unconfigured prefix using explicit callbacks.

        Start with a copy of the rightmost peak. For a missing sibling, advance
        one level with `close_right`. At a matching height, combine the earlier
        peak on the left with the partial result on the right.

        @tparam Parent Callable combining two ordered subtrees of the same height.
        @tparam Tail Callable lifting an unpaired rightmost subtree.
        @tparam Empty Nullary operation for a prefix with no leaves.
        @param combine_nodes Parent operation consistent with the accepted prefix.
        @param close_right Operation receiving a child height and the lone commitment.
        @param empty_root Operation invoked only when `empty()` is true.
        @pre Callbacks do not mutate the table or retain references to their arguments.
        @return The computed commitment or the first callback error.
        @note The cost is logarithmic in the leaf count with constant extra storage.
        The prefix, iterators and references survive both success and failure.
    */
    template <ordered_parent<T> Parent, class Tail, class Empty>
        requires std::same_as<Traits, external_reduction<T>> &&
                 detail::finishes_ordered_tree<Tail, Empty, T>
    [[nodiscard]] boost::system::result<T> finish(Parent& combine_nodes, Tail& close_right,
                                                  Empty& empty_root) const {
        return webcpp::intrusive::root(*this, combine_nodes, close_right, empty_root);
    }
};

/**
    Adapts a borrowed frontier to the structural algorithms.

    Both accessors select the same level table. Normal clients can use
    `append`, `append_range`, `assign_range`, `root` and `compute_root`
    directly without obtaining this implementation object.

    @tparam T Commitment stored at a completed level.
    @tparam Traits Bound rules or the explicit-callback marker.
    @tparam Count Unsigned counter for the number of leaves.
*/
template <class T, class Traits, class Count>
struct frontier_access<basic_frontier<T, Traits, Count>> {
    /**
        Selects the table for a mutating algorithm.

        @param state_ref Live frontier with exclusive access to its slots.
        @return A mutable reference to its internal table, valid for the binding's lifetime.
        @note Constant time. A writer must preserve the count and occupancy invariant.
    */
    [[nodiscard]] static auto& access(basic_frontier<T, Traits, Count>& state_ref) noexcept {
        return state_ref.table_;
    }

    /**
        Selects the table for an algorithm that only inspects completed peaks.

        @param state_ref Live frontier whose storage remains stable during the operation.
        @return A const reference to its internal table, valid for the binding's lifetime.
        @note Constant time. No commitment is copied.
    */
    [[nodiscard]] static auto const& access(
        basic_frontier<T, Traits, Count> const& state_ref) noexcept {
        return state_ref.table_;
    }

    /** Prevents borrowing the table of a temporary binding. */
    static void access(basic_frontier<T, Traits, Count> const&&) = delete;
};

/**
    Resolves named options to the canonical type of a borrowed frontier.

    The initial choices are a native-size count and explicit callbacks.
    Options are applied from left to right. The last selection for a given
    setting wins. Equivalent settings yield the same type regardless of
    the order in which independent options were supplied.

    @tparam T Commitment stored at each occupied level.
    @tparam Options Rule selection via `frontier_traits` and counter selection via
    `boost::intrusive::size_type`.
*/
template <class T, class... Options>
    requires detail::peak_count<typename detail::frontier_settings<T, Options...>::size_type> &&
             detail::applicable_rules<
                 typename detail::frontier_settings<T, Options...>::traits_type, T>
struct make_frontier {
    /** Names the resulting `basic_frontier` after resolving all options. */
    using type = basic_frontier<T, typename detail::frontier_settings<T, Options...>::traits_type,
                                typename detail::frontier_settings<T, Options...>::size_type>;
};

/**
    Selects a bounded container of completed binary subtree roots.

    Use `frontier<T>` with explicit parent and closing functions. To reuse
    one set of rules for a whole stream, add `frontier_traits<Rules>`.
    The option `boost::intrusive::size_type<Count>` controls the logical
    counter independently of pointer width.

    Declare the slot array before the binding. For a stream of up to fifteen
    leaves, a `storage_for<4>` array of the selected type is sufficient.
    Read the completed peaks through iteration or request a final root
    when the rules define one.

    @tparam T Stored commitment type, which may carry metadata.
    @tparam Options Named options resolved by `make_frontier`.
*/
template <class T, class... Options>
using frontier = make_frontier<T, Options...>::type;
}  // namespace webcpp::intrusive
#endif
