// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_SHARED_MODELS_HPP
#define WEBCPP_TEST_SHARED_MODELS_HPP

#include "shared_contracts.hpp"

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <webcpp/intrusive/cache.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/forest.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/sparse.hpp>

namespace webcpp::test::shared {

// Client table with holes between levels, highest level first. Occupancy follows
// the leaf counter. Inactive cells contain live unsigned objects.
struct directory {
    using value_type = unsigned;
    std::span<unsigned, 8> slots;
    std::uint16_t count{};

    std::uint16_t leaf_count() const noexcept { return count; }

    std::uint16_t leaf_capacity() const noexcept { return 15; }

    unsigned const* peak(std::size_t level) const noexcept {
        return level < 4 && (count & (1u << level)) ? &slots[6 - 2 * level] : nullptr;
    }

    void publish(std::size_t level, unsigned value) noexcept {
        slots[6 - 2 * level] = value;
        ++count;
    }

    void clear() noexcept { count = 0; }
};

static_assert(wi::resettable_frontier<directory>);

struct position {
    int ordinal;
    bool operator==(position const&) const = default;
};

template <bool Split>
struct models {
    static void with_dense(auto check) {
        std::array<wi::dense_slot<unsigned>, 7> buffer{};
        auto tree = wi::dense_tree<unsigned>::bind(
            4, buffer, Split ? wi::layout::heap : wi::layout::inorder, 1);
        if (BOOST_TEST(tree))
            check(*tree);
    }

    static void with_sparse(auto check) {
        using index = std::conditional_t<Split, std::uint32_t, std::uint16_t>;
        auto bind = [&]<class Storage>(Storage& storage) {
            wi::sparse_tree<sum, wi::sparse_depth<2>, wi::sparse_empty<zero>,
                            wi::sparse_parent<branch>, wi::sparse_storage<Storage>>
                tree{storage, {}, {}};
            if (BOOST_TEST(tree.status()))
                check(tree);
        };
        if constexpr (Split) {
            std::array<std::optional<sum>, 7> values{};
            std::array<std::array<index, 2>, 7> links{};
            wi::sparse_soa<sum, index> storage{values, links};
            bind(storage);
        } else {
            std::array<wi::sparse_slot<sum, index>, 7> slots{};
            wi::sparse_aos<sum, index> storage{slots};
            bind(storage);
        }
    }

    static void with_frontier(auto check) {
        if constexpr (Split) {
            std::array<unsigned, 8> buffer{};
            directory table{buffer};
            check(table);
            for (std::size_t i = 1; i < buffer.size(); i += 2)
                BOOST_TEST(buffer[i] == 0);
        } else {
            std::array<std::optional<unsigned>, 4> buffer{};
            wi::frontier<unsigned> table(buffer);
            check(table);
        }
    }

    static void with_cache(auto check) {
        std::array<wi::cache_entry<unsigned>, Split ? 5 : 3> buffer{};
        wi::hash_cache<unsigned> cache{std::span(buffer).subspan(Split ? 1 : 0, 3)};
        check(cache);
    }

    static void with_proof(auto check) {
        // Same logical nodes, independent in-order and breadth-first tables.
        auto read = [](std::size_t i) -> result<unsigned> {
            constexpr unsigned inorder[] = {1, 12, 2, 154, 3, 34, 4};
            constexpr unsigned heap[] = {154, 12, 34, 1, 2, 3, 4};
            constexpr std::size_t physical[] = {3, 1, 4, 0, 5, 2, 6};
            if (i >= 7)
                return wi::error::missing_node;
            return Split ? heap[physical[i]] : inorder[i];
        };
        std::array<std::array<node, Split ? 6 : 4>, 5> storage{};
        std::array<std::span<node>, 5> slots{};
        for (std::size_t i = 0; i < slots.size(); ++i)
            slots[i] = std::span(storage[i]).subspan(Split ? 1 : 0, 4);
        check(read, slots);
        if constexpr (Split) {
            for (auto const& buffer : storage)
                BOOST_TEST(buffer.front() == node{} && buffer.back() == node{});
        }
    }

    static void with_forest(auto check) {
        wi::forest_stump<unsigned> state{};
        std::array<wi::forest_cell<unsigned>, Split ? 9 : 3> buffer{};
        check(state, std::span(buffer).subspan(Split ? 1 : 0));
    }

    static void with_positions(auto check) {
        if constexpr (Split) {
            auto lookup = [](position p, std::size_t n) -> result<std::optional<position>> {
                constexpr int child[][3] = {{1, 3, 5}, {2, 4, 6}};
                if (n >= 2 || p.ordinal >= 3)
                    return std::nullopt;
                return position{child[n][p.ordinal]};
            };
            check(position{0}, lookup, [](position p) { return p.ordinal; });
        } else {
            auto lookup = [](int i, std::size_t n) -> result<std::optional<int>> {
                if (i >= 3 || n >= 2)
                    return std::nullopt;
                return 2 * i + 1 + static_cast<int>(n);
            };
            check(0, lookup, [](int i) { return i; });
        }
    }
};

using rows = models<false>;
using columns = models<true>;
}  // namespace webcpp::test::shared
#endif
