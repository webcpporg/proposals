// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::tree-config[]
#include <webcpp/intrusive/tree.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <ranges>
#include <type_traits>

namespace wi = webcpp::intrusive;

using stream = wi::basic_incremental_tree<unsigned>;
using table = wi::basic_dense_tree<unsigned>;
using history = wi::basic_mmr<unsigned>;
using configured =
    wi::basic_tree<unsigned, wi::topology<wi::binary_topology>, wi::materialization<wi::all_nodes>,
                   wi::node_layout<wi::inorder_layout>, wi::storage<wi::dense_aos<unsigned>>>;
static_assert(std::same_as<configured, table>);
static_assert(wi::trees::appendable<stream> && !wi::trees::materialized<stream>);
static_assert(wi::trees::updatable<table> && !wi::trees::appendable<table>);
static_assert(wi::trees::appendable<history> && wi::trees::materialized<history>);
// end::tree-config[]

// tag::tree-elements[]
static_assert(std::same_as<table::value_type, std::ranges::range_value_t<table>>);
static_assert(std::same_as<table::value_type, std::size_t>);
static_assert(std::same_as<table::stored_type, unsigned>);
static_assert(std::same_as<table::reference, std::size_t>);
static_assert(std::same_as<stream::reference, unsigned const&>);
static_assert(std::same_as<history::reference, unsigned const&>);
// end::tree-elements[]

namespace {
// tag::tree-columns[]
bool edit_columns() {
    using order = wi::node_layout<wi::heap_layout>;
    using columns = wi::storage<wi::dense_soa<unsigned>>;
    using editor = wi::basic_dense_tree<unsigned, order, columns>;
    using choice = wi::make_tree<unsigned, columns, wi::materialization<wi::all_nodes>, order>;
    static_assert(std::same_as<editor, choice::type>);
    using selected = choice::traits_type;
    static_assert(std::same_as<selected::store_type, wi::dense_soa<unsigned>>);
    static_assert(selected::layout_operations::index_of(wi::perfect_tree(4), 3) == 0);

    std::array<std::optional<unsigned>, 7> values{};
    std::array<bool, 7> dirty{};
    auto tree = editor::bind(4, {.values = values, .dirty_flags = dirty});
    if (!tree) {
        return false;
    }
    for (unsigned ordinal = 0; ordinal < 4; ++ordinal) {
        if (!tree->update_leaf(ordinal, ordinal + 1)) {
            return false;
        }
    }

    unsigned calls = 0;
    auto add = [&](std::size_t, unsigned left, unsigned right) -> boost::system::result<unsigned> {
        ++calls;
        return left + right;
    };
    if (!tree->recompute_dirty(add) || (tree->root() == nullptr) || *tree->root() != 10) {
        return false;
    }
    calls = 0;
    if (!tree->update_leaf(1, 20) || (tree->root() != nullptr) || !tree->recompute_dirty(add)) {
        return false;
    }
    if ((tree->root() == nullptr) || *tree->root() != 28 || calls != 2) {
        return false;
    }
    std::printf("position 3, slot 0, sum %u, %u parents refreshed\n", *tree->root(), calls);
    return true;
}

// end::tree-columns[]

// tag::tree-key[]
bool edit_key() {
    auto const empty = [](std::size_t) -> boost::system::result<unsigned> { return 0u; };
    auto const add = [](std::size_t, unsigned left,
                        unsigned right) -> boost::system::result<unsigned> { return left + right; };
    using index = wi::basic_sparse_tree<unsigned, wi::sparse_depth<3>,
                                        wi::sparse_empty<std::remove_cv_t<decltype(empty)>>,
                                        wi::sparse_parent<std::remove_cv_t<decltype(add)>>>;
    std::array<wi::sparse_slot<unsigned>, 5> records{};
    wi::sparse_aos<unsigned> arena(records);
    index tree(arena, empty, add);
    std::array<index::frame_type, index::workspace_size> path{};
    if (!tree.status() || !tree.insert_or_assign({0}, 2u, path) ||
        !tree.insert_or_assign({4}, 5u, path)) {
        return false;
    }
    auto total = tree.root();
    if (!total || *total != 7 || tree.size() != 5) {
        return false;
    }
    std::printf("%zu keys, %zu occupied prefixes, sum %u\n", tree.leaf_count(), tree.size(),
                *total);
    return true;
}

// end::tree-key[]

// tag::tree-run[]
int run_example() {
    constexpr std::array<unsigned, 13> inputs{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};
    stream::storage_for<wi::required_levels(inputs.size())> levels{};
    constexpr auto n = inputs.size();
    constexpr auto leaves = std::bit_ceil(n);
    constexpr auto parents = n - static_cast<std::size_t>(std::popcount(n));
    std::array<wi::dense_slot<unsigned>, leaves + (leaves - 1)> records{};
    std::array<std::optional<unsigned>, n + parents> log{};
    stream peaks(levels);
    auto dense = table::bind(inputs.size(), records);
    history mountains(log);

    // Addition lets us check the example by hand. The position is unused.
    auto add = [](auto, unsigned left, unsigned right) -> boost::system::result<unsigned> {
        return left + right;
    };
    if (!dense || !peaks.append_range(inputs, add) || !mountains.append_range(inputs, add)) {
        return 1;
    }
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        if (!dense->update_leaf(i, inputs[i])) {
            return 2;
        }
    }
    for (auto i = inputs.size(); i < dense->shape().leaf_count(); ++i) {
        if (!dense->set_padding(i, 0)) {
            return 3;
        }
    }
    if (!dense->recompute_dirty(add) || (dense->root() == nullptr)) {
        return 4;
    }
    if (!std::ranges::equal(peaks, mountains.roots())) {
        return 5;
    }

    std::printf("%zu leaves, %zu peaks, %zu dense positions, %zu history entries\n",
                peaks.leaf_count(), peaks.size(), dense->size(), mountains.size());
    for (auto const& peak : peaks) {
        std::printf("%u ", peak);
    }
    std::printf("sum to %u\n", *dense->root());
    return edit_columns() && edit_key() ? 0 : 6;
}

// end::tree-run[]
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 7;
    }
#else
    return run_example();
#endif
}
