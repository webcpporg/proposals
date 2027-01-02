// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/dense.hpp>

#include "support/iterator_laws.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <vector>
#include "support/checked_main.hpp"

namespace {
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

// Logical positions survive clearing. Padding participates in reduction only.
void position_ranges(wi::layout order) {
    using webcpp::test::check_iterator_laws;
    std::array<wi::dense_slot<unsigned>, 7> slots{};
    auto writer = wi::dense_tree<unsigned>::bind(3, slots, order, 19);
    if (!BOOST_TEST(writer)) {
        return;
    }
    auto const view = writer->view();
    constexpr std::array ids{0u, 1u, 2u, 3u, 4u, 5u};
    BOOST_TEST(!view.empty() && view.domain() == 19 && view.leaf_count() == 3);
    BOOST_TEST(view.cbegin() == view.begin() && view.cend() == view.end());
    BOOST_TEST(std::ranges::equal(view, ids));
    BOOST_TEST(std::ranges::equal(std::ranges::subrange(view.rbegin(), view.rend()),
                                  ids | std::views::reverse));
    BOOST_TEST(std::ranges::equal(view.roots(), std::array{3u}));
    BOOST_TEST(std::ranges::equal(view.nodes(), ids));
    check_iterator_laws(*writer);
    check_iterator_laws(view);
    check_iterator_laws(view.roots());
    check_iterator_laws(view.nodes());
    check_iterator_laws(view.leaves());
    check_iterator_laws(view.levels());
    for (auto row : view.levels()) {
        check_iterator_laws(row);
    }
    check_iterator_laws(view.dirty_nodes());
    BOOST_TEST(std::ranges::empty(view.dirty_nodes()));
    BOOST_TEST(writer->update_leaf(2, 8u));
    BOOST_TEST(std::ranges::equal(view.dirty_nodes(), std::array{3u, 5u}));
    check_iterator_laws(view.dirty_nodes());
    BOOST_TEST(view.find(4) && *view.find(4) == 8u);
    writer->clear();
    BOOST_TEST(!view.find(4) && std::ranges::empty(view.dirty_nodes()));
    BOOST_TEST(std::ranges::equal(view, ids));
}

// G16. The writer releases its exclusive binding before the caller edits the table.
void external_table() {
    using store = wi::dense_soa<unsigned>;
    using tree = wi::dense_tree<unsigned, wi::inorder_layout, store>;
    std::array<std::optional<unsigned>, 3> values{};
    std::array<bool, 3> flags{};
    std::optional<wi::dense_view<unsigned, wi::inorder_layout, store>> reader;
    unsigned calls = 0;
    auto const sum = [&](std::size_t, unsigned left, unsigned right) -> result<unsigned> {
        ++calls;
        return left + right;
    };
    {
        auto writer = tree::bind(2, store{.values = values, .dirty_flags = flags});
        if (!BOOST_TEST(writer && writer->update_leaf(0, 1u) && writer->update_leaf(1, 2u) &&
                        writer->recompute_dirty(sum))) {
            return;
        }
        reader.emplace(writer->view());
    }
    BOOST_TEST(reader->validate_hashes(sum) == true);
    calls = 0;
    values[2].reset();
    auto const missing = reader->validate_hashes(sum);
    BOOST_TEST(!missing && missing.error() == wi::error::missing_node);
    BOOST_TEST_EQ(calls, 0u);
    values[2].emplace(2u);
    BOOST_TEST(reader->validate_hashes(sum) == true);
    BOOST_TEST_EQ(calls, 1u);
}

// Rebuild only affected paths, retaining completed siblings when a later callback fails.
void reduction_order() {
    using reduction = wi::trees::reduction_traits<wi::inorder_layout>;
    using access = wi::trees::storage_traits<wi::dense_aos<unsigned>>;
    constexpr wi::perfect_tree shape(4);
    std::array<wi::dense_slot<unsigned>, 7> records{};
    records[0].value = 1;
    records[2].value = 2;
    records[4].value = 3;
    records[6].value = 4;
    records[1].dirty = records[3].dirty = records[5].dirty = true;
    std::vector<std::size_t> reads;
    std::vector<std::size_t> calls;
    auto const lookup = [&](std::size_t position) {
        reads.push_back(position);
        return access::slot({.records = records}, position);
    };
    bool fail_right = true;
    auto const combine = [&](std::size_t position, unsigned left,
                             unsigned right) -> result<unsigned> {
        calls.push_back(position);
        if (position == 5 && fail_right) {
            return wi::error::conflict;
        }
        return (left * 10u) + right;
    };

    auto const failed = reduction::recompute_dirty(shape, lookup, combine);
    BOOST_TEST(failed.error() == wi::error::conflict);
    BOOST_TEST(std::ranges::equal(reads, std::array{3u, 1u, 0u, 2u, 5u, 4u, 6u}));
    BOOST_TEST(std::ranges::equal(calls, std::array{1u, 5u}));
    BOOST_TEST(records[1].value == 12 && !records[1].dirty);
    BOOST_TEST(records[3].dirty && records[5].dirty && !records[3].value && !records[5].value);

    reads.clear();
    calls.clear();
    fail_right = false;
    BOOST_TEST(reduction::recompute_dirty(shape, lookup, combine));
    BOOST_TEST(std::ranges::equal(reads, std::array{3u, 1u, 5u, 4u, 6u}));
    BOOST_TEST(std::ranges::equal(calls, std::array{5u, 3u}));
    BOOST_TEST(records[3].value == 154 && !records[3].dirty);
    reads.clear();
    calls.clear();
    BOOST_TEST(reduction::recompute_dirty(shape, lookup, combine));
    BOOST_TEST(std::ranges::equal(reads, std::array{3u}));
    BOOST_TEST(calls.empty());
}

// Simulate one dirty path at the largest representable depth. Each clean sibling
// has its own slot. No allocation proportional to the logical extent is needed.
void deepest_path() {
    using reduction = wi::trees::reduction_traits<wi::inorder_layout>;
    using access = wi::trees::storage_traits<wi::dense_aos<unsigned>>;
    constexpr std::size_t width = std::numeric_limits<std::size_t>::digits;
    constexpr wi::perfect_tree shape(std::size_t{1} << (width - 1));
    std::array<wi::dense_slot<unsigned>, (2 * width) - 1> records{};
    for (std::size_t offset = 0; offset < records.size(); ++offset) {
        if (offset > 0 && offset < width) {
            records[offset].dirty = true;
        } else {
            records[offset].value = 1;
        }
    }
    std::size_t reads = 0;
    auto const lookup = [&](std::size_t position) {
        ++reads;
        auto const slot = std::has_single_bit(position + 1)
                              ? static_cast<std::size_t>(std::bit_width(position))
                              : width + static_cast<std::size_t>(std::countr_one(position));
        return access::slot({.records = records}, slot);
    };
    auto const sum = [](std::size_t, unsigned left, unsigned right) -> result<unsigned> {
        return left + right;
    };
    BOOST_TEST(reduction::recompute_dirty(shape, lookup, sum));
    BOOST_TEST_EQ(reads, records.size());
    BOOST_TEST(records[width - 1].value == width);
    records[0].dirty = true;
    BOOST_TEST(reduction::recompute_dirty(wi::perfect_tree(1), lookup, sum).error() ==
               wi::error::missing_node);
}

using materialized = wi::dense_tree<commitment>;

struct combine_count {
    unsigned hash_calls{};
    bool fail_root{};

    result<commitment> operator()(std::size_t position_id, commitment const& left_value,
                                  commitment const& right_value) {
        ++hash_calls;
        if (fail_root && position_id == 3) {
            return wi::error::conflict;
        }
        return commitment((left_value.code * 31) + right_value.code);
    }
};

void initialize(materialized& tree, combine_count& combine_pair) {
    for (unsigned leaf_id = 0; leaf_id < 3; ++leaf_id) {
        BOOST_TEST(tree.update_leaf(leaf_id, commitment(leaf_id + 1)));
    }
    BOOST_TEST(!tree.recompute_dirty(combine_pair));
    BOOST_TEST(tree.set_padding(3, commitment(0)));
    BOOST_TEST(tree.recompute_dirty(combine_pair));
    BOOST_TEST(tree.validate_hashes(combine_pair) == true);
    auto const* root = tree.root();
    BOOST_TEST(root && root->code == 1116u);
    for (auto const node_id : tree.shape().nodes()) {
        auto const index = tree.index_of(node_id);
        BOOST_TEST(index && tree.position_of(*index) == node_id);
    }
    BOOST_TEST(!tree.index_of(7) && !tree.position_of(7));
}

void retry_update(materialized& target_tree, combine_count& combine_pair) {
    BOOST_TEST(target_tree.update_leaf(1, commitment(6)));
    BOOST_TEST(target_tree.update_leaf(0, commitment(5)));
    BOOST_TEST(!target_tree.root());
    combine_pair.hash_calls = 0;
    combine_pair.fail_root = true;
    auto const failed_result = target_tree.recompute_dirty(combine_pair);
    BOOST_TEST(!failed_result && failed_result.error() == wi::error::conflict);
    BOOST_TEST(!target_tree.root());
    BOOST_TEST_EQ(combine_pair.hash_calls, 2u);
    combine_pair.fail_root = false;
    BOOST_TEST(target_tree.recompute_dirty(combine_pair));
    BOOST_TEST_EQ(combine_pair.hash_calls, 3u);
    BOOST_TEST(target_tree.recompute_dirty(combine_pair));
    BOOST_TEST_EQ(combine_pair.hash_calls, 3u);
}

void synchronize(materialized& source_tree, materialized& target_tree,
                 combine_count& combine_pair) {
    BOOST_TEST(std::ranges::equal(source_tree.levels() | std::views::transform([](auto row_range) {
                                      return std::ranges::distance(row_range);
                                  }),
                                  std::array<int, 3>{1, 2, 3}));
    BOOST_TEST(std::ranges::equal(source_tree.leaves(), std::array<int, 3>{0, 2, 4}));
    auto const before_view = source_tree.view();
    auto const after_view = target_tree.view();
    static_assert(std::is_same_v<decltype(before_view.find(0)), commitment const*>);
    auto const ignore_leaf = [](std::size_t, commitment const&) -> result<void> { return {}; };
    auto visited_count = wi::diff(before_view, after_view, ignore_leaf);
    BOOST_TEST(visited_count && *visited_count == 1);
    retry_update(target_tree, combine_pair);
    std::vector<std::size_t> changed_ids;
    auto change_result =
        wi::diff(before_view, after_view,
                 [&](std::size_t leaf_id, commitment const& leaf_value) -> result<void> {
                     changed_ids.push_back(leaf_id);
                     return source_tree.update_leaf(leaf_id, leaf_value);
                 });
    BOOST_TEST(change_result && *change_result == 5);
    BOOST_TEST(std::ranges::equal(changed_ids, std::array<int, 2>{0, 1}));
    BOOST_TEST(source_tree.recompute_dirty(combine_pair));
    auto const* before = source_tree.root();
    auto const* after = target_tree.root();
    BOOST_TEST(before && after && *before == *after);
}
}  // namespace

namespace {
void run_tests() {
    position_ranges(wi::layout::heap);
    position_ranges(wi::layout::inorder);
    external_table();
    reduction_order();
    deepest_path();
    using slot = wi::dense_slot<commitment>;
    std::array<slot, 7> heap_data{};
    std::array<slot, 7> ordered_data{};
    auto source_tree = wi::dense_tree<commitment>::bind(3, heap_data, wi::layout::heap, 42);
    auto target_tree = wi::dense_tree<commitment>::bind(3, ordered_data, wi::layout::inorder, 42);
    if (!BOOST_TEST(source_tree && target_tree)) {
        return;
    }
    BOOST_TEST(!wi::dense_tree<commitment>::bind(5, heap_data));
    BOOST_TEST(
        !wi::dense_tree<commitment>::bind(std::numeric_limits<std::size_t>::max(), heap_data));
    BOOST_TEST(!source_tree->root());
    BOOST_TEST(source_tree->shape().contains(6) && !source_tree->contains(6));
    BOOST_TEST_EQ(source_tree->size(), 6u);
    BOOST_TEST_EQ(source_tree->capacity(), 7u);
    BOOST_TEST(!source_tree->update_leaf(3, commitment(4)));
    BOOST_TEST(!source_tree->set_padding(1, commitment(4)));
    combine_count combine_pair;
    initialize(*source_tree, combine_pair);
    initialize(*target_tree, combine_pair);
    synchronize(*source_tree, *target_tree, combine_pair);
    ordered_data[3].value.emplace(42);
    auto checked_result = target_tree->validate_hashes(combine_pair);
    BOOST_TEST(checked_result && !*checked_result);
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
