// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <optional>
#include <span>
#include <vector>
#include <webcpp/intrusive/cursor.hpp>
namespace wi = webcpp::intrusive;
using boost::system::result;
using state = wi::walk_state;
using flow = wi::walk_control;

void callback_cancellation() {
    for (int callback_id = 0; callback_id < 3; ++callback_id) {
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
            auto nested_result = walk_cursor.step(
                1, 0, child_fn, [](int, bool) -> result<flow> { return flow::next; });
            BOOST_TEST(!nested_result && nested_result.error() == wi::error::invalid_state);
            if (callback_id == (entering_node ? 0 : 2)) {
                walk_cursor.cancel();
                BOOST_TEST(local_frames[0].vertex.has_value());
                if (!local_frames[0].vertex)
                    return wi::error::invalid_state;
            }
            return flow::next;
        };
        BOOST_TEST(walk_cursor.step(1, 4, child_fn, visitor_fn) == state::cancelled);
        BOOST_TEST(walk_cursor.terminal() && !local_frames[0].vertex);
    }
}

int main() {
    callback_cancellation();
    for (int mode_id = 0; mode_id < 10; ++mode_id) {
        std::array<wi::walk_frame<int>, 2> frame_table;
        wi::depth_first_cursor<int> machine(
            0, 5, std::span(frame_table).first(mode_id == 6 ? 1 : 2), mode_id == 7 ? 2 : 9);
        bool suspended_flag = false;
        std::vector<int> event_log;
        auto children_of = [&](int parent_id, std::size_t child_id) -> result<std::optional<int>> {
            if (parent_id != 0)
                return std::nullopt;
            if (child_id == 2) {
                if (mode_id == 2)
                    return wi::error::conflict;
                return std::nullopt;
            }
            if (!suspended_flag && child_id == 1)
                return wi::error::missing_node;
            if (mode_id == 9)
                return 0;
            return static_cast<int>(child_id + 1);
        };
        auto visitor_fn = [&](int node_id, bool entering_node) -> result<flow> {
            if (mode_id == 8 && node_id == 1)
                return wi::error::wrong_owner;
            event_log.push_back(entering_node ? node_id + 1 : -node_id - 1);
            if (mode_id == 4)
                return flow::stop;
            if (mode_id == 5 && node_id == 0)
                return flow::prune;
            return flow::next;
        };
        BOOST_TEST(machine.step(5, 0, children_of, visitor_fn) == state::paused);
        for (int step_number = 0; step_number < 32; ++step_number) {
            auto outcome = machine.step(5, mode_id == 1 ? 1 : 100, children_of, visitor_fn);
            if (outcome == state::paused)
                continue;
            if (outcome == state::waiting) {
                BOOST_TEST_EQ(*machine.pending_parent(), 0);
                BOOST_TEST_EQ(machine.pending_ordinal(), 1u);
                BOOST_TEST(!machine.resume(5, 3, 1));
                BOOST_TEST(machine.step(5, 5, children_of, visitor_fn) == state::waiting);
                if (mode_id == 3) {
                    BOOST_TEST(machine.step(6, 1, children_of, visitor_fn).error() ==
                               wi::error::stale);
                    break;
                }
                suspended_flag = true;
                BOOST_TEST(machine.resume(5, 0, 1));
                continue;
            }
            auto saved_log = event_log;
            BOOST_TEST(machine.step(5, 3, children_of, visitor_fn) == outcome);
            BOOST_TEST(event_log == saved_log);
            if (mode_id < 2) {
                BOOST_TEST(outcome == state::complete);
                BOOST_TEST((event_log == std::vector<int>{1, 2, -2, 3, -3, -1}));
            }
            if (mode_id == 2)
                BOOST_TEST(outcome.error() == wi::error::conflict && event_log.size() == 5);
            if (mode_id == 4)
                BOOST_TEST(outcome == state::stopped);
            if (mode_id == 5)
                BOOST_TEST(outcome == state::complete && event_log.size() == 2);
            if (mode_id == 6)
                BOOST_TEST(outcome.error() == wi::error::insufficient_capacity);
            if (mode_id == 7)
                BOOST_TEST(outcome.error() == wi::error::depth_exceeded);
            if (mode_id == 8)
                BOOST_TEST(outcome.error() == wi::error::wrong_owner);
            if (mode_id == 9)
                BOOST_TEST(outcome.error() == wi::error::cycle);
            break;
        }
        BOOST_TEST(machine.terminal());
    }
    wi::depth_first_cursor<int> empty_cursor(0, 7, {}, 1);
    BOOST_TEST(empty_cursor.terminal());
    std::array<wi::walk_frame<int>, 1> single_table;
    wi::depth_first_cursor<int> cancelled_cursor(1, 7, single_table, 1);
    cancelled_cursor.cancel();
    BOOST_TEST(cancelled_cursor.terminal());
    return boost::report_errors();
}
