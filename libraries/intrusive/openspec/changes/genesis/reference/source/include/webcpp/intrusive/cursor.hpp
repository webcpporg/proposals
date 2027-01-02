// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Bounded traversal of partially available records. */
#ifndef WEBCPP_INTRUSIVE_CURSOR_HPP
#define WEBCPP_INTRUSIVE_CURSOR_HPP
#include <webcpp/intrusive/config.hpp>

#include <boost/assert.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <webcpp/intrusive/algorithm/fold_hashes.hpp>
#include <webcpp/intrusive/error.hpp>

namespace webcpp::intrusive {
/**
    Describe the outcome of a traversal step.

    Only `paused` and `waiting` permit more work. Call `step` again after a pause. A waiting cursor
    requires `resume` before another lookup.
*/
enum class walk_state {
    paused,     ///< Execution may continue with a fresh quota.
    waiting,    ///< A record is missing from the current snapshot.
    complete,   ///< No more occurrences remain.
    stopped,    ///< The visitor requested a stop.
    cancelled,  ///< The client cancelled the operation.
};
/**
    Select how the cursor proceeds after a visitor event.

    Pruning on entry skips the children and schedules an exit visit. Stopping on either event ends
    the entire walk immediately.
*/
enum class walk_control {
    next,   ///< Continue traversal.
    prune,  ///< Skip descendants and deliver exit.
    stop,   ///< Stop traversal permanently.
};

/**
    Store one active occurrence on the caller-owned traversal stack.

    The cursor manages all fields while it borrows the stack. An empty optional lets a slot exist
    before a handle is available.

    @tparam Handle Identity type used to look up a vertex and detect cycles.
*/
template <class Handle>
struct walk_frame {
    std::optional<Handle> vertex;  ///< Identity at this depth.
    std::size_t ordinal = 0;       ///< Next lookup ordinal.
    bool entered = false;          ///< Entry already delivered.
    bool leaving = false;          ///< Enumeration ended or was pruned.
};

/**
    Traverse an ordered snapshot incrementally with a caller-owned depth-first stack.

    Each occurrence receives an entry and an exit visit on a complete walk. Descendants shared
    across paths are visited on each path. A child equal to any active ancestor, including its own
    parent, terminates the walk with `error::cycle`.

    The number of slots bounds the length of the active path. A separate total limit bounds entries
    over the whole walk. Each call to `step` can also bound its own callbacks. A child lookup that
    reports `error::missing_node` suspends traversal until the client supplies the missing data and
    calls `resume`.

    The cursor stores handles in the supplied span and never retains callbacks. Checking a child
    takes at most one equality comparison per active frame. No internal allocation or recursive
    descent is required.

    @tparam Handle Stable identity comparable for equality and movable into a frame.
*/
template <std::equality_comparable Handle>
class depth_first_cursor {
    std::span<walk_frame<Handle>> slots_;
    std::uint64_t version_;
    std::size_t remaining_;
    std::size_t active_ = 0;
    walk_state state_ = walk_state::paused;
    bool stepping_ = false;
    boost::system::error_code failure_;

    void release_all() noexcept {
        while (active_ != 0u) {
            slots_[--active_].vertex.reset();
        }
    }

    void fail_with(boost::system::error_code error_code) noexcept {
        failure_ = error_code;
        release_all();
    }

    void push_node(Handle node_id) {
        auto& stack_top = slots_[active_];
        stack_top.vertex.emplace(std::move(node_id));
        stack_top.ordinal = 0;
        stack_top.entered = false;
        stack_top.leaving = false;
        ++active_;
    }

    // push_node constructs the handle before including its slot in the active prefix.
    [[nodiscard]] static Handle const& active_handle(
        walk_frame<Handle> const& frame_slot) noexcept {
        BOOST_ASSERT(frame_slot.vertex.has_value());
        return *frame_slot.vertex;
    }

    // Deliver entry or exit while the callback can still borrow the current handle.
    template <class Visitor>
    void visit_frame(walk_frame<Handle>& current_frame, Visitor& visit_node) {
        if (!current_frame.entered) {
            if (remaining_ == 0) {
                fail_with(error::depth_exceeded);
                return;
            }
            --remaining_;
        }
        auto const& current_id = active_handle(current_frame);
        auto visit_result = std::invoke(visit_node, current_id, !current_frame.entered);
        if (state_ == walk_state::cancelled) {
            return;
        }
        if (!visit_result) {
            fail_with(visit_result.error());
            return;
        }
        if (*visit_result == walk_control::stop) {
            release_all();
            state_ = walk_state::stopped;
            return;
        }
        if (current_frame.leaving) {
            current_frame.vertex.reset();
            --active_;
        } else {
            current_frame.entered = true;
            current_frame.leaving = *visit_result == walk_control::prune;
        }
    }

    // A missing record suspends lookup at the same ordinal.
    template <class Lookup>
    void read_child(walk_frame<Handle>& current_frame, Lookup& child_at) {
        auto const& current_id = active_handle(current_frame);
        auto next_child = std::invoke(child_at, current_id, std::as_const(current_frame.ordinal));
        if (state_ == walk_state::cancelled) {
            return;
        }
        if (!next_child.has_value()) {
            if (next_child.error() == error::missing_node) {
                state_ = walk_state::waiting;
            } else {
                fail_with(next_child.error());
            }
            return;
        }
        auto& child_value = *next_child;
        if (!child_value.has_value()) {
            current_frame.leaving = true;
            return;
        }
        for (std::size_t stack_id = 0; stack_id < active_; ++stack_id) {
            if (active_handle(slots_[stack_id]) == *child_value) {
                fail_with(error::cycle);
                return;
            }
        }
        if (auto const failure =
                detail::child_limit(current_frame.ordinal, active_, slots_.size())) {
            fail_with(*failure);
            return;
        }
        push_node(std::move(*child_value));
        ++current_frame.ordinal;
    }

public:
    /**
        Prepare a traversal without invoking any callback.

        @param root_id First vertex to enter.
        @param snapshot_id Version identifying the stable topology for the entire walk.
        @param stack_space Exclusive frame storage that must outlive the cursor. Provide one slot
            per active occurrence, including the root.
        @param total_limit Maximum entry visits over all steps, counting repeated occurrences.
        @post The cursor starts paused. An empty span instead records `error::insufficient_capacity`
            for the first and subsequent steps.
    */
    depth_first_cursor(Handle root_id, std::uint64_t snapshot_id,
                       std::span<walk_frame<Handle>> stack_space, std::size_t total_limit)
        : slots_(stack_space), version_(snapshot_id), remaining_(total_limit) {
        if (slots_.empty()) {
            fail_with(error::insufficient_capacity);
        } else {
            push_node(std::move(root_id));
        }
    }

    /** A cursor cannot share its mutable stack. */
    depth_first_cursor(depth_first_cursor const&) = delete;
    /** A cursor cannot replace another cursor's live stack. */
    depth_first_cursor& operator=(depth_first_cursor const&) = delete;

    /**
        Release active handles in time linear in the current depth.

        No further callbacks run and source records remain owned by the caller.
    */
    ~depth_first_cursor() { release_all(); }

    /**
        Check whether traversal has ended permanently.

        @return True after completion, a visitor stop, cancellation or a terminal error. Pausing and
            waiting both return false.
    */
    [[nodiscard]] bool terminal() const noexcept {
        return failure_ || (state_ != walk_state::waiting && state_ != walk_state::paused);
    }

    /**
        Identify the parent of a missing child lookup.

        @return A pointer into the active stack while waiting, otherwise null. Use the pointer only
            until a successful resume, termination or destruction.
    */
    [[nodiscard]] Handle const* pending_parent() const noexcept {
        return (active_ != 0u) && state_ == walk_state::waiting
                   ? std::addressof(active_handle(slots_[active_ - 1]))
                   : nullptr;
    }

    /**
        Identify the child slot awaiting data.

        @return The zero-based missing child ordinal while waiting, otherwise zero. Check
            `pending_parent()` to distinguish the first ordinal from no pending read.
    */
    [[nodiscard]] std::size_t pending_ordinal() const noexcept {
        return pending_parent() ? slots_[active_ - 1].ordinal : 0;
    }

    /**
        Allow the cursor to retry a suspended lookup.

        Supply the missing data to the lookup source before continuing. This call performs no
        lookup. The next step with a positive quota retries the same ordinal without repeating the
        entry event.

        @param snapshot_id Version associated with the completed read.
        @param parent_id Parent reported by `pending_parent()`.
        @param child_id Zero-based ordinal reported by `pending_ordinal()`.
        @return Success on a match, `error::invalid_state` without a pending read, or
            `error::conflict` for a different parent or ordinal. A conflicting read leaves the
            cursor waiting. A different version terminates it with `error::stale`.
    */
    [[nodiscard]] boost::system::result<void> resume(std::uint64_t snapshot_id,
                                                     Handle const& parent_id,
                                                     std::size_t child_id) {
        if (!pending_parent()) {
            return error::invalid_state;
        }
        if (snapshot_id != version_) {
            fail_with(error::stale);
            return failure_;
        }
        if (*pending_parent() != parent_id || pending_ordinal() != child_id) {
            return error::conflict;
        }
        state_ = walk_state::paused;
        return {};
    }

    /**
        End a live traversal without delivering further visits.

        Cancellation from a callback takes precedence over its result. The current handle remains
        valid until the callback returns. Releasing the frames costs time linear in the active
        depth. Cancelling a terminal cursor has no effect.
    */
    void cancel() noexcept {
        if (!terminal()) {
            state_ = walk_state::cancelled;
            if (!stepping_) {
                release_all();
            }
        }
    }

    /**
        Advance the walk by a bounded number of callbacks.

        An entry, an exit and a child lookup each spend one unit of quota. With zero quota no
        callbacks run. Exhausting the quota preserves the next action. A waiting cursor stays
        suspended until a matching `resume`. Terminal outcomes persist across subsequent calls.

        An empty optional ends a child sequence. Only a lookup returning `error::missing_node`
        suspends the walk. Other lookup errors and all visitor errors terminate it. The visitor may
        prune on entry or stop on either event. A stop or failure discards the remaining frames
        without synthetic exit events.

        Each accepted child requires space for one more active handle and a scan of the active path.
        All handle references passed to callbacks are borrowed for the duration of the call.

        @tparam Lookup Ordered child lookup satisfying `child_lookup`.
        @tparam Visitor Callable returning `boost::system::result<walk_control>`.
        @param snapshot_id Version supplied at construction.
        @param call_quota Maximum combined number of lookup and visitor calls in this step.
        @param child_at Lookup invoked with the current handle and a zero-based ordinal.
        @param visit_node Visitor invoked with the current handle and a flag that is true on entry
            and false on exit.
        @return The resulting state or a callback error. A changed snapshot reports `error::stale`,
            a back edge `error::cycle`, a full stack `error::insufficient_capacity`, an exhausted
            entry budget `error::depth_exceeded` and an unrepresentable next ordinal
            `error::overflow`. A nested call returns `error::invalid_state` without advancing the
            outer step.
    */
    template <child_lookup<Handle> Lookup, class Visitor>
    [[nodiscard]] boost::system::result<walk_state> step(std::uint64_t snapshot_id,
                                                         std::size_t call_quota, Lookup&& child_at,
                                                         Visitor&& visit_node) {
        if (stepping_) {
            return error::invalid_state;
        }
        if (failure_) {
            return failure_;
        }
        if (terminal()) {
            return state_;
        }
        if (snapshot_id != version_) {
            fail_with(error::stale);
            return failure_;
        }
        if (state_ == walk_state::waiting) {
            return state_;
        }

        struct step_scope {
            depth_first_cursor& cursor_ref;

            ~step_scope() {
                cursor_ref.stepping_ = false;
                if (cursor_ref.state_ == walk_state::cancelled) {
                    cursor_ref.release_all();
                }
            }
        };

        step_scope const step_guard{*this};

        stepping_ = true;
        while (active_ != 0 && call_quota != 0) {
            --call_quota;
            auto& current_frame = slots_[active_ - 1];
            if (!current_frame.entered || current_frame.leaving) {
                visit_frame(current_frame, visit_node);
            } else {
                read_child(current_frame, child_at);
            }
            if (failure_) {
                return failure_;
            }
            if (state_ != walk_state::paused) {
                return state_;
            }
        }
        if (active_ == 0) {
            state_ = walk_state::complete;
        }
        return state_;
    }
};
}  // namespace webcpp::intrusive
#endif
