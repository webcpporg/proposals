// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <optional>
#include <span>
#include <utility>
#include <webcpp/intrusive/fold.hpp>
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
        if (node_id.index == 1 && mode == 1)
            return wi::error::stale;
        if (node_id.index == 1 && mode == 2)
            return handle{0};
        if (node_id.index == 0 && child_id < 3)
            return handle{static_cast<int>(child_id + 1)};
        if (node_id.index == 2 && !child_id)
            return handle{4};
        return std::nullopt;
    }
};

static_assert(wi::child_lookup<query, handle>);
static_assert(!wi::child_lookup<int, handle>);

int main() {
    std::array<wi::fold_frame<handle, number>, 3> frame_array;
    for (int mode_value = 0; mode_value < 8; ++mode_value) {
        auto frame_span = std::span(frame_array).first(mode_value == 3 ? 2 : 3);
        int visit_order = 0;
        auto fold_result = wi::fold_hashes(
            handle{0}, query{mode_value},
            [&](handle node_id) -> result<number> {
                if (mode_value == 4)
                    return wi::error::conflict;
                return number(node_id.index);
            },
            [&](number& parent_value, number&& child_value) -> result<void> {
                if (mode_value == 5)
                    return wi::error::overflow;
                parent_value.value += child_value.value;
                return {};
            },
            [&](handle, number&& node_value) -> result<number> {
                if (mode_value == 6)
                    return wi::error::missing_node;
                return std::move(node_value);
            },
            [&](handle node_id, number const&) -> result<void> {
                if (mode_value == 7)
                    return wi::error::wrong_owner;
                visit_order = visit_order * 10 + node_id.index;
                return {};
            },
            frame_span);
        if (!mode_value) {
            BOOST_TEST(fold_result && fold_result->value == 10);
            BOOST_TEST_EQ(visit_order, 14230);
        } else {
            constexpr wi::error error_list[] = {
                wi::error::stale,      wi::error::cycle,    wi::error::insufficient_capacity,
                wi::error::conflict,   wi::error::overflow, wi::error::missing_node,
                wi::error::wrong_owner};
            BOOST_TEST(!fold_result && fold_result.error() == error_list[mode_value - 1]);
        }
        for (auto const& stack_frame : frame_array)
            BOOST_TEST(!stack_frame);
    }
    return boost::report_errors();
}
