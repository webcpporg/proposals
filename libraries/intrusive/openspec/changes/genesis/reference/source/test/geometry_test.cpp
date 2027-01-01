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
#include <limits>
#include <ranges>
#include <webcpp/intrusive/geometry.hpp>
namespace wi = webcpp::intrusive;
constexpr wi::perfect_tree full_tree(std::size_t{1}
                                     << (std::numeric_limits<std::size_t>::digits - 1));
static_assert(full_tree.size() == std::numeric_limits<std::size_t>::max());
static_assert(!full_tree.parent(full_tree.root()));
static_assert(!wi::perfect_tree(3).valid());
static_assert(!wi::perfect_tree(0).valid());
static_assert(wi::perfect_tree(8).leaf(7) == 14);

int main() {
    for (std::size_t leaf_count = 1; leaf_count <= 1024; leaf_count *= 2) {
        wi::perfect_tree tree_shape(leaf_count);
        BOOST_TEST_EQ(tree_shape.root(), leaf_count - 1);
        BOOST_TEST(!tree_shape.contains(tree_shape.size()));
        BOOST_TEST(!tree_shape.leaf(leaf_count));
        for (auto node_index : tree_shape.nodes()) {
            auto left_index = tree_shape.left(node_index),
                 right_index = tree_shape.right(node_index);
            if (node_index % 2) {
                BOOST_TEST(left_index && right_index && *left_index < node_index &&
                           node_index < *right_index);
                if (!left_index || !right_index)
                    return 1;
                BOOST_TEST(tree_shape.parent(*left_index) == node_index);
                BOOST_TEST(tree_shape.sibling(*right_index) == left_index);
                BOOST_TEST(tree_shape.lca(*left_index, *right_index) == node_index);
                BOOST_TEST(tree_shape.distance(*left_index, *right_index) == 2);
            } else
                BOOST_TEST(!left_index && !right_index);
        }
    }
    auto path_view = wi::perfect_tree(8).path_steps(0);
    static_assert(std::ranges::forward_range<decltype(path_view)>);
    std::array<wi::path_step, 2> expected_steps{{{1, 2}, {7, 11}}};
    BOOST_TEST(std::ranges::equal(
        path_view | std::views::filter([](auto path_value) { return path_value.sibling != 5; }),
        expected_steps));
    BOOST_TEST(wi::perfect_tree(1).path_steps(0).empty());
    BOOST_TEST(wi::perfect_tree(1).path_steps(5).empty());
    BOOST_TEST(!wi::perfect_tree(8).lca(0, 15));
    return boost::report_errors();
}
