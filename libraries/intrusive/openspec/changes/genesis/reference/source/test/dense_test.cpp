// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <limits>
#include <ranges>
#include <span>
#include <type_traits>
#include <vector>
#include <webcpp/intrusive/dense.hpp>
namespace wi = webcpp::intrusive;
using boost::system::result;

struct commitment {
    unsigned code;

    explicit commitment(unsigned input_value) : code(input_value) {}

    bool operator==(commitment const&) const = default;
};

static_assert(!std::is_assignable_v<wi::dense_view<commitment>&, wi::dense_view<commitment>>);
static_assert(std::is_copy_constructible_v<wi::dense_view<commitment>>);

template <class Sink>
concept dense_sink =
    requires(wi::dense_view<unsigned> snapshot, Sink sink) { wi::diff(snapshot, snapshot, sink); };
static_assert(dense_sink<result<void> (*)(std::size_t, unsigned)>);
static_assert(!dense_sink<void (*)(std::size_t, unsigned)>);

int main() {
    using slot = wi::dense_slot<commitment>;
    std::array<slot, 7> heap_data{}, ordered_data{};
    auto source_tree = wi::dense_tree<commitment>::bind(3, heap_data, wi::layout::heap, 42);
    auto target_tree = wi::dense_tree<commitment>::bind(3, ordered_data, wi::layout::inorder, 42);
    if (!BOOST_TEST(source_tree && target_tree))
        return 1;
    BOOST_TEST(!wi::dense_tree<commitment>::bind(5, heap_data));
    BOOST_TEST(
        !wi::dense_tree<commitment>::bind(std::numeric_limits<std::size_t>::max(), heap_data));
    BOOST_TEST(!source_tree->root());
    BOOST_TEST(source_tree->shape().contains(6) && !source_tree->contains(6));
    BOOST_TEST_EQ(source_tree->size(), 6u);
    BOOST_TEST_EQ(source_tree->capacity(), 7u);
    BOOST_TEST(!source_tree->update_leaf(3, commitment(4)));
    BOOST_TEST(!source_tree->set_padding(1, commitment(4)));
    unsigned hash_calls = 0;
    bool fail_root = false;
    auto combine_pair = [&](std::size_t position_id, commitment const& left_value,
                            commitment const& right_value) -> result<commitment> {
        ++hash_calls;
        if (fail_root && position_id == 3)
            return wi::error::conflict;
        return commitment(left_value.code * 31 + right_value.code);
    };
    for (auto* tree_ptr : {&*source_tree, &*target_tree}) {
        for (unsigned leaf_id = 0; leaf_id < 3; ++leaf_id)
            BOOST_TEST(tree_ptr->update_leaf(leaf_id, commitment(leaf_id + 1)));
        BOOST_TEST(!tree_ptr->recompute_dirty(combine_pair));
        BOOST_TEST(tree_ptr->set_padding(3, commitment(0)));
        BOOST_TEST(tree_ptr->recompute_dirty(combine_pair));
        BOOST_TEST(tree_ptr->validate_hashes(combine_pair).value());
        BOOST_TEST_EQ(tree_ptr->root()->code, 1116u);
        for (auto node_id : tree_ptr->shape().nodes())
            BOOST_TEST(tree_ptr->position_of(*tree_ptr->index_of(node_id)) == node_id);
        BOOST_TEST(!tree_ptr->index_of(7) && !tree_ptr->position_of(7));
    }
    BOOST_TEST(std::ranges::equal(source_tree->levels() | std::views::transform([](auto row_range) {
                                      return std::ranges::distance(row_range);
                                  }),
                                  std::array<int, 3>{1, 2, 3}));
    BOOST_TEST(std::ranges::equal(source_tree->leaves(), std::array<int, 3>{0, 2, 4}));
    auto before_view = source_tree->view();
    auto after_view = target_tree->view();
    static_assert(std::is_same_v<decltype(before_view.find(0)), commitment const*>);
    auto ignore_leaf = [](std::size_t, commitment const&) -> result<void> { return {}; };
    auto visited_count = wi::diff(before_view, after_view, ignore_leaf);
    BOOST_TEST(visited_count && *visited_count == 1);
    BOOST_TEST(target_tree->update_leaf(1, commitment(6)));
    BOOST_TEST(target_tree->update_leaf(0, commitment(5)));
    BOOST_TEST(!target_tree->root());
    hash_calls = 0;
    fail_root = true;
    auto failed_result = target_tree->recompute_dirty(combine_pair);
    BOOST_TEST(!failed_result && failed_result.error() == wi::error::conflict);
    BOOST_TEST(!target_tree->root());
    BOOST_TEST_EQ(hash_calls, 2u);
    fail_root = false;
    BOOST_TEST(target_tree->recompute_dirty(combine_pair));
    BOOST_TEST_EQ(hash_calls, 3u);
    BOOST_TEST(target_tree->recompute_dirty(combine_pair));
    BOOST_TEST_EQ(hash_calls, 3u);
    std::vector<std::size_t> changed_ids;
    auto change_result =
        wi::diff(before_view, after_view,
                 [&](std::size_t leaf_id, commitment const& leaf_value) -> result<void> {
                     changed_ids.push_back(leaf_id);
                     return source_tree->update_leaf(leaf_id, leaf_value);
                 });
    BOOST_TEST(change_result && *change_result == 5);
    BOOST_TEST(std::ranges::equal(changed_ids, std::array<int, 2>{0, 1}));
    BOOST_TEST(source_tree->recompute_dirty(combine_pair));
    BOOST_TEST(*source_tree->root() == *target_tree->root());
    ordered_data[3].value.emplace(42);
    auto checked_result = target_tree->validate_hashes(combine_pair);
    BOOST_TEST(checked_result && !*checked_result);
    return boost::report_errors();
}
