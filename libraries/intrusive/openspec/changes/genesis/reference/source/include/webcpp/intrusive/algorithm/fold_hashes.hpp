// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Bounded postorder evaluation with independent initialization, reduction and output. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_FOLD_HASHES_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_FOLD_HASHES_HPP
#include <webcpp/intrusive/config.hpp>

#include <boost/assert.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <webcpp/intrusive/error.hpp>

namespace webcpp::intrusive {
/**
    Require an ordered child lookup that distinguishes exhaustion from failure.

    A lookup receives a parent handle and a zero-based ordinal. It returns
    `boost::system::result<std::optional<Handle>>`. An engaged optional identifies the child. An
    empty optional ends enumeration, so ordinals must be contiguous. A missing record that prevents
    enumeration should produce an error.

    A leaf or a subtree represented by an already available result can end enumeration at ordinal
    zero. A logical blank that must itself be visited still needs a handle.

    @tparam Lookup Callable invoked as an lvalue with the parent and ordinal.
    @tparam Handle Logical node identity returned for a present child.
*/
template <class Lookup, class Handle>
concept child_lookup =
    requires(Lookup& child_query, Handle const& node_id, std::size_t const child_id) {
        {
            std::invoke(child_query, node_id, child_id)
        } -> std::same_as<boost::system::result<std::optional<Handle>>>;
    };

namespace detail {
/** Check callbacks with the same argument categories used by the stack. */
template <class Handle, class State, class Add, class Emit, class Result>
concept fold_consumers = std::same_as<Result, boost::system::result<typename Result::value_type>> &&
                         requires(Handle const& node_id, State& parent_state, Add& add_child,
                                  Emit& emit_node, Result::value_type& child_value) {
                             {
                                 std::invoke(add_child, parent_state, std::move(child_value))
                             } -> std::same_as<boost::system::result<void>>;
                             {
                                 std::invoke(emit_node, node_id, std::as_const(child_value))
                             } -> std::same_as<boost::system::result<void>>;
                         };

/** Position, partial state and next ordinal of an active fold. */
template <class Handle, class State>
struct active_node {
    /** Logical position of this occurrence. */
    Handle position;
    /** Reduction state accumulated so far. */
    State state;
    /** Ordinal of the next child. */
    std::size_t next;
};
}  // namespace detail
/**
    Reserve one active position and its partial reduction for `fold_hashes`.

    A default-constructed slot is empty and requires no default constructor for the handle or the
    state. Provide one slot per position on the longest active root-to-leaf path, including both
    endpoints.

    @tparam Handle Copyable position type compared for equality along the current path.
    @tparam State Movable accumulator for one occurrence of a node.
*/
template <class Handle, class State>
using fold_frame = std::optional<detail::active_node<Handle, State>>;

namespace detail {
/** A present child at this position would require an unrepresentable successor. */
[[nodiscard]] constexpr bool last_ordinal(std::size_t ordinal) noexcept {
    return ordinal == std::numeric_limits<std::size_t>::max();
}

/** Check that a child has both a free slot and a representable next ordinal. */
[[nodiscard]] constexpr std::optional<error> child_limit(std::size_t ordinal, std::size_t depth,
                                                         std::size_t capacity) noexcept {
    if (depth >= capacity) {
        return error::insufficient_capacity;
    }
    if (last_ordinal(ordinal)) {
        return error::overflow;
    }
    return {};
}

/** Own the lifetime of the active prefix of the caller's frame span. */
template <class Handle, class State, std::size_t Extent>
struct fold_stack {
    /** Borrowed optional frames in root-to-leaf order. */
    std::span<fold_frame<Handle, State>, Extent> slots;
    /** Length of the live prefix. */
    std::size_t count = 0;

    /** Release active records on every exit. */
    ~fold_stack() {
        while (count != 0) {
            slots[--count].reset();
        }
    }

    /** A nonempty stack must have a live top before a child lookup. */
    template <class Lookup>
    [[nodiscard]] boost::system::result<std::optional<Handle>> read_child(Lookup& lookup) const {
        auto const& current = slots[count - 1];
        if (!current.has_value()) {
            return error::invalid_state;
        }
        auto child = std::invoke(lookup, current->position, current->next);
        if (child.has_value() && child->has_value() && last_ordinal(current->next)) {
            return error::overflow;
        }
        return child;
    }

    /** Only a surviving parent may consume a completed child. */
    template <class Add, class Value>
    [[nodiscard]] boost::system::result<void> reduce(Add& add, Value&& value) {
        auto& parent = slots[count - 1];
        if (!parent.has_value()) {
            return error::invalid_state;
        }
        return std::invoke(add, parent->state, std::forward<Value>(value));
    }

    /** Publish the next frame only after its initializer succeeds. */
    template <class Start>
    [[nodiscard]] boost::system::result<void> push_node(Handle const& node_id, Start& start_node) {
        for (std::size_t stack_index = 0; stack_index < count; ++stack_index) {
            auto const& ancestor_slot = slots[stack_index];
            if (!ancestor_slot.has_value()) {
                return error::invalid_state;
            }
            if (ancestor_slot->position == node_id) {
                return error::cycle;
            }
        }
        if (count == slots.size()) {
            return error::insufficient_capacity;
        }
        if (slots[count]) {
            return error::invalid_state;
        }
        auto node_state = std::invoke(start_node, node_id);
        if (!node_state.has_value()) {
            return node_state.error();
        }
        slots[count].emplace(active_node<Handle, State>{node_id, std::move(*node_state), 0});
        ++count;
        return {};
    }
};
}  // namespace detail

/**
    Reduce a rooted topology in child order and emit each finished value in postorder.

    For each occurrence, `start_node` creates a partial state before the first lookup. The fold
    queries ordinal zero and proceeds until an empty optional ends the sequence. Each completed
    child is emitted, then moved into its parent reduction before the next lookup. After the last
    child, `finish_node` consumes the state and `emit_node` observes the result, including at the
    root.

    The callbacks define the entire reduction. A leaf finishes its initial state directly. To reuse
    an existing subtree value, initialize its state from that value and expose no children at that
    position. The fold invokes no hash backend on its own.

    A handle already on the active path is a cycle. Shared descendants on separate paths are
    processed once per occurrence. The fold needs one external frame per active position. For each
    edge it compares the child with at most the current path length in handles. Other work is linear
    in visited occurrences plus callback costs. There is no recursion or internal allocation.

    @tparam Handle Copyable identity whose equality detects repeated positions on a path.
    @tparam Lookup Ordered child source satisfying `child_lookup`.
    @tparam Start Initializer returning `boost::system::result<State>`.
    @tparam Add Child reducer returning `boost::system::result<void>`.
    @tparam Finish Finalizer returning a `boost::system::result` containing the completed value.
    @tparam Emit Observer returning `boost::system::result<void>`.
    @tparam State Movable partial reduction held in an active frame.
    @tparam Extent Static frame span extent or `std::dynamic_extent`.
    @param root_id First position to enter and last position to emit.
    @param child_query Lookup receiving the current position and zero-based child ordinal.
    @param start_node Initializer receiving a position by const reference.
    @param add_child Reducer receiving the mutable parent state and a completed child value as an
        rvalue.
    @param finish_node Finalizer receiving the position and its state as an rvalue.
    @param emit_node Observer receiving the position and completed value by const reference, valid
        for the call.
    @param work_space Exclusive frame storage, including a slot for the root. Each slot
        must be empty when needed. The fold rejects an occupied slot before initialization
        and leaves its contents intact.
    @pre Keep the topology stable. Callbacks must leave management of the frames to the algorithm.
    @return The completed root or the first callback error. A repeated active handle reports
        `error::cycle`, a short stack `error::insufficient_capacity`, an unrepresentable next
        ordinal `error::overflow` and an inconsistent stack `error::invalid_state`.
    @post The fold releases its active frames on every exit. Prior callback effects, including
        emitted children on a later reduction failure, are retained.
*/
template <std::equality_comparable Handle, child_lookup<Handle> Lookup, class Start, class Add,
          class Finish, class Emit, class State, std::size_t Extent>
    requires std::copy_constructible<Handle> && std::move_constructible<State> &&
             std::same_as<std::invoke_result_t<Start&, Handle const&>,
                          boost::system::result<State>> &&
             detail::fold_consumers<Handle, State, Add, Emit,
                                    std::invoke_result_t<Finish&, Handle const&, State&&>>
[[nodiscard]] auto fold_hashes(Handle root_id, Lookup&& child_query, Start&& start_node,
                               Add&& add_child, Finish&& finish_node, Emit&& emit_node,
                               std::span<fold_frame<Handle, State>, Extent> work_space)
    -> std::invoke_result_t<Finish&, Handle const&, State&&> {
    detail::fold_stack<Handle, State, Extent> node_stack{work_space};
    if (auto const push_result = node_stack.push_node(root_id, start_node); !push_result) {
        return push_result.error();
    }
    for (;;) {
        auto next_child = node_stack.read_child(child_query);
        if (!next_child.has_value()) {
            return next_child.error();
        }
        auto& current_slot = work_space[node_stack.count - 1];
        BOOST_ASSERT(current_slot.has_value());
        auto& current_node = *current_slot;
        auto const& child_id = *next_child;
        if (child_id) {
            if (auto const push_result = node_stack.push_node(*child_id, start_node);
                !push_result) {
                return push_result.error();
            }
            ++current_node.next;
            continue;
        }
        auto const& node_id = std::as_const(current_node.position);
        auto node_value = std::invoke(finish_node, node_id, std::move(current_node.state));
        if (!node_value.has_value()) {
            return node_value.error();
        }
        if (auto const emit_result = std::invoke(emit_node, node_id, std::as_const(*node_value));
            !emit_result) {
            return emit_result.error();
        }
        work_space[--node_stack.count].reset();
        if (node_stack.count == 0) {
            return node_value;
        }
        if (auto const add_result = node_stack.reduce(add_child, std::move(*node_value));
            !add_result) {
            return add_result.error();
        }
    }
}
}  // namespace webcpp::intrusive
#endif
