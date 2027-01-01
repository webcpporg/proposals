// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// TRE-015. Build these entry points and the checking client in separate translation units.
#include <webcpp/intrusive/tree.hpp>

#include <array>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <type_traits>

namespace wi = webcpp::intrusive;

struct combine {
    boost::system::result<unsigned> operator()(std::uint64_t, unsigned left, unsigned right) const {
        return left + right;
    }
};

struct empty_value {
    boost::system::result<unsigned> operator()(std::size_t) const { return 0u; }
};

using reduced = wi::basic_incremental_tree<unsigned>;
using history = wi::basic_mmr<unsigned>;
using records = wi::basic_dense_tree<unsigned>;
using keyed = wi::basic_sparse_tree<unsigned, wi::sparse_depth<3>, wi::sparse_empty<empty_value>,
                                    wi::sparse_parent<combine>>;
#ifdef WEBCPP_TEST_ORIGINAL
using heap = wi::basic_dense_tree<unsigned, wi::storage<wi::heap_storage>>;
#else
using heap = wi::basic_dense_tree<unsigned, wi::node_layout<wi::heap_layout>,
                                  wi::storage<wi::dense_aos<unsigned>>>;
using columns = wi::storage<wi::dense_soa<unsigned>>;
using split = wi::basic_dense_tree<unsigned, columns>;
using layered = wi::basic_dense_tree<unsigned, columns, wi::node_layout<wi::heap_layout>>;
static_assert(std::is_same_v<heap, wi::basic_dense_tree<unsigned, wi::storage<wi::heap_storage>>>);
#endif

extern "C" {
unsigned const* read_inorder(records const&, std::size_t);
unsigned const* read_heap(heap const&, std::size_t);
#ifndef WEBCPP_TEST_ORIGINAL
unsigned const* read_inorder_columns(split const&, std::size_t);
unsigned const* read_heap_columns(layered const&, std::size_t);
#endif
unsigned first_peak(reduced const&);
unsigned leaf_at(history const&, std::size_t);
unsigned key_at(keyed const&, std::uint8_t);
bool append_peak(reduced&, unsigned);
bool append_history(history&, unsigned);

#ifndef WEBCPP_TEST_DRIVER
unsigned const* read_inorder(records const& tree, std::size_t position) {
    return tree.find(position);
}

unsigned const* read_heap(heap const& tree, std::size_t position) {
    return tree.find(position);
}
#ifndef WEBCPP_TEST_ORIGINAL
unsigned const* read_inorder_columns(split const& tree, std::size_t position) {
    return tree.find(position);
}

unsigned const* read_heap_columns(layered const& tree, std::size_t position) {
    return tree.find(position);
}
#endif
unsigned first_peak(reduced const& tree) {
    return tree.empty() ? 0 : tree.front();
}

unsigned leaf_at(history const& tree, std::size_t ordinal) {
    return ordinal < tree.leaf_count() ? tree.leaves()[static_cast<std::ptrdiff_t>(ordinal)] : 0;
}

unsigned key_at(keyed const& tree, std::uint8_t key) {
    auto value = tree.at({key});
    return value ? *value : 0;
}

bool append_peak(reduced& tree, unsigned input) {
    return tree.append(input, combine{}).has_value();
}

bool append_history(history& tree, unsigned input) {
    return tree.append(input, combine{}).has_value();
}
#endif
}

#ifdef WEBCPP_TEST_DRIVER
template <class Bound, class Query>
bool check_dense(Bound tree, Query read) {
    if (!tree || read(*tree, 3) || read(*tree, 7))
        return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!tree->update_leaf(i, i + 1))
            return false;
    if (!tree->recompute_dirty(combine{}))
        return false;
    constexpr std::array expected{1u, 3u, 2u, 10u, 3u, 7u, 4u};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        auto value = read(*tree, i);
        if (!value || *value != expected[i])
            return false;
    }
    return tree->update_leaf(1, 20) && !read(*tree, 3) && tree->recompute_dirty(combine{}) &&
           read(*tree, 3) && *read(*tree, 3) == 28;
}

int main() {
    std::array<wi::dense_slot<unsigned>, 7> slots{};
    if (!check_dense(records::bind(4, slots), read_inorder) ||
        !check_dense(heap::bind(4, slots), read_heap))
        return 1;
#ifndef WEBCPP_TEST_ORIGINAL
    std::array<std::optional<unsigned>, 7> values{};
    std::array<bool, 7> dirty{};
    if (!check_dense(split::bind(4, {values, dirty}), read_inorder_columns) ||
        !check_dense(layered::bind(4, {values, dirty}), read_heap_columns))
        return 2;
#endif
    reduced::storage_for<4> levels{};
    reduced stream(levels);
    std::array<std::optional<unsigned>, 26> log{};
    history mountains(log);
    if (first_peak(stream) || leaf_at(mountains, 0))
        return 3;
    for (unsigned i = 1; i <= 15; ++i)
        if (!append_peak(stream, i) || !append_history(mountains, i) ||
            leaf_at(mountains, i - 1) != i)
            return 4;
    if (first_peak(stream) != 36 || leaf_at(mountains, 15) || append_peak(stream, 16) ||
        append_history(mountains, 16))
        return 5;
    std::array<wi::sparse_slot<unsigned>, 5> nodes{};
    wi::sparse_aos<unsigned> arena(nodes);
    keyed index(arena, empty_value{}, combine{});
    std::array<keyed::frame_type, keyed::workspace_size> scratch{};
    if (!index.status() || !index.insert_or_assign({0}, 2u, scratch) ||
        !index.insert_or_assign({4}, 5u, scratch) || key_at(index, 4) != 5 ||
        key_at(index, 0) != 2 || key_at(index, 1) != 0)
        return 6;
    std::printf("%zu %zu %zu %zu", sizeof(records), sizeof(reduced), sizeof(history),
                sizeof(keyed));
#ifndef WEBCPP_TEST_ORIGINAL
    std::printf(" %zu", sizeof(split));
#endif
    std::puts("");
}
#endif
