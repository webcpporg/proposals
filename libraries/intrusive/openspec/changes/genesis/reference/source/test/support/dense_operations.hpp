// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_DENSE_OPERATIONS_HPP
#define WEBCPP_TEST_DENSE_OPERATIONS_HPP

#include <webcpp/intrusive/dense_tree.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <optional>
#include <ranges>
#include <span>
#include <type_traits>

namespace webcpp::test::dense_operations {
namespace wi = webcpp::intrusive;
using boost::system::result;
using rows = wi::dense_aos<unsigned>;
using columns = wi::dense_soa<unsigned>;
using heap = wi::node_layout<wi::heap_layout>;
using inorder = wi::node_layout<wi::inorder_layout>;
using split = wi::storage<columns>;
using table = wi::basic_dense_tree<unsigned, heap, split>;
using info = wi::tree_traits<table>;

// TRE-011. Overriding the order must leave the choice of columns in place.
static_assert(std::same_as<table, wi::basic_dense_tree<unsigned, split, heap>>);
static_assert(std::same_as<table, wi::basic_dense_tree<unsigned, inorder, split, heap>>);
static_assert(
    std::same_as<table, wi::basic_dense_tree<unsigned, split, wi::storage<wi::heap_storage>>>);
static_assert(std::same_as<table, wi::basic_dense_tree<unsigned, wi::storage<rows>, heap, split>>);
static_assert(std::same_as<wi::basic_dense_tree<unsigned, inorder, wi::storage<rows>>,
                           wi::dense_tree<unsigned, wi::indexed_storage>>);
static_assert(std::same_as<info::layout_type, wi::heap_layout>);
static_assert(std::same_as<info::store_type, columns>);
static_assert(info::supports_update && info::retains_nodes && !info::supports_append);
static_assert(!std::is_assignable_v<wi::dense_view<unsigned, wi::heap_layout, columns>&,
                                    wi::dense_view<unsigned, wi::heap_layout, columns>>);

template <class... Options>
concept accepts = requires { typename wi::basic_dense_tree<unsigned, Options...>; };
static_assert(!accepts<wi::node_layout<rows>>);
static_assert(!accepts<wi::node_layout<wi::level_layout>, split>);
static_assert(!accepts<heap, wi::storage<wi::dense_soa<int>>>);
static_assert(!accepts<heap, wi::storage<wi::dense_aos<int>>>);

constexpr wi::perfect_tree shape(4);
using mapping = wi::trees::layout_traits<wi::heap_layout>;
static_assert(mapping::index_of(shape, 3) == 0 && mapping::position_of(shape, 0) == 3);
static_assert(!mapping::index_of(shape, 7) && !mapping::position_of(shape, 7));

template <class Order, class Binding>
void check_rows(Binding const& bound, unsigned count) {
    auto const reader = bound->view();
    auto const width = std::bit_ceil(count);
    BOOST_TEST(bound->capacity() == (2 * width) - 1);
    BOOST_TEST(std::ranges::equal(reader, reader.nodes()));
    BOOST_TEST(!reader.root() && std::ranges::empty(reader.dirty_nodes()));
    std::size_t index = 0;
    for (std::size_t row = 1; row <= width; row *= 2) {
        for (std::size_t offset = 0; offset < row; ++offset) {
            auto const node = (((2 * offset) + 1) * (width / row)) - 1;
            auto const slot = std::same_as<Order, wi::heap_layout> ? index : node;
            BOOST_TEST(reader.index_of(node) == slot);
            BOOST_TEST(reader.position_of(slot) == node);
            BOOST_TEST(!reader.find(node));
            ++index;
        }
    }
    BOOST_TEST(!reader.find(index) && !reader.position_of(index));
}

template <class Binding, class Store, class Parent>
void check_edit(Binding& bound, Store store, unsigned count, unsigned& calls, Parent combine) {
    auto const reader = bound->view();
    auto const width = std::bit_ceil(count);
    auto const sum = count * (count + 1) / 2;
    BOOST_TEST(calls == width - 1 && reader.root() && *reader.root() == sum);
    auto const geometry = reader.shape();
    auto const offset = reader.index_of(geometry.root());
    if (!offset) {
        BOOST_ERROR("Missing root offset");
        return;
    }
    auto const root_slot = wi::trees::storage_traits<Store>::slot(store, *offset);
    BOOST_TEST(root_slot.value == sum && !root_slot.dirty);
    auto const change = count == 1 ? 0u : 1u;
    BOOST_TEST(!bound->update_leaf(count, 20));
    BOOST_TEST(bound->update_leaf(change, 20));
    auto const height = static_cast<unsigned>(std::bit_width(width) - 1);
    BOOST_TEST(std::ranges::distance(reader.dirty_nodes()) == height);
    if (height != 0) {
        BOOST_TEST(root_slot.dirty && !reader.root());
        auto fail = [](std::size_t, unsigned, unsigned) -> result<unsigned> {
            return wi::error::conflict;
        };
        BOOST_TEST(bound->recompute_dirty(fail).error() == wi::error::conflict);
        BOOST_TEST(!reader.root());
    }
    calls = 0;
    BOOST_TEST(bound->recompute_dirty(combine));
    BOOST_TEST(calls == height && reader.root() && *reader.root() == sum + 19 - change);
    BOOST_TEST(bound->recompute_dirty(combine) && calls == height);
    BOOST_TEST(reader.validate_hashes(combine) == result<bool>(true));
    bound->clear();
    BOOST_TEST(!root_slot.value && !root_slot.dirty && !reader.root());
}

// TRE-012. Check every prefix, including partly occupied rows and padding.
template <class Order, class Store>
void check(Store store) {
    using tree = wi::basic_dense_tree<unsigned, wi::node_layout<Order>, wi::storage<Store>>;
    using access = wi::trees::storage_traits<Store>;
    auto guard = access::slot(store, 63);
    guard.value.emplace(123u);
    guard.dirty = true;
    BOOST_TEST(access::capacity(store) == 64);
    BOOST_TEST(tree::bind(0, store).error() == wi::error::invalid_parameters);
    BOOST_TEST(tree::bind(33, store).error() == wi::error::insufficient_capacity);
    for (unsigned count = 1; count <= 32; ++count) {
        auto bound = tree::bind(count, store);
        if (!BOOST_TEST(bound.has_value())) {
            return;
        }
        check_rows<Order>(bound, count);
        auto const width = std::bit_ceil(count);
        for (unsigned leaf = 0; leaf < count; ++leaf) {
            BOOST_TEST(bound->update_leaf(leaf, leaf + 1));
        }
        for (unsigned leaf = count; leaf < width; ++leaf) {
            BOOST_TEST(bound->set_padding(leaf, 0));
        }
        unsigned calls = 0;
        auto combine = [&](std::size_t, unsigned left, unsigned right) -> result<unsigned> {
            ++calls;
            return left + right;
        };
        if (!BOOST_TEST(bound->recompute_dirty(combine))) {
            return;
        }
        check_edit(bound, store, count, calls, combine);
        BOOST_TEST(guard.value == 123u && guard.dirty);
    }
}

struct entry {
    unsigned amount;

    explicit entry(unsigned input) : amount(input) {}

    entry(entry&&) = default;
};

inline void lifetime() {
    using model = wi::basic_dense_tree<entry, heap, wi::storage<wi::dense_soa<entry>>>;
    std::array<std::optional<entry>, 3> values{};
    std::array<bool, 3> flags{};
    auto bound = model::bind(2, {.values = values, .dirty_flags = flags});
    if (!BOOST_TEST(bound)) {
        return;
    }
    BOOST_TEST(bound->update_leaf(0, entry(7)) && bound->update_leaf(1, entry(3)));
    auto combine = [](std::size_t, entry const& left, entry const& right) -> result<entry> {
        return entry((left.amount * 10) + right.amount);
    };
    BOOST_TEST(bound->recompute_dirty(combine));
    auto const& first = values[0];
    BOOST_TEST(first && first->amount == 73 && !flags[0]);
    bound->clear();
    BOOST_TEST(!values[0] && !values[1] && !values[2]);
}

inline void bounds() {
    std::array<std::optional<unsigned>, 4> values{9u, 2u, 3u, 4u};
    std::array<bool, 4> flags{true, false, true, false};
    auto const original = values;
    auto const saved = flags;
    auto const short_flags = std::span(flags).first(3);
    auto const short_values = std::span(values).first(3);
    BOOST_TEST(!table::bind(2, {values, short_flags}));
    BOOST_TEST(!table::bind(2, {short_values, flags}));
    BOOST_TEST(table::bind(4, {values, flags}).error() == wi::error::insufficient_capacity);
    BOOST_TEST(table::bind(2, {values, flags}, wi::layout::inorder).error() ==
               wi::error::invalid_parameters);
    BOOST_TEST(values == original && flags == saved);
    auto const bound = table::bind(2, {.values = values, .dirty_flags = flags});
    if (BOOST_TEST(bound)) {
        BOOST_TEST(!values[0] && !values[1] && !values[2] && values[3] == 4u);
        BOOST_TEST(!flags[0] && !flags[1] && !flags[2] && !flags[3]);
    }
}
}  // namespace webcpp::test::dense_operations

inline void test_dense_operations() {
    namespace wi = webcpp::intrusive;
    namespace cases = webcpp::test::dense_operations;
    std::array<wi::dense_slot<unsigned>, 64> records{};
    std::array<std::optional<unsigned>, 64> values{};
    std::array<bool, 64> flags{};
    cases::check<wi::inorder_layout>(cases::rows{records});
    cases::check<wi::inorder_layout>(cases::columns{.values = values, .dirty_flags = flags});
    cases::check<wi::heap_layout>(cases::rows{records});
    cases::check<wi::heap_layout>(cases::columns{.values = values, .dirty_flags = flags});
    cases::bounds();
    cases::lifetime();
}

#endif
