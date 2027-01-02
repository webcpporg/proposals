// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Resolve a compressed binary record index independently of commitments. */
#ifndef WEBCPP_INTRUSIVE_RADIX_TREE_HPP
#define WEBCPP_INTRUSIVE_RADIX_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <boost/intrusive/options.hpp>
#include <concepts>
#include <cstddef>
#include <type_traits>
#include <webcpp/intrusive/radix.hpp>
#include <webcpp/intrusive/trees/options.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

namespace webcpp::intrusive {
namespace detail {
/** Accept only known combinations of store and record. */
template <class T, class Store>
inline constexpr bool radix_store = false;
/** Recognize interleaved prefix slots. */
template <class T, std::size_t Bytes, class Index>
inline constexpr bool radix_store<T, radix_aos<T, Bytes, Index>> = true;
/** Recognize separate prefix columns. */
template <class T, std::size_t Bytes, class Index>
inline constexpr bool radix_store<T, radix_soa<T, Bytes, Index>> = true;
/** Infer high bits first for record labels. */
template <class Pack>
using radix_bits = effective_choice<typename Pack::path_type, high_bit_first>;

/** Classify options supported by compressed labels. */
template <class Option>
inline constexpr bool radix_option = common_option<Option>;
/** Accept a bit order override. */
template <class Bits>
inline constexpr bool radix_option<sparse_bits_option<Bits>> = true;
/** Accept a terminal label projection. */
template <class Extract>
inline constexpr bool radix_option<boost::intrusive::key_of_value<Extract>> = true;

/** Resolve a compressed prefix binding after packing independent choices. */
template <class T, class Pack, class... Options>
    requires configuration<Pack, binary_trie, compressed_paths, keyed_growth> &&
             std::same_as<effective_choice<typename Pack::layout_type, compressed_layout>,
                          compressed_layout> &&
             radix_store<T, typename Pack::storage_type> && (radix_option<Options> && ...) &&
             std::is_empty_v<radix_bits<Pack>> &&
             std::is_nothrow_default_constructible_v<radix_bits<Pack>> &&
             (std::same_as<typename Pack::key_of_value, inferred> ||
              requires(T const& input_value) {
                  {
                      typename Pack::key_of_value{}(input_value)
                  } -> std::convertible_to<radix_key<Pack::storage_type::width>>;
              }) &&
             requires(radix_key<Pack::storage_type::width> const& input_key,
                      radix_bits<Pack> const& order_ref, std::size_t bit_id) {
                 { order_ref(input_key.data, bit_id) } noexcept -> std::same_as<bool>;
                 { order_ref(input_key.data, std::size_t{}) } noexcept -> std::same_as<bool>;
             }
struct tree_choice<T, Pack, Options...> {
    /** Canonical prefix record index. */
    using type = radix_binding<T, typename Pack::storage_type, radix_bits<Pack>,
                               typename Pack::key_of_value>;
};

/** Expose the dimensions of the resolved prefix index. */
template <class T, class Store, class Bits, class Extract>
struct tree_model<radix_binding<T, Store, Bits, Extract>> {
    /** Follow binary decisions. */
    using topology_type = binary_trie;
    /** Keep splits and terminal labels. */
    using materialization_type = compressed_paths;
    /** Edit by key. */
    using growth_type = keyed_growth;
    /** Follow compressed links. */
    using layout_type = compressed_layout;
    /** Borrow rows or columns. */
    using store_type = Store;
    /** Effective slot adapter. */
    using storage_type = Store;
    /** Record lookup requires no reduction. */
    using reduction_type = void;
};
}  // namespace detail
/**
 Select a caller-backed binary prefix index.

 MSB-first and native links are the defaults.
 @tparam T Borrowed terminal record.
 @tparam Bytes Width of each stored label.
 @tparam Options Orientation, projection and physical arena.
*/
template <class T, std::size_t Bytes, class... Options>
    requires(detail::tree_option<Options> && ...) &&
                detail::configuration<
                    detail::tree_pack<topology<binary_trie>, materialization<compressed_paths>,
                                      growth<keyed_growth>, Options...>,
                    binary_trie, compressed_paths, keyed_growth> &&
                (detail::tree_pack<storage<radix_aos<T, Bytes>>, Options...>::storage_type::width ==
                 Bytes)
using basic_radix_tree =
    detail::selected_tree<T, topology<binary_trie>, materialization<compressed_paths>,
                          growth<keyed_growth>, storage<radix_aos<T, Bytes>>, Options...>::type;
}  // namespace webcpp::intrusive
#endif
