// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/tree.hpp>

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <ranges>

namespace wi = webcpp::intrusive;
using boost::system::result;

namespace {
struct reduce {
    using value_type = unsigned;

    result<unsigned> parent(std::size_t, unsigned left, unsigned right) const {
        return left + right;
    }

    result<unsigned> unpaired(std::size_t, unsigned value) const { return value; }

    result<unsigned> empty_root() const { return 0u; }
};

struct empty {
    result<unsigned> operator()(std::size_t) const { return 0u; }
};

struct parent {
    result<unsigned> operator()(std::uint64_t, unsigned left, unsigned right) const {
        return left + right;
    }
};

using stream = wi::basic_incremental_tree<unsigned, wi::reduction<reduce>>;
using editor = wi::basic_dense_tree<unsigned>;
using log_tree = wi::basic_mmr<unsigned>;
using rows = wi::sparse_aos<unsigned, std::uint16_t>;
using trie = wi::basic_sparse_tree<unsigned, wi::sparse_empty<empty>, wi::sparse_parent<parent>,
                                   wi::storage<rows>>;
using keyed = wi::tree_traits<trie>;
static_assert(std::same_as<keyed::topology_type, wi::binary_trie>);
static_assert(std::same_as<keyed::materialization_type, wi::occupied_paths>);
static_assert(std::same_as<keyed::storage_type, rows>);
static_assert(std::same_as<keyed::growth_type, wi::keyed_growth>);
static_assert(std::same_as<keyed::reduction_type, parent>);
static_assert(std::same_as<wi::tree_traits<editor>::storage_type, wi::indexed_storage>);
static_assert(std::same_as<wi::tree_traits<log_tree>::storage_type, wi::postorder_storage>);
static_assert(std::same_as<wi::tree_traits<stream>::count_type, std::size_t>);
static_assert(std::same_as<wi::tree_traits<wi::basic_tree<unsigned>>::reduction_type, void>);

template <class Tree>
void write_row(char const* name) {
    using traits = wi::tree_traits<Tree>;
    static_assert(std::same_as<typename traits::value_type, std::ranges::range_value_t<Tree>>);
    static_assert(std::same_as<typename traits::stored_type, unsigned>);
    static_assert(traits::supports_traversal && std::ranges::bidirectional_range<Tree const>);
    static_assert(requires(Tree& tree) {
        tree.clear();
        tree.cbegin();
        tree.cend();
        tree.rbegin();
        tree.rend();
    });
    std::printf("%s %d %d %d %d %d\n", name, traits::supports_append, traits::retains_nodes,
                traits::supports_update, traits::supports_keys, traits::has_single_root);
}

struct record {
    unsigned value;
};

// Call the operations through their descriptor, separately from the container guards.
void dense_boundaries() {
    using choices = wi::tree_traits<editor>;
    wi::perfect_tree const shape(1);
    BOOST_TEST(!choices::traversal_operations::contains(shape, 1, 1));
    std::array<wi::dense_slot<unsigned>, 1> records{};
    auto table = wi::dense_aos<unsigned>{records};
    unsigned reads = 0;
    auto access = [&](std::size_t position) {
        ++reads;
        return choices::storage_operations::slot(table, position);
    };
    auto invalid = choices::growth_operations::assign(shape, access, 1, 99u);
    BOOST_TEST(invalid.error() == wi::error::invalid_parameters);
    BOOST_TEST(reads == 0 && !records.front().value);

    // A stale leaf cannot be repaired by calling a parent on absent children.
    records.front().dirty = true;
    unsigned calls = 0;
    auto unexpected = [&](std::size_t, unsigned, unsigned) -> result<unsigned> {
        ++calls;
        return 99u;
    };
    auto refresh = choices::reduction_operations::recompute_dirty(shape, access, unexpected);
    BOOST_TEST(refresh.error() == wi::error::missing_node);
    BOOST_TEST(calls == 0 && records.front().dirty && !records.front().value);
}

void rejected_arenas() {
    using columns = wi::sparse_soa<unsigned, std::uint16_t>;
    using split_tree = wi::basic_sparse_tree<unsigned, wi::sparse_empty<empty>,
                                             wi::sparse_parent<parent>, wi::storage<columns>>;
    std::array<std::optional<unsigned>, 2> values{};
    std::array<std::array<std::uint16_t, 2>, 1> links{};
    columns uneven(values, links);
    split_tree invalid(uneven, empty{}, parent{});
    BOOST_TEST(invalid.status().error() == wi::error::invalid_parameters);
    BOOST_TEST(!values[0] && !values[1]);

    std::array<wi::sparse_slot<unsigned, std::uint16_t>, 2> records{};
    rows arena(records);
    records.back().value = 37;
    trie occupied(arena, empty{}, parent{});
    BOOST_TEST(occupied.status().error() == wi::error::invalid_state);
    BOOST_TEST(records.back().value == 37);
    records.back().value.reset();
    trie recovered(arena, empty{}, parent{});
    BOOST_TEST(recovered.status().has_value());
}

void run() {
    using heap = wi::basic_dense_tree<unsigned, wi::storage<wi::heap_storage>>;
    std::array<wi::dense_slot<unsigned>, 3> records{};
    records[0].value = 17;
    BOOST_TEST(heap::bind(2, records, wi::layout::inorder).error() ==
               wi::error::invalid_parameters);
    BOOST_TEST(records[0].value == 17);

    std::array<std::optional<unsigned>, 4> slots{};
    log_tree history(slots);
    constexpr std::array inputs{record{1}, record{2}, record{3}, record{4}};
    auto first = std::counted_iterator(inputs.begin(), 4);
    auto status = wi::append_range(history, first, std::default_sentinel, parent{}, &record::value);
    BOOST_TEST(status.error() == wi::error::insufficient_capacity);
    if (!BOOST_TEST(history.size() == 4 && history.leaf_count() == 3))
        return;
    auto start = history.cbegin();
    BOOST_TEST(history.cend() - start == 4);
    BOOST_TEST(start[0] == 1 && start[1] == 2 && start[2] == 3 && start[3] == 3);
    auto peaks = history.roots();
    BOOST_TEST(std::ranges::distance(peaks) == 2);
    BOOST_TEST(&*peaks.begin() == &start[2]);
}
}  // namespace

int main() {
    dense_boundaries();
    rejected_arenas();
    run();
    write_row<stream>("basic_incremental_tree");
    write_row<editor>("basic_dense_tree");
    write_row<log_tree>("basic_mmr");
    write_row<trie>("basic_sparse_tree");
    return boost::report_errors();
}
