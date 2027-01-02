// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <iterator>
#include <limits>
#include <ranges>
#include <webcpp/intrusive/geometry.hpp>
namespace wi = webcpp::intrusive;
constexpr wi::perfect_tree full_tree(std::size_t{1}
                                     << (std::numeric_limits<std::size_t>::digits - 1U));
static_assert(full_tree.size() == std::numeric_limits<std::size_t>::max());
static_assert(!full_tree.parent(full_tree.root()));
static_assert(!wi::perfect_tree(3).valid());
static_assert(!wi::perfect_tree(0).valid());
static_assert(wi::perfect_tree(8).leaf(7) == 14);

static_assert(full_tree.lca(0, full_tree.size() - 1) == full_tree.root());
static_assert(full_tree.lca(full_tree.root(), 0) == full_tree.root());
static_assert(!full_tree.lca(full_tree.size(), 0));

namespace {
void projection_iterators() {
    // Both views own the geometry they need. Only the position sequence is borrowed.
    auto const nodes = wi::perfect_tree(4).nodes();
    auto const path = wi::perfect_tree(8).path_steps(0);
    static_assert(std::ranges::random_access_range<decltype(nodes)>);
    static_assert(std::ranges::borrowed_range<decltype(nodes)>);
    static_assert(std::ranges::random_access_range<decltype(path)>);
    static_assert(!std::ranges::borrowed_range<decltype(path)>);
    auto position = nodes.begin();
    auto const origin = position;
    auto const prior_node = position++;
    BOOST_TEST(*prior_node == 0 && *position == 1 && *origin == 0);
    auto const next_node = position--;
    BOOST_TEST(*next_node == 1 && position == origin);
    BOOST_TEST(nodes.end() - nodes.begin() == 7);
    BOOST_TEST(*(2 + origin) == origin[2]);
    BOOST_TEST((position += 6) == nodes.end() - 1);
    BOOST_TEST(*position == 6 && position > origin);
    BOOST_TEST((position -= 6) == origin);
    BOOST_TEST(*std::ranges::rbegin(nodes) == 6);
    auto steps = path.begin();
    auto const copy = steps;
    wi::path_step const first{.parent = 1, .sibling = 2};
    wi::path_step const middle{.parent = 3, .sibling = 5};
    wi::path_step const root{.parent = 7, .sibling = 11};
    auto const prior_step = steps++;
    BOOST_TEST(*prior_step == first && *copy == first && *steps == middle);
    auto const next_step = steps--;
    BOOST_TEST(*next_step == middle && steps == copy);
    BOOST_TEST(*(steps + 2) == root && path[2] == root);
    BOOST_TEST(std::ranges::equal(path | std::views::reverse, std::array{root, middle, first}));
    BOOST_TEST((first != wi::path_step{1, 4}));
    BOOST_TEST((first != wi::path_step{3, 2}));
}

void boundaries() {
    wi::perfect_tree const invalid(3);
    BOOST_TEST(!invalid.valid() && invalid.size() == 0 && invalid.leaf_count() == 0);
    BOOST_TEST(invalid.nodes().empty() && invalid.root() == invalid.size());
    BOOST_TEST(!invalid.leaf(0) && !invalid.contains(0) && !invalid.depth(0));
    BOOST_TEST(!invalid.parent(0) && !invalid.sibling(0) && !invalid.children(0));
    BOOST_TEST(!invalid.distance(0, 0));
    auto const last = full_tree.size() - 1;
    BOOST_TEST(full_tree.leaf(full_tree.leaf_count() - 1) == last);
    BOOST_TEST(!full_tree.parent(full_tree.root()) && !full_tree.sibling(full_tree.root()));
    BOOST_TEST(!full_tree.distance(last, full_tree.size()));
    BOOST_TEST(!full_tree.distance(full_tree.size(), last));
    BOOST_TEST(full_tree.distance(0, last) == 2 * (std::numeric_limits<std::size_t>::digits - 1));
    BOOST_TEST(full_tree.path_steps(last).size() == std::numeric_limits<std::size_t>::digits - 1);
}

// Verify the symmetric domain and both inverse directions for every small shape.
constexpr bool child_contract() {
    for (std::size_t leaves = 1; leaves <= 64; leaves *= 2) {
        wi::perfect_tree const shape(leaves);
        for (std::size_t i = 0; i <= shape.size(); ++i) {
            auto const pair = shape.children(i);
            if (pair.has_value() != (shape.contains(i) && i % 2 != 0)) {
                return false;
            }
            if (!pair) {
                if (shape.left(i) || shape.right(i)) {
                    return false;
                }
            } else if (shape.parent(pair->left) != i || shape.parent(pair->right) != i ||
                       shape.sibling(pair->left) != pair->right ||
                       shape.sibling(pair->right) != pair->left) {
                return false;
            }
        }
    }
    return true;
}

static_assert(child_contract());

void check_distance(wi::perfect_tree const& tree, std::size_t first, std::size_t last,
                    std::size_t middle) {
    auto const first_depth = tree.depth(first);
    auto const last_depth = tree.depth(last);
    auto const ancestor_depth = tree.depth(middle);
    if (!first_depth || !last_depth || !ancestor_depth) {
        BOOST_ERROR("Every node in a valid pair and its common ancestor must have a depth");
        return;
    }
    auto const length = *first_depth + *last_depth - (2 * *ancestor_depth);
    BOOST_TEST(tree.distance(first, last) == length);
}

void all_pairs() {
    for (std::size_t leaves = 1; leaves <= 32; leaves *= 2) {
        wi::perfect_tree const tree(leaves);
        for (auto const first : tree.nodes()) {
            for (auto const last : tree.nodes()) {
                std::size_t low = 0;
                auto high = tree.size();
                auto middle = high / 2;
                while (middle < std::min(first, last) || middle > std::max(first, last)) {
                    if (middle < std::min(first, last)) {
                        low = middle + 1;
                    } else {
                        high = middle;
                    }
                    middle = low + ((high - low) / 2);
                }
                BOOST_TEST(tree.lca(first, last) == middle);
                check_distance(tree, first, last, middle);
            }
        }
    }
}

void check_path(wi::perfect_tree const& tree_shape, std::size_t node_index) {
    if (node_index % 2 == 0) {
        BOOST_TEST(tree_shape.leaf(node_index / 2) == node_index);
    }
    auto current = node_index;
    auto const steps = tree_shape.path_steps(node_index);
    BOOST_TEST(tree_shape.depth(node_index) == steps.size());
    for (auto const step : steps) {
        BOOST_TEST(tree_shape.parent(current) == step.parent);
        BOOST_TEST(tree_shape.sibling(current) == step.sibling);
        current = step.parent;
    }
    BOOST_TEST(current == tree_shape.root());
}

void check_children(wi::perfect_tree const& tree_shape, std::size_t node_index) {
    auto const left_index = tree_shape.left(node_index);
    auto const right_index = tree_shape.right(node_index);
    auto const children = tree_shape.children(node_index);
    BOOST_TEST(children.has_value() == (node_index % 2 == 1));
    if (children) {
        BOOST_TEST(left_index == children->left);
        BOOST_TEST(right_index == children->right);
    }
    if (node_index % 2 != 0) {
        BOOST_TEST(left_index && right_index && *left_index < node_index &&
                   node_index < *right_index);
        if (!left_index || !right_index) {
            return;
        }
        BOOST_TEST(tree_shape.parent(*left_index) == node_index);
        BOOST_TEST(tree_shape.sibling(*right_index) == left_index);
        BOOST_TEST(tree_shape.lca(*left_index, *right_index) == node_index);
        BOOST_TEST(tree_shape.distance(*left_index, *right_index) == 2);
    } else {
        BOOST_TEST(!left_index && !right_index);
    }
}

void every_position() {
    static_assert(!full_tree.children(full_tree.size()));
    static_assert(full_tree.children(full_tree.root())->left == full_tree.root() / 2);
    static_assert(!wi::perfect_tree(3).children(1));
    for (std::size_t leaf_count = 1; leaf_count <= 1024; leaf_count *= 2) {
        wi::perfect_tree const tree_shape(leaf_count);
        BOOST_TEST(tree_shape.valid() && tree_shape.leaf_count() == leaf_count);
        BOOST_TEST_EQ(tree_shape.root(), leaf_count - 1);
        BOOST_TEST(!tree_shape.contains(tree_shape.size()));
        BOOST_TEST(!tree_shape.leaf(leaf_count));
        for (auto const node_index : tree_shape.nodes()) {
            check_path(tree_shape, node_index);
            check_children(tree_shape, node_index);
        }
    }
}

}  // namespace

int main() {
    boundaries();
    projection_iterators();
    all_pairs();
    every_position();
    auto const path_view = wi::perfect_tree(8).path_steps(0);
    static_assert(std::ranges::forward_range<decltype(path_view)>);
    constexpr std::array expected_steps{
        wi::path_step{.parent = 1, .sibling = 2},
        wi::path_step{.parent = 7, .sibling = 11},
    };
    BOOST_TEST(std::ranges::equal(
        path_view | std::views::filter([](auto path_value) { return path_value.sibling != 5; }),
        expected_steps));
    BOOST_TEST(wi::perfect_tree(1).path_steps(0).empty());
    BOOST_TEST(wi::perfect_tree(1).path_steps(5).empty());
    BOOST_TEST(!wi::perfect_tree(8).lca(0, 15));
    return boost::report_errors();
}
