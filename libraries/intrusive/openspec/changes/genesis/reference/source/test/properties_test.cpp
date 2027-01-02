// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/cache.hpp>
#include <webcpp/intrusive/cursor.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/radix.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <ranges>
#include <span>
#include <vector>
#include "support/checked_main.hpp"

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using word = std::uint32_t;

constexpr word join_value(word left_value, word right_value) {
    return (left_value * 31u) + (right_value * 17u) + 3u;
}

word reference_root(std::vector<word> leaf_values) {
    while (leaf_values.size() > 1) {
        for (std::size_t row_id = 0; row_id < leaf_values.size(); row_id += 2) {
            leaf_values[row_id / 2] = join_value(leaf_values[row_id], leaf_values[row_id + 1]);
        }
        leaf_values.resize(leaf_values.size() / 2);
    }
    return leaf_values[0];
}

void check_levels(wi::dense_tree<word> const& tree, std::size_t extent_size,
                  std::size_t leaf_count) {
    std::size_t level_count = 0;
    std::size_t actual_count = 0;
    for (auto const row_view : tree.levels()) {
        std::size_t row_pos = 0;
        for (auto const node_id : row_view) {
            auto const width_value = extent_size >> level_count;
            auto const center = (row_pos * 2) + 1;
            BOOST_TEST_EQ(node_id, (center * width_value) - 1);
            ++row_pos;
            auto const index = tree.index_of(node_id);
            BOOST_TEST(index && tree.position_of(*index) == node_id);
            BOOST_TEST(tree.contains(node_id));
            ++actual_count;
        }
        BOOST_TEST_EQ(row_pos, 1 + ((leaf_count - 1) / (extent_size >> level_count)));
        ++level_count;
    }
    BOOST_TEST_EQ(actual_count, tree.size());
    BOOST_TEST_EQ(actual_count, static_cast<std::size_t>(std::ranges::distance(tree.nodes())));
    BOOST_TEST_EQ(level_count, std::bit_width(extent_size));
}

void fill_leaves(wi::dense_tree<word>& tree, std::span<word const> values, std::size_t leaf_count) {
    for (std::size_t node_ordinal = 0; node_ordinal < values.size(); ++node_ordinal) {
        if (node_ordinal < leaf_count) {
            BOOST_TEST(tree.update_leaf(node_ordinal, values[node_ordinal]));
        } else {
            BOOST_TEST(tree.set_padding(node_ordinal, 0));
        }
    }
}

bool check_shape(std::size_t leaf_count, std::mt19937& random_engine) {
    auto const extent_size = std::bit_ceil(leaf_count);
    std::vector<word> leaf_values(extent_size);
    for (auto& leaf_value : std::span(leaf_values).first(leaf_count)) {
        leaf_value = random_engine();
    }
    std::vector<wi::dense_slot<word>> heap_slots((2 * extent_size) + 1);
    std::vector<wi::dense_slot<word>> order_slots((2 * extent_size) - 1);
    heap_slots.front().value = 17;
    heap_slots.back().value = 21;
    auto heap_tree = wi::dense_tree<word>::bind(
        leaf_count, std::span(heap_slots).subspan(1, (2 * extent_size) - 1), wi::layout::heap, 7);
    auto in_tree = wi::dense_tree<word>::bind(leaf_count, order_slots, wi::layout::inorder, 7);
    if (!BOOST_TEST(heap_tree && in_tree)) {
        return false;
    }
    std::size_t parent_calls = 0;
    auto make_parent = [&](std::size_t, word first_value, word second_value) -> result<word> {
        ++parent_calls;
        return join_value(first_value, second_value);
    };
    for (auto* tree_ptr : {&*heap_tree, &*in_tree}) {
        fill_leaves(*tree_ptr, leaf_values, leaf_count);
        parent_calls = 0;
        BOOST_TEST(tree_ptr->recompute_dirty(make_parent));
        BOOST_TEST_EQ(parent_calls, extent_size - 1);
        check_levels(*tree_ptr, extent_size, leaf_count);
        BOOST_TEST(tree_ptr->root() && *tree_ptr->root() == reference_root(leaf_values));
    }
    for (int change_id = 0; change_id < 5; ++change_id) {
        auto const leaf_id = random_engine() % leaf_count;
        leaf_values[leaf_id] = random_engine();
        BOOST_TEST(heap_tree->update_leaf(leaf_id, leaf_values[leaf_id]));
        parent_calls = 0;
        BOOST_TEST(heap_tree->recompute_dirty(make_parent));
        BOOST_TEST_EQ(parent_calls, static_cast<std::size_t>(std::countr_zero(extent_size)));
        BOOST_TEST(heap_tree->root() && *heap_tree->root() == reference_root(leaf_values));
    }
    BOOST_TEST(heap_slots.front().value == 17 && heap_slots.back().value == 21);
    return true;
}

void indexed_shapes(std::mt19937::result_type seed) {
    std::mt19937 random_engine(seed);
    for (std::size_t leaf_count = 1; leaf_count <= 256; ++leaf_count) {
        if (!check_shape(leaf_count, random_engine)) {
            return;
        }
    }
}

void pending_records() {
    std::array<wi::walk_frame<unsigned>, 3> frame_table;
    wi::depth_first_cursor<unsigned> cursor_view(0, 73, frame_table, 5);
    bool received_data = false;
    auto child_at = [&](unsigned node_id,
                        std::size_t ordinal_id) -> result<std::optional<unsigned>> {
        if (node_id == 0 && ordinal_id < 2) {
            return 1u;
        }
        if (node_id == 1 && !ordinal_id) {
            if (!received_data) {
                return wi::error::missing_node;
            }
            return 2u;
        }
        return std::nullopt;
    };
    std::array<unsigned, 3> visit_counts{};
    auto observe_record = [&](unsigned node_id, bool entering_node) -> result<wi::walk_control> {
        if (entering_node) {
            ++visit_counts[node_id];
        }
        return wi::walk_control::next;
    };
    auto const first_result = cursor_view.step(73, 50, child_at, observe_record);
    auto const* pending = cursor_view.pending_parent();
    BOOST_TEST(first_result == wi::walk_state::waiting && pending != nullptr && *pending == 1);
    received_data = true;
    BOOST_TEST(cursor_view.resume(73, 1, 0));
    BOOST_TEST(cursor_view.step(73, 50, child_at, observe_record) == wi::walk_state::complete);
    BOOST_TEST((visit_counts == std::array<unsigned, 3>{1, 2, 2}));
}

// Ordered logical rows retain their identity across projection and truncation.
void ordered_rows() {
    std::array<wi::dense_slot<int>, 15> slots{};
    auto bound_tree = wi::dense_tree<int>::bind(7, slots);
    if (!BOOST_TEST(bound_tree)) {
        return;
    }
    auto const& const_tree = *bound_tree;
    auto rows = const_tree.levels() | std::views::filter([](auto row) { return row.size() > 1; }) |
                std::views::transform([](auto row) { return row.front(); }) | std::views::take(2);
    BOOST_TEST(std::ranges::equal(rows, std::array<unsigned, 2>{3, 1}));
    wi::perfect_tree const geometry(8);
    BOOST_TEST(geometry.lca(0, 14) == geometry.root());
    BOOST_TEST(geometry.distance(0, 14) == 6);
    BOOST_TEST(geometry.distance(0, 2) == 2);
    BOOST_TEST(!geometry.parent(geometry.root()));
    BOOST_TEST(geometry.path_steps(geometry.root()).empty());
    BOOST_TEST_EQ(geometry.path_steps(3).size(), 1u);
    BOOST_TEST_EQ(geometry.path_steps(14).size(), 3u);
    static_assert(!std::ranges::range<wi::depth_first_cursor<unsigned>>);
}

// A projected prvalue carries a live reference to the original position.
void proxy_records() {
    struct proxy {
        unsigned const& value;

        // The proxy must convert implicitly when ranges::copy writes a value.
        explicit(false) operator unsigned() const noexcept { return value; }
    };

    std::array<unsigned, 4> records{9, 3, 7, 1};
    auto values =
        records | std::views::transform([](unsigned const& record) { return proxy{record}; });
    std::array<unsigned, 4> copied{};
    BOOST_TEST(std::ranges::copy(values, copied.begin()).out == copied.end());
    BOOST_TEST(std::ranges::equal(values, copied));
    auto const found = std::ranges::find_if(values, [](proxy item) { return item.value == 7; });
    if (BOOST_TEST(found != values.end())) {
        BOOST_TEST(&(*found).value == &records[2]);
    }
    unsigned count = 0;
    std::ranges::for_each(values, [&](proxy item) { count += item.value; });
    BOOST_TEST_EQ(count, 20u);
}

void run_tests() {
    ordered_rows();
    proxy_records();
    indexed_shapes(0x13ce);
    pending_records();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
