// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The first two equal items of an array, as `uniqueItems` asks for them: found by their hashes, so
 that an array of different items costs what reading and sorting it costs, not every pair.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_JSON_UNIQUE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_JSON_UNIQUE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/memory/inline_stack.hpp>

#include <boost/json/array.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <optional>
#include <span>
#include <tuple>
#include <utility>

namespace webcpp::json_schema::detail {

/** The indices of two equal items, the smaller first. */
using item_pair = std::pair<std::size_t, std::size_t>;

/** An item of an array, by the hash of its value. */
struct hashed_item {
    /** The hash. */
    std::uint64_t hash = 0;

    /** The item's index. */
    std::size_t index = 0;
};

/** The most items whose every pair is compared: a few cost less so than their hashes. */
inline constexpr std::size_t compared_in_pairs = 8;

/** The first pair for which `same` holds, of every pair of `items`; nothing once `stop` says so. */
template <class Same, class Stop>
std::optional<item_pair> first_of_every_pair(const boost::json::array& items, Same& same,
                                             Stop& stop) {
    for (std::size_t i = 0; i < items.size(); ++i) {
        for (std::size_t j = i + 1; j < items.size(); ++j) {
            if (same(items[i], items[j])) {
                return item_pair(i, j);
            }
            if (stop()) {
                return std::nullopt;
            }
        }
    }
    return std::nullopt;
}

/** As @ref first_of_every_pair, of the items of `alike`, which share a hash, in their order. */
template <class Same, class Stop>
std::optional<item_pair> first_of_alike(const boost::json::array& items,
                                        std::span<const hashed_item> alike, Same& same,
                                        Stop& stop) {
    for (std::size_t i = 0; i < alike.size(); ++i) {
        for (std::size_t j = i + 1; j < alike.size(); ++j) {
            if (same(items[alike[i].index], items[alike[j].index])) {
                return item_pair(alike[i].index, alike[j].index);
            }
            if (stop()) {
                return std::nullopt;
            }
        }
    }
    return std::nullopt;
}

/**
 The first two equal items of `items`: of the pairs of equal items, the one whose first index is
 the smallest, then whose second is.

 Only the items that share a hash are compared, so the text that hashes alike on purpose costs
 every pair again: `stop` bounds it.

 @param items The array.
 @param scratch The resource of the hashes, past the first 32.
 @param same Whether two values are equal.
 @param hash_of The hash of a value, the same for equal ones, or nothing for one that has none: then
 every pair is compared.
 @param stop Whether to give up, asked after each comparison and each hash.
 @return The pair, or nothing when every item differs or the search stopped.
 @throws std::bad_alloc When the resource throws it; without exceptions, the program ends.
*/
template <class Same, class HashOf, class Stop>
std::optional<item_pair> first_equal_items(const boost::json::array& items,
                                           std::pmr::memory_resource& scratch, Same same,
                                           HashOf hash_of, Stop stop) {
    if (items.size() <= compared_in_pairs) {
        return first_of_every_pair(items, same, stop);
    }
    inline_stack<hashed_item, 32> hashed{std::pmr::polymorphic_allocator<hashed_item>(&scratch)};
    hashed.reserve(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::optional<std::uint64_t> hash = hash_of(items[i]);
        if (!hash) {
            return first_of_every_pair(items, same, stop);
        }
        if (stop()) {
            return std::nullopt;
        }
        hashed.push_back({.hash = *hash, .index = i});
    }
    std::sort(hashed.begin(), hashed.end(), [](const hashed_item& a, const hashed_item& b) {
        return std::tie(a.hash, a.index) < std::tie(b.hash, b.index);
    });
    std::optional<item_pair> first;
    for (auto begin = hashed.begin(); begin != hashed.end();) {
        const auto end = std::find_if(begin, hashed.end(),
                                      [&](const hashed_item& h) { return h.hash != begin->hash; });
        const std::span<const hashed_item> alike(std::to_address(begin),
                                                 static_cast<std::size_t>(end - begin));
        const auto pair = first_of_alike(items, alike, same, stop);
        if (pair && (!first || *pair < *first)) {
            first = pair;
        }
        if (stop()) {
            return std::nullopt;
        }
        begin = end;
    }
    return first;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_JSON_UNIQUE_HPP
