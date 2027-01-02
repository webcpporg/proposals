// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Compare bounded labels and query borrowed prefix indexes. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_PREFIX_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_PREFIX_HPP

#include <webcpp/intrusive/config.hpp>

#include <algorithm>
#include <bit>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <ranges>
#include <utility>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/trees/concepts/key.hpp>

namespace webcpp::intrusive {
namespace detail {
/** Read individual bytes without assuming aligned storage. */
template <class T>
concept octets =
    std::ranges::random_access_range<T const> && std::ranges::sized_range<T const> &&
    (sizeof(std::ranges::range_value_t<T const>) == 1) &&
    requires(T const& key_data) { static_cast<std::uint8_t>(*std::ranges::begin(key_data)); };
/** Accept complete byte ranges and labels with a significant bit count. */
template <class T>
concept bounded_key = octets<T> || requires(T const& input_key) {
    { input_key.bits } -> std::same_as<std::size_t const&>;
    requires octets<decltype(input_key.data)>;
};

/** Expose the range backing a key. */
template <bounded_key Key>
constexpr auto const& key_bytes(Key const& input_key) {
    if constexpr (octets<Key>) {
        return input_key;
    } else {
        return input_key.data;
    }
}

/** Check bit lengths before indexing the byte range. */
template <bounded_key Key>
boost::system::result<std::size_t> bit_extent(Key const& input_key) {
    auto const byte_count = std::ranges::size(detail::key_bytes(input_key));
    if (byte_count > std::numeric_limits<std::size_t>::max() / 8) {
        return error::overflow;
    }
    auto bit_count = static_cast<std::size_t>(byte_count) * 8;
    if constexpr (!octets<Key>) {
        if (input_key.bits > bit_count) {
            return error::invalid_parameters;
        }
        return input_key.bits;
    }
    return bit_count;
}

/** Read an unsigned byte from a validated range. */
template <octets Bytes>
constexpr std::uint8_t octet_at(Bytes const& key_data, std::size_t byte_id) noexcept(
    noexcept(static_cast<std::uint8_t>(std::ranges::begin(
        key_data)[static_cast<std::ranges::range_difference_t<Bytes const>>(byte_id)]))) {
    return static_cast<std::uint8_t>(std::ranges::begin(
        key_data)[static_cast<std::ranges::range_difference_t<Bytes const>>(byte_id)]);
}
}  // namespace detail

/** Visit bit seven first within each byte. */
struct high_bit_first {
    /**
     Read a bit from an octet range.
     @tparam Bytes Accessible byte range.
     @param key_data Entire bytes.
     @param bit_id Valid bit offset.
     @return True for a one edge.
    */
    template <detail::octets Bytes>
    constexpr bool operator()(Bytes const& key_data, std::size_t bit_id) const
        noexcept(noexcept(detail::octet_at(key_data, bit_id / 8))) {
        return ((static_cast<unsigned>(detail::octet_at(key_data, bit_id / 8)) >>
                 (7 - (bit_id % 8))) &
                1u) != 0;
    }
};

/** Visit bit zero first within each byte. */
struct low_bit_first {
    /**
     Read a bit from an octet range.
     @tparam Bytes Accessible byte range.
     @param key_data Entire bytes.
     @param bit_id Valid bit offset.
     @return True for a one edge.
    */
    template <detail::octets Bytes>
    constexpr bool operator()(Bytes const& key_data, std::size_t bit_id) const
        noexcept(noexcept(detail::octet_at(key_data, bit_id / 8))) {
        return ((static_cast<unsigned>(detail::octet_at(key_data, bit_id / 8)) >> (bit_id % 8)) &
                1u) != 0;
    }
};

namespace detail {
/** Continue a comparison after an already established common prefix. */
template <class Left, class Right, class Order>
constexpr std::size_t match_bits(Left const& left_bytes, Right const& right_bytes,
                                 Order const& bit_order, std::size_t known_bits,
                                 std::size_t end_bit) {
    if constexpr (std::same_as<Order, high_bit_first> || std::same_as<Order, low_bit_first>) {
        while (known_bits % 8 == 0 && end_bit - known_bits >= 8) {
            auto const byte_id = known_bits / 8;
            auto different_bits = static_cast<std::uint8_t>(detail::octet_at(left_bytes, byte_id) ^
                                                            detail::octet_at(right_bytes, byte_id));
            if (different_bits != 0) {
                if constexpr (std::same_as<Order, high_bit_first>) {
                    return known_bits + std::countl_zero(different_bits);
                } else {
                    return known_bits + std::countr_zero(different_bits);
                }
            }
            known_bits += 8;
        }
    }
    while (known_bits < end_bit &&
           bit_order(left_bytes, known_bits) == bit_order(right_bytes, known_bits)) {
        ++known_bits;
    }
    return known_bits;
}
}  // namespace detail

/**
 Count equal significant bits from the beginning of two labels.
 @tparam Left Byte range or label with data and bits.
 @tparam Right Second byte range or label.
 @tparam Order Bit reader accepting both byte ranges.
 @param left_key First key.
 @param right_key Second key.
 @param bit_order Reader within each byte.
 @return Matching bit count or an extent error.
*/
template <detail::bounded_key Left, detail::bounded_key Right, class Order = high_bit_first>
[[nodiscard]] boost::system::result<std::size_t> common_prefix_length(Left const& left_key,
                                                                      Right const& right_key,
                                                                      Order bit_order = {}) {
    auto left_size = detail::bit_extent(left_key);
    if (!left_size) {
        return left_size.error();
    }
    auto right_size = detail::bit_extent(right_key);
    if (!right_size) {
        return right_size.error();
    }
    return detail::match_bits(detail::key_bytes(left_key), detail::key_bytes(right_key), bit_order,
                              0, (std::min)(*left_size, *right_size));
}

/**
 Test whether the first key starts with every significant bit of the second.
 @tparam Key Input label type.
 @tparam Prefix Query label type.
 @tparam Order Bit reader.
 @param input_key Full input.
 @param prefix_key Requested prefix.
 @param bit_order Reader within each byte.
 @return Prefix membership or an extent error.
*/
template <detail::bounded_key Key, detail::bounded_key Prefix, class Order = high_bit_first>
[[nodiscard]] boost::system::result<bool> starts_with(Key const& input_key,
                                                      Prefix const& prefix_key,
                                                      Order bit_order = {}) {
    auto matched_bits = webcpp::intrusive::common_prefix_length(input_key, prefix_key, bit_order);
    if (!matched_bits) {
        return matched_bits.error();
    }
    return *matched_bits == *detail::bit_extent(prefix_key);
}

/**
 Compare labels lexicographically with a prefix before its extensions.
 @tparam Left First key type.
 @tparam Right Second key type.
 @tparam Order Bit reader.
 @param left_key First key.
 @param right_key Second key.
 @param bit_order Reader within each byte.
 @return Minus one, zero, one or an extent error.
*/
template <detail::bounded_key Left, detail::bounded_key Right, class Order = high_bit_first>
[[nodiscard]] boost::system::result<int> compare_keys(Left const& left_key, Right const& right_key,
                                                      Order bit_order = {}) {
    auto matched_bits = webcpp::intrusive::common_prefix_length(left_key, right_key, bit_order);
    if (!matched_bits) {
        return matched_bits.error();
    }
    auto const left_size = *detail::bit_extent(left_key);
    auto const right_size = *detail::bit_extent(right_key);
    if (*matched_bits == left_size) {
        return left_size == right_size ? 0 : -1;
    }
    if (*matched_bits == right_size) {
        return 1;
    }
    return bit_order(detail::key_bytes(left_key), *matched_bits) ? 1 : -1;
}

/**
 Query a live binding for the exact borrowed match or null.
 @tparam Tree External index or tree binding.
 @param tree_ref Index kept alive throughout use.
 @param input_key Query kept alive if borrowed by the index.
 @return The result of the corresponding const member.
*/
template <trees::key_findable Tree>
[[nodiscard]] decltype(auto) find(Tree& tree_ref, typename Tree::key_type const& input_key) {
    return std::as_const(tree_ref).find(input_key);
}

/**
 Query a live binding for the longest borrowed match or null.
 @tparam Tree External index or tree binding.
 @param tree_ref Index kept alive throughout use.
 @param input_key Query kept alive if borrowed by the index.
 @return The result of the corresponding const member.
*/
template <trees::longest_prefix_searchable Tree>
[[nodiscard]] decltype(auto) longest_prefix(Tree& tree_ref,
                                            typename Tree::key_type const& input_key) {
    return std::as_const(tree_ref).longest_prefix(input_key);
}

/**
 Query a live binding for the stored prefixes of the query.
 @tparam Tree External index or tree binding.
 @param tree_ref Index kept alive throughout use.
 @param input_key Query kept alive if borrowed by the index.
 @return The result of the corresponding const member.
*/
template <trees::prefix_enumerable Tree>
[[nodiscard]] decltype(auto) common_prefixes(Tree& tree_ref,
                                             typename Tree::key_type const& input_key) {
    return std::as_const(tree_ref).common_prefixes(input_key);
}

/**
 Query a live binding for all records starting with the query.
 @tparam Tree External index or tree binding.
 @param tree_ref Index kept alive throughout use.
 @param input_key Query kept alive if borrowed by the index.
 @return The result of the corresponding const member.
*/
template <trees::prefix_searchable Tree>
[[nodiscard]] decltype(auto) prefix_range(Tree& tree_ref,
                                          typename Tree::key_type const& input_key) {
    return std::as_const(tree_ref).prefix_range(input_key);
}

/**
 Visit each record beginning with a prefix in the order of the index.
 @tparam Tree Index with descendant search.
 @tparam Visitor Callable receiving each record.
 @param tree_ref Live index kept unchanged during traversal.
 @param input_key Requested prefix.
 @param visit_record Called once per match.
 @return Visitor after traversal.
*/
template <trees::prefix_searchable Tree, class Visitor>
[[nodiscard]] Visitor for_each_with_prefix(Tree& tree_ref, typename Tree::key_type const& input_key,
                                           Visitor visit_record) {
    for (auto&& next_value : webcpp::intrusive::prefix_range(tree_ref, input_key)) {
        std::invoke(visit_record, std::forward<decltype(next_value)>(next_value));
    }
    return visit_record;
}
}  // namespace webcpp::intrusive
#endif
