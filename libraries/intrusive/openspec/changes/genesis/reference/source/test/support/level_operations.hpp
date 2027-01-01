// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_INTRUSIVE_LEVEL_OPERATIONS_HPP
#define WEBCPP_TEST_INTRUSIVE_LEVEL_OPERATIONS_HPP

#include <webcpp/intrusive/incremental_tree.hpp>
#include <webcpp/intrusive/mmr_tree.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <utility>

namespace webcpp::test::level_operations {
namespace wi = webcpp::intrusive;
using table = std::span<std::optional<unsigned>>;
using levels = wi::node_layout<wi::level_layout>;
using posts = wi::node_layout<wi::postorder_layout>;
using slots = wi::storage<table>;
using reduced = wi::basic_incremental_tree<unsigned, slots, levels>;
using historical = wi::basic_mmr<unsigned, posts, slots>;
using reduced_traits = wi::tree_traits<reduced>;
using historical_traits = wi::tree_traits<historical>;

static_assert(std::same_as<reduced, wi::basic_incremental_tree<unsigned>>);
static_assert(std::same_as<historical, wi::basic_mmr<unsigned>>);
static_assert(std::same_as<reduced, wi::basic_incremental_tree<unsigned, levels, slots>>);
static_assert(std::same_as<historical, wi::basic_mmr<unsigned, slots, posts>>);
static_assert(std::same_as<reduced, wi::basic_incremental_tree<unsigned, posts, slots,
                                                               wi::storage<wi::level_storage>>>);
static_assert(std::same_as<historical,
                           wi::basic_mmr<unsigned, wi::storage<wi::level_storage>, slots, posts>>);
static_assert(std::same_as<reduced_traits::layout_type, wi::level_layout>);
static_assert(std::same_as<historical_traits::layout_type, wi::postorder_layout>);
static_assert(std::same_as<reduced_traits::store_type, table>);
static_assert(std::same_as<historical_traits::store_type, table>);

template <class... Options>
concept accepts_levels = requires { typename wi::basic_incremental_tree<unsigned, Options...>; };

template <class... Options>
concept accepts_history = requires { typename wi::basic_mmr<unsigned, Options...>; };

using wrong_store = wi::storage<std::span<std::optional<unsigned> const>>;
static_assert(!accepts_levels<slots, posts> && !accepts_history<slots, levels>);
static_assert(!accepts_levels<wrong_store, levels> && !accepts_history<wrong_store, posts>);
static_assert(!accepts_levels<wi::node_layout<table>> && !accepts_history<wi::node_layout<table>>);
static_assert(!accepts_levels<wrong_store, wi::storage<wi::level_storage>>);
static_assert(!accepts_history<wrong_store, wi::storage<wi::postorder_storage>>);

using level_order = wi::trees::layout_traits<wi::level_layout>;
using post_order = wi::trees::layout_traits<wi::postorder_layout>;
using retained = wi::trees::materialization_traits<wi::subtree_roots, wi::level_layout>;
using recorded = wi::trees::materialization_traits<wi::all_nodes, wi::postorder_layout>;
static_assert(level_order::usable_slots<std::uint8_t>(17) == 8);
static_assert(level_order::leaf_capacity<std::uint8_t>(0) == 0);
static_assert(level_order::leaf_capacity<std::uint8_t>(99) == 255);
static_assert(level_order::leaf_capacity<std::uint64_t>(64) == UINT64_MAX);
static_assert(retained::size(13u) == 3 && recorded::size(13) == 23);
static_assert(post_order::leaf_index(13) == 23 &&
              post_order::peak_index({.height = 3, .offset = 0}) == 14);

using history_walk = wi::trees::traversal_traits<wi::all_nodes, wi::postorder_layout>;
template <class Range>
concept stable_projection = requires(Range& data) {
    history_walk::leaves(data, 0);
    history_walk::peaks(data, 0);
};
static_assert(stable_projection<std::array<unsigned, 5>>);
static_assert(!stable_projection<std::ranges::iota_view<unsigned, unsigned>>);

// The callbacks distinguish a child height from a parent's postorder number.
struct combine {
    std::span<std::uint64_t> arguments;
    std::size_t* calls;
    std::size_t fail_at;

    boost::system::result<unsigned> operator()(std::uint64_t position, unsigned left,
                                               unsigned right) const {
        arguments[*calls] = position;
        if (++*calls == fail_at) {
            return wi::error::conflict;
        }
        return (left * 31u) + right;
    }
};

// TRE-013. Identical slot types, independent lifetimes and retention.
struct prefixes {
    std::array<std::optional<unsigned>, 5> levels_data{};
    std::array<std::optional<unsigned>, 32> posts_data{};
    std::array<std::uint64_t, 4> levels_seen{};
    std::array<std::uint64_t, 4> posts_seen{};
    std::size_t level_calls = 0;
    std::size_t post_calls = 0;
    combine level_parent{.arguments = levels_seen, .calls = &level_calls, .fail_at = 0};
    combine post_parent{.arguments = posts_seen, .calls = &post_calls, .fail_at = 0};
    reduced stream{table(levels_data).first(4)};
    historical history{table(posts_data).first(31)};

    void rollback() {
        auto const old_levels = levels_data;
        auto const old_posts = posts_data;
        auto const old_root = stream.begin();
        auto const old_first = history.begin();
        for (unsigned stop = 1; stop <= 3; ++stop) {
            level_calls = post_calls = 0;
            level_parent.fail_at = post_parent.fail_at = stop;
            BOOST_TEST(stream.append(8, level_parent).error() == wi::error::conflict);
            BOOST_TEST(history.append(8, post_parent).error() == wi::error::conflict);
            BOOST_TEST(level_calls == stop);
            BOOST_TEST(post_calls == stop);
            BOOST_TEST(levels_data == old_levels);
            BOOST_TEST(posts_data == old_posts);
            BOOST_TEST(stream.leaf_count() == 7);
            BOOST_TEST(history.leaf_count() == 7);
            BOOST_TEST(old_root == stream.begin());
            BOOST_TEST(old_first == history.begin());
        }
        level_parent.fail_at = post_parent.fail_at = 0;
    }

    void check_positions(std::size_t before, unsigned n) const {
        BOOST_TEST(std::cmp_equal(level_calls, std::countr_zero(n)));
        BOOST_TEST(post_calls == level_calls);
        for (std::size_t k = 0; k < post_calls; ++k) {
            BOOST_TEST(levels_seen[k] == k);
            BOOST_TEST(posts_seen[k] == before + 1 + k);
        }
        BOOST_TEST(std::ranges::equal(stream, history.roots()));
        BOOST_TEST(std::ranges::equal(history.leaves(), std::views::iota(1u, n + 1)));
        BOOST_TEST(stream.size() == retained::size(n));
        BOOST_TEST(history.size() == recorded::size(n));
        BOOST_TEST(std::ranges::equal(stream | std::views::reverse,
                                      history.roots() | std::views::reverse));
    }

    void fill() {
        using access = wi::trees::storage_traits<table>;
        levels_data.back() = 500u;
        posts_data.back() = 600u;
        BOOST_TEST(access::find(levels_data, 0) == nullptr);
        BOOST_TEST(access::find(posts_data, 32) == nullptr);
        for (unsigned n = 1; n <= 15; ++n) {
            auto const before = history.size();
            level_calls = post_calls = 0;
            if (!BOOST_TEST(stream.append(n, level_parent) && history.append(n, post_parent))) {
                return;
            }
            check_positions(before, n);
            if (n == 7) {
                rollback();
            }
        }
    }

    void finish() {
        level_calls = post_calls = 0;
        BOOST_TEST(stream.append(16, level_parent).error() == wi::error::insufficient_capacity);
        BOOST_TEST(level_calls == 0);
        if (!BOOST_TEST(history.append(16, post_parent).has_value())) {
            return;
        }
        BOOST_TEST(post_calls == 4 && history.size() == 31);
        BOOST_TEST(history.append(17, post_parent).error() == wi::error::insufficient_capacity);
        stream.clear();
        history.clear();
        BOOST_TEST(stream.empty() && history.empty());
        BOOST_TEST(levels_data.back() == 500u && posts_data.back() == 600u);
        BOOST_TEST(
            std::ranges::count_if(levels_data, [](auto const& v) { return v.has_value(); }) == 1);
        BOOST_TEST(std::ranges::count_if(posts_data, [](auto const& v) { return v.has_value(); }) ==
                   1);
    }
};
}  // namespace webcpp::test::level_operations

inline void test_level_operations() {
    webcpp::test::level_operations::prefixes sample;
    sample.fill();
    sample.finish();
}

#endif
