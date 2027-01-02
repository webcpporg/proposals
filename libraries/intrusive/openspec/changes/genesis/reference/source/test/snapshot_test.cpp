// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/snapshot.hpp>

#include <boost/core/lightweight_test.hpp>
#include "support/checked_main.hpp"

#include <array>
#include <concepts>
#include <cstdint>
#include <optional>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using pool = wi::snapshot_pool<unsigned>;
static_assert(!std::copy_constructible<pool> && !std::move_constructible<pool>);

struct combine {
    result<unsigned> operator()(unsigned left, unsigned right) const { return (10 * left) + right; }
};

// Collection invalidates the old generation even when the same slot and value return.
void identity_reuse() {
    pool::id_type const missing{};
    std::array<wi::snapshot_slot<unsigned>, 1> storage{};
    pool tree(storage);
    BOOST_TEST(tree.capacity() == 1 && tree.size() == 0);
    BOOST_TEST(tree.at(missing).error() == wi::error::stale);
    BOOST_TEST(tree.children(missing).error() == wi::error::stale);
    auto const first = tree.leaf(9u);
    if (!BOOST_TEST(first)) {
        return;
    }
    auto const copy = *first;
    BOOST_TEST(copy == *first && copy != missing);
    BOOST_TEST(tree.children(copy).error() == wi::error::missing_node);
    BOOST_TEST(tree.leaf(8u).error() == wi::error::insufficient_capacity);
    BOOST_TEST(tree.collect(std::array{copy}) == 0u && tree.size() == 1);
    BOOST_TEST(tree.collect({}) == 1u && tree.size() == 0);
    auto const second = tree.leaf(9u);
    if (!BOOST_TEST(second)) {
        return;
    }
    auto const fresh = tree.at(*second);
    BOOST_TEST(*second != copy && fresh && *fresh == 9u);
    BOOST_TEST(tree.at(copy).error() == wi::error::stale);
    BOOST_TEST(tree.children(copy).error() == wi::error::stale);
    BOOST_TEST(tree.collect(std::array{copy}).error() == wi::error::stale);
    auto const retained = tree.at(*second);
    BOOST_TEST(tree.size() == 1 && retained && *retained == 9u);
}

void nested_mutation() {
    std::array<wi::snapshot_slot<unsigned>, 8> slot_data{};
    pool tree_index(slot_data);
    auto leaf_id = tree_index.leaf(1);
    if (!BOOST_TEST(leaf_id.has_value())) {
        return;
    }
    auto const combine_values = [&](unsigned left_value, unsigned right_value) -> result<unsigned> {
        auto const nested_leaf = tree_index.leaf(9);
        BOOST_TEST(!nested_leaf && nested_leaf.error() == wi::error::invalid_state);
        return left_value + right_value;
    };
    auto root_id = tree_index.join(*leaf_id, *leaf_id, combine_values);
    if (!BOOST_TEST(root_id.has_value())) {
        return;
    }
    std::array<std::optional<unsigned>, 2> work_space;
    BOOST_TEST(tree_index.replace(*root_id, 1, 4, work_space, combine_values));
    BOOST_TEST_EQ(tree_index.size(), 4u);
}

bool matches(pool const& tree, pool::id_type id, unsigned wanted) {
    auto const actual = tree.at(id);
    return actual && *actual == wanted;
}

using workspace = std::array<std::optional<unsigned>, 3>;

void check_rejected_edits(pool& tree, pool::id_type base, workspace& scratch) {
    BOOST_TEST(!tree.replace(base, 4, 5, scratch, combine{}));
    BOOST_TEST(!tree.replace(base, 3, 5, std::span(scratch).first(2), combine{}));
    auto const fail = [](unsigned, unsigned) -> result<unsigned> { return wi::error::stale; };
    BOOST_TEST(tree.replace(base, 3, 5, scratch, fail).error() == wi::error::stale);
    BOOST_TEST_EQ(tree.size(), 10u);
}

pool::id_type replay_delta(pool& tree, pool::id_type base, pool::id_type changed,
                           workspace& scratch) {
    auto replay = base;
    unsigned changes = 0;
    auto const apply = [&](std::uint64_t ordinal, unsigned from, unsigned to) -> result<void> {
        ++changes;
        BOOST_TEST(ordinal == 1 && from == 2 && to == 8);
        auto next = tree.replace(replay, ordinal, to, scratch, combine{});
        if (!next) {
            return next.error();
        }
        replay = *next;
        return {};
    };
    BOOST_TEST(tree.diff(base, changed, apply) == 5u);
    BOOST_TEST_EQ(changes, 1u);
    BOOST_TEST(matches(tree, replay, 214u));
    BOOST_TEST(tree.diff(replay, changed, apply).has_value());
    BOOST_TEST_EQ(changes, 1u);
    return replay;
}

void check_collection(pool& tree, pool::id_type base, pool::id_type changed,
                      pool::id_type first_branch, pool::id_type second_branch,
                      pool::id_type replay) {
    BOOST_TEST(!tree.leaf(5));
    BOOST_TEST(!tree.join(base, first_branch, combine{}));
    BOOST_TEST(tree.collect(std::array{base, changed}) == 3u);
    BOOST_TEST(!tree.at(replay));
    BOOST_TEST(tree.collect(std::array{changed}) == 3u);
    BOOST_TEST(matches(tree, second_branch, 34u) && !tree.at(first_branch));
    BOOST_TEST(matches(tree, changed, 214u));
    BOOST_TEST(tree.leaf(90).has_value());
    BOOST_TEST(!tree.at(base));
    BOOST_TEST(!tree.collect(std::array{base}));
    BOOST_TEST_EQ(tree.size(), 8u);
    std::array<wi::snapshot_slot<unsigned>, 2> other_slots{};
    pool const other{other_slots};
    BOOST_TEST(!other.at(changed));
    BOOST_TEST(tree.collect({}) == 8u);
    BOOST_TEST_EQ(tree.size(), 0u);
}

void sharing() {
    std::array<wi::snapshot_slot<unsigned>, 13> slots{};
    pool tree{slots};
    std::array<pool::id_type, 4> leaves{};
    for (unsigned i = 0; i < 4; ++i) {
        auto fresh = tree.leaf(i + 1);
        if (!BOOST_TEST(fresh.has_value())) {
            return;
        }
        leaves[i] = *fresh;
    }
    auto left = tree.join(leaves[0], leaves[1], combine{});
    auto right = tree.join(leaves[2], leaves[3], combine{});
    if (!BOOST_TEST(left && right)) {
        return;
    }
    auto base = tree.join(*left, *right, combine{});
    if (!BOOST_TEST(base.has_value())) {
        return;
    }
    workspace scratch{};
    auto changed = tree.replace(*base, 1, 8, scratch, combine{});
    if (!BOOST_TEST(changed.has_value())) {
        return;
    }
    BOOST_TEST(matches(tree, *base, 154u) && matches(tree, *changed, 214u));
    auto branches = tree.children(*changed);
    BOOST_TEST(branches && (*branches)[0] != *left && (*branches)[1] == *right);
    BOOST_TEST_EQ(tree.size(), 10u);
    check_rejected_edits(tree, *base, scratch);
    auto const replay = replay_delta(tree, *base, *changed, scratch);
    check_collection(tree, *base, *changed, *left, *right, replay);
}

constexpr bool arithmetic_limits() {
    using wi::detail::reservation_error;
    return !reservation_error(1, 1, UINT64_MAX - 1) &&
           reservation_error(1, 1, UINT64_MAX) == wi::error::overflow &&
           !reservation_error(64, 64, UINT64_MAX - 64) &&
           reservation_error(64, 64, UINT64_MAX - 63) == wi::error::overflow &&
           reservation_error(64, 63, UINT64_MAX) == wi::error::insufficient_capacity;
}

static_assert(arithmetic_limits());
}  // namespace

namespace {
void run_tests() {
    BOOST_TEST(arithmetic_limits());
    sharing();
    identity_reuse();
    nested_mutation();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
