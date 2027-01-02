// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <webcpp/intrusive/fold.hpp>
#include "support/checked_main.hpp"

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;

struct handle {
    int index;
    bool operator==(handle const&) const = default;
};

struct number {
    int value;

    explicit number(int input_value) : value(input_value) {}

    number(number&&) = default;
};

struct query {
    int mode;

    result<std::optional<handle>> operator()(handle node_id, std::size_t child_id) const {
        if (node_id.index == 1 && mode == 1) {
            return wi::error::stale;
        }
        if (node_id.index == 1 && mode == 2) {
            return handle{0};
        }
        if (node_id.index == 0 && child_id < 3) {
            return handle{static_cast<int>(child_id + 1)};
        }
        if (node_id.index == 2 && (child_id == 0u)) {
            return handle{4};
        }
        return std::nullopt;
    }
};

static_assert(wi::child_lookup<query, handle>);
static_assert(!wi::child_lookup<int, handle>);

void occupied_workspace() {
    std::array<wi::fold_frame<handle, number>, 3> slots;
    unsigned starts = 0;
    auto const run = [&] {
        starts = 0;
        return wi::fold_hashes(
            handle{0}, query{0},
            [&](handle node_id) -> result<number> {
                ++starts;
                return number(node_id.index);
            },
            [](number&, number&&) -> result<void> { return {}; },
            [](handle, number&& value) -> result<number> { return std::move(value); },
            [](handle, number const&) -> result<void> { return {}; }, std::span(slots));
    };
    for (unsigned const depth : {0u, 1u}) {
        slots[depth].emplace(handle{7}, number{42}, 3u);
        auto const rejected = run();
        BOOST_TEST(!rejected && rejected.error() == wi::error::invalid_state);
        BOOST_TEST_EQ(starts, depth);
        auto const& record = slots[depth];
        BOOST_TEST(record && record->state.value == 42 && record->next == 3);
        slots[depth].reset();
        BOOST_TEST(!slots[0] && !slots[1] && !slots[2]);
    }
    BOOST_TEST(run().has_value());
    BOOST_TEST_EQ(starts, 5u);
}

// Check the last ordinal directly on an owned stack with no active traversal.
void ordinal_priority() {
    constexpr auto limit = std::numeric_limits<std::size_t>::max();
    std::array<wi::fold_frame<handle, number>, 2> slots;
    for (unsigned const depth : {1u, 2u}) {
        slots[0].emplace(handle{0}, number{7}, limit);
        wi::detail::fold_stack<handle, number, std::dynamic_extent> stack{
            .slots = std::span(slots).first(depth),
            .count = 1,
        };
        unsigned starts = 0;
        auto start = [&](handle) -> result<number> {
            ++starts;
            return number{0};
        };
        for (int const child_id : {0, 1}) {
            auto child = [&](handle, std::size_t ordinal) -> result<std::optional<handle>> {
                BOOST_TEST_EQ(ordinal, limit);
                return handle{child_id};
            };
            auto const next = stack.read_child(child);
            if (next) {
                auto const& candidate = *next;
                BOOST_TEST(candidate &&
                           stack.push_node(*candidate, start).error() == wi::error::overflow);
            } else {
                BOOST_TEST(next.error() == wi::error::overflow);
            }
        }
        BOOST_TEST_EQ(starts, 0u);
        BOOST_TEST_EQ(stack.count, 1u);
        auto const& top = slots[0];
        BOOST_TEST(top && top->next == limit);
        auto done = [](handle, std::size_t) -> result<std::optional<handle>> {
            return std::nullopt;
        };
        auto const final = stack.read_child(done);
        BOOST_TEST(final && !*final);
    }
    BOOST_TEST(!slots[0] && !slots[1]);
}

// Test defensive stack operations separately from the exclusive public traversal.
void missing_frame() {
    std::array<wi::fold_frame<handle, number>, 1> slots;
    wi::detail::fold_stack<handle, number, 1> stack{.slots = std::span(slots), .count = 1};
    auto start = [](handle) -> result<number> { return number{0}; };
    auto add = [](number&, number&&) -> result<void> { return {}; };
    query children{0};
    BOOST_TEST(stack.push_node(handle{1}, start).error() == wi::error::invalid_state);
    BOOST_TEST(stack.read_child(children).error() == wi::error::invalid_state);
    BOOST_TEST(stack.reduce(add, number{0}).error() == wi::error::invalid_state);
}

}  // namespace

namespace {
void run_mode(int mode_value) {
    std::array<wi::fold_frame<handle, number>, 3> frame_array;

    auto const frame_span = std::span(frame_array).first(mode_value == 3 ? 2 : 3);
    int visit_order = 0;
    auto fold_result = wi::fold_hashes(
        handle{0}, query{mode_value},
        [&](handle node_id) -> result<number> {
            if (mode_value == 4) {
                return wi::error::conflict;
            }
            return number(node_id.index);
        },
        [&](number& parent_value, number&& child_value) -> result<void> {
            if (mode_value == 5) {
                return wi::error::overflow;
            }
            parent_value.value += child_value.value;
            return {};
        },
        [&](handle, number&& node_value) -> result<number> {
            if (mode_value == 6) {
                return wi::error::missing_node;
            }
            return std::move(node_value);
        },
        [&](handle node_id, number const&) -> result<void> {
            if (mode_value == 7) {
                return wi::error::wrong_owner;
            }
            visit_order = (visit_order * 10) + node_id.index;
            return {};
        },
        frame_span);
    if (mode_value == 0) {
        BOOST_TEST(fold_result && fold_result->value == 10);
        BOOST_TEST_EQ(visit_order, 14230);
    } else {
        constexpr std::array error_list = {
            wi::error::stale,       wi::error::cycle,    wi::error::insufficient_capacity,
            wi::error::conflict,    wi::error::overflow, wi::error::missing_node,
            wi::error::wrong_owner,
        };
        BOOST_TEST(!fold_result &&
                   fold_result.error() == error_list[static_cast<std::size_t>(mode_value - 1)]);
    }
    for (auto const& stack_frame : frame_array) {
        BOOST_TEST(!stack_frame);
    }
}
}  // namespace

namespace {
void run_tests() {
    ordinal_priority();
    missing_frame();
    occupied_workspace();
    for (int mode_value = 0; mode_value < 8; ++mode_value) {
        run_mode(mode_value);
    }
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
