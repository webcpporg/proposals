// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/cursor.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using state = wi::walk_state;
using flow = wi::walk_control;

void cancel_from_callback(int callback_id) {
    std::array<wi::walk_frame<int>, 1> local_frames;
    wi::depth_first_cursor<int> walk_cursor(42, 1, local_frames, 4);
    auto child_fn = [&](int const&, std::size_t) -> result<std::optional<int>> {
        if (callback_id == 1) {
            walk_cursor.cancel();
            return wi::error::missing_node;
        }
        return std::nullopt;
    };
    auto visitor_fn = [&](int const&, bool entering_node) -> result<flow> {
        auto const nested_result =
            walk_cursor.step(1, 0, child_fn, [](int, bool) -> result<flow> { return flow::next; });
        BOOST_TEST(!nested_result && nested_result.error() == wi::error::invalid_state);
        if (callback_id == (entering_node ? 0 : 2)) {
            walk_cursor.cancel();
            BOOST_TEST(local_frames[0].vertex.has_value());
            if (!local_frames[0].vertex) {
                return wi::error::invalid_state;
            }
        }
        return flow::next;
    };
    BOOST_TEST(walk_cursor.step(1, 4, child_fn, visitor_fn) == state::cancelled);
    BOOST_TEST(walk_cursor.terminal() && !local_frames[0].vertex);
}

void callback_cancellation() {
    for (int callback_id = 0; callback_id < 3; ++callback_id) {
        cancel_from_callback(callback_id);
    }
}

using traversal = wi::depth_first_cursor<int>;
static_assert(!std::is_copy_constructible_v<traversal> && !std::is_copy_assignable_v<traversal>);
static_assert(!std::movable<traversal>);

void resume_contract() {
    std::array<wi::walk_frame<int>, 1> slots;
    traversal walk(7, 3, slots, 1);
    unsigned calls = 0;
    auto const missing = [&](int, std::size_t) -> result<std::optional<int>> {
        ++calls;
        return wi::error::missing_node;
    };
    auto const enter = [](int, bool) -> result<flow> { return flow::next; };
    BOOST_TEST(!walk.terminal() && !walk.pending_parent() && walk.pending_ordinal() == 0);
    BOOST_TEST(walk.resume(3, 7, 0).error() == wi::error::invalid_state);
    BOOST_TEST(walk.step(3, 2, missing, enter) == state::waiting);
    auto const* pending = walk.pending_parent();
    BOOST_TEST(pending && *pending == 7 && walk.pending_ordinal() == 0);
    BOOST_TEST(walk.resume(3, 7, 1).error() == wi::error::conflict);
    BOOST_TEST(walk.resume(3, 8, 0).error() == wi::error::conflict);
    BOOST_TEST(!walk.terminal() && pending == walk.pending_parent());
    BOOST_TEST(walk.resume(3, 7, 0));
    BOOST_TEST(!walk.pending_parent() && calls == 1);
    BOOST_TEST(walk.step(3, 0, missing, enter) == state::paused);
    BOOST_TEST(walk.step(3, 1, missing, enter) == state::waiting);
    BOOST_TEST(walk.resume(4, 7, 0).error() == wi::error::stale);
    BOOST_TEST(walk.terminal() && !slots.front().vertex && !walk.pending_parent());
    walk.cancel();
    BOOST_TEST(walk.resume(3, 7, 0).error() == wi::error::invalid_state);
    BOOST_TEST(walk.step(3, 3, missing, enter).error() == wi::error::stale);
    BOOST_TEST_EQ(calls, 2u);
}

void stack_lifetime() {
    std::array<wi::walk_frame<int>, 2> slots;
    auto const child = [](int, std::size_t) -> result<std::optional<int>> { return 2; };
    auto const stop_on_exit = [](int node, bool entering) -> result<flow> {
        if (!entering) {
            return flow::stop;
        }
        return node == 2 ? flow::prune : flow::next;
    };
    {
        traversal walk(1, 0, slots, 2);
        BOOST_TEST(walk.step(0, 2, child, stop_on_exit) == state::paused);
        BOOST_TEST(slots[0].vertex == 1 && slots[1].vertex == 2);
    }
    BOOST_TEST(!slots[0].vertex && !slots[1].vertex);
    {
        traversal walk(1, 0, slots, 2);
        BOOST_TEST(walk.step(0, 4, child, stop_on_exit) == state::stopped);
        BOOST_TEST(walk.terminal() && !slots[0].vertex && !slots[1].vertex);
        walk.cancel();
        BOOST_TEST(walk.step(0, 1, child, stop_on_exit) == state::stopped);
    }
    traversal empty(1, 0, {}, 0);
    auto const outcome = empty.step(0, 0, child, stop_on_exit);
    BOOST_TEST(outcome.error() == wi::error::insufficient_capacity);
    BOOST_TEST(empty.step(0, 2, child, stop_on_exit) == outcome);
}

constexpr bool arithmetic_limits() {
    auto const limit = std::numeric_limits<std::size_t>::max();
    using wi::detail::child_limit;
    return !child_limit(limit - 1, 1, 2) && child_limit(limit, 1, 2) == wi::error::overflow &&
           child_limit(0, 1, 1) == wi::error::insufficient_capacity;
}

static_assert(arithmetic_limits());

void repeated_leaf() {
    std::array<wi::walk_frame<int>, 2> slots;
    wi::depth_first_cursor<int> cursor(0, 1, slots, 3);
    unsigned entries = 0;
    auto lookup = [](int, std::size_t) -> result<std::optional<int>> { return 1; };
    auto visit = [&](int node, bool entering) -> result<flow> {
        entries += entering;
        return node != 0 ? flow::prune : flow::next;
    };
    for (unsigned step = 0; step < 8; ++step) {
        BOOST_TEST(cursor.step(1, 1, lookup, visit) == state::paused);
    }
    BOOST_TEST(cursor.step(1, 1, lookup, visit).error() == wi::error::depth_exceeded);
    BOOST_TEST_EQ(entries, 3u);
    BOOST_TEST(!slots[0].vertex && !slots[1].vertex);
}

void check_outcome(int mode_id, result<state> const& outcome, std::vector<int> const& event_log) {
    switch (mode_id) {
        case 0:
        case 1:
            BOOST_TEST(outcome == state::complete);
            BOOST_TEST((event_log == std::vector<int>{1, 2, -2, 3, -3, -1}));
            break;
        case 2: BOOST_TEST(outcome.error() == wi::error::conflict && event_log.size() == 5); break;
        case 4: BOOST_TEST(outcome == state::stopped); break;
        case 5: BOOST_TEST(outcome == state::complete && event_log.size() == 2); break;
        case 6: BOOST_TEST(outcome.error() == wi::error::insufficient_capacity); break;
        case 7: BOOST_TEST(outcome.error() == wi::error::depth_exceeded); break;
        case 8: BOOST_TEST(outcome.error() == wi::error::wrong_owner); break;
        case 9: BOOST_TEST(outcome.error() == wi::error::cycle); break;
        default: BOOST_ERROR("Expected a stale traversal while waiting"); break;
    }
}

struct test_walk {
    int mode_id;
    bool suspended_flag{};
    std::vector<int> event_log{};

    [[nodiscard]] result<std::optional<int>> children_of(int parent_id,
                                                         std::size_t child_id) const {
        if (parent_id != 0) {
            return std::nullopt;
        }
        if (child_id == 2) {
            if (mode_id == 2) {
                return wi::error::conflict;
            }
            return std::nullopt;
        }
        if (!suspended_flag && child_id == 1) {
            return wi::error::missing_node;
        }
        if (mode_id == 9) {
            return 0;
        }
        return static_cast<int>(child_id + 1);
    }

    result<flow> visit(int node_id, bool entering_node) {
        if (mode_id == 8 && node_id == 1) {
            return wi::error::wrong_owner;
        }
        event_log.push_back(entering_node ? node_id + 1 : -node_id - 1);
        if (mode_id == 4) {
            return flow::stop;
        }
        if (mode_id == 5 && node_id == 0) {
            return flow::prune;
        }
        return flow::next;
    }

    bool resume_waiting(traversal& machine, auto const& child_fn, auto const& visitor_fn) {
        auto const* parent = machine.pending_parent();
        BOOST_TEST(parent && *parent == 0);
        BOOST_TEST_EQ(machine.pending_ordinal(), 1u);
        BOOST_TEST(!machine.resume(5, 3, 1));
        BOOST_TEST(machine.step(5, 5, child_fn, visitor_fn) == state::waiting);
        if (mode_id == 3) {
            BOOST_TEST(machine.step(6, 1, child_fn, visitor_fn).error() == wi::error::stale);
            return false;
        }
        suspended_flag = true;
        BOOST_TEST(machine.resume(5, 0, 1));
        return true;
    }
};

void exercise_steps(int mode_id) {
    std::array<wi::walk_frame<int>, 2> frame_table;
    traversal machine(0, 5, std::span(frame_table).first(mode_id == 6 ? 1 : 2),
                      mode_id == 7 ? 2 : 9);
    test_walk scenario{.mode_id = mode_id};
    auto const children_of = [&](int parent_id, std::size_t child_id) {
        return scenario.children_of(parent_id, child_id);
    };
    auto const visitor_fn = [&](int node_id, bool entering_node) {
        return scenario.visit(node_id, entering_node);
    };
    BOOST_TEST(machine.step(5, 0, children_of, visitor_fn) == state::paused);
    for (int step_number = 0; step_number < 32; ++step_number) {
        auto const outcome = machine.step(5, mode_id == 1 ? 1 : 100, children_of, visitor_fn);
        if (outcome == state::paused) {
            continue;
        }
        if (outcome == state::waiting) {
            if (!scenario.resume_waiting(machine, children_of, visitor_fn)) {
                break;
            }
            continue;
        }
        // Compare against a snapshot taken before a second step can change the log.
        std::vector<int> const saved_log(scenario.event_log.begin(), scenario.event_log.end());
        BOOST_TEST(machine.step(5, 3, children_of, visitor_fn) == outcome);
        BOOST_TEST(scenario.event_log == saved_log);
        check_outcome(mode_id, outcome, scenario.event_log);
        break;
    }
    BOOST_TEST(machine.terminal());
}
}  // namespace

namespace {
void run_tests() {
    resume_contract();
    stack_lifetime();
    repeated_leaf();
    BOOST_TEST(arithmetic_limits());
    callback_cancellation();
    for (int mode_id = 0; mode_id < 10; ++mode_id) {
        exercise_steps(mode_id);
    }
    wi::depth_first_cursor<int> const empty_cursor(0, 7, {}, 1);
    BOOST_TEST(empty_cursor.terminal());
    std::array<wi::walk_frame<int>, 1> single_table;
    wi::depth_first_cursor<int> cancelled_cursor(1, 7, single_table, 1);
    cancelled_cursor.cancel();
    BOOST_TEST(cancelled_cursor.terminal());
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
