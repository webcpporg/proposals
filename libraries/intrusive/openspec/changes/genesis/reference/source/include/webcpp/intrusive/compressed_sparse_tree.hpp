// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Resolve an experimental compressed authenticated tree at compile time. */
#ifndef WEBCPP_INTRUSIVE_COMPRESSED_SPARSE_TREE_HPP
#define WEBCPP_INTRUSIVE_COMPRESSED_SPARSE_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/compressed_sparse.hpp>
#include <webcpp/intrusive/sparse.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

#include <boost/intrusive/pack_options.hpp>
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace webcpp::intrusive {
namespace detail {
/** Distinguish keyed commitments from ordinary prefix records. */
template <path_mode Mode, path_cache Checkpoints>
inline constexpr bool keyed_materialization<compressed_commitments<Mode, Checkpoints>> = true;

/** Set defaults independently of storage before resolving the depth. */
template <class T>
struct compact_defaults : sparse_defaults<T> {
    /** The default arena must follow the final depth option. */
    using storage_type = inferred;
};
/** Apply the same path and projection options as the materialized sparse binding. */
template <class T, class... Options>
using compact_pack = boost::intrusive::pack_options<compact_defaults<T>, Options...>::type;
/** Select a default arena only after resolving the logical depth. */
template <class T, class Settings>
using compact_store =
    effective_choice<typename Settings::storage_type, compressed_sparse_aos<T, Settings::depth>>;
/** Require nonthrowing publication and compatible path operations. */
template <class T, class Settings>
concept compact_settings =
    compact_storage<compact_store<T, Settings>> &&
    std::same_as<T, typename compact_store<T, Settings>::value_type> &&
    (compact_store<T, Settings>::depth == Settings::depth) && std::copyable<T> &&
    std::is_nothrow_copy_constructible_v<T> && std::is_nothrow_move_constructible_v<T> &&
    std::equality_comparable<T> && sparse_operation<typename Settings::key_of_value> &&
    sparse_operation<typename Settings::empty_type> &&
    sparse_operation<typename Settings::parent_type> && sparse_operation<resolved_path<Settings>> &&
    sparse_empties<typename Settings::empty_type, T> &&
    sparse_combiner<typename Settings::parent_type, T> &&
    std::same_as<typename resolved_path<Settings>::key_type,
                 typename lsb_path<Settings::depth>::key_type> &&
    sparse_path<resolved_path<Settings>, typename resolved_path<Settings>::key_type,
                Settings::depth>;

/** Resolve a compressed authenticated trie only for explicit compatible retention. */
template <class T, class Pack, class... Options>
    requires authenticated_paths<typename Pack::materialization_type> &&
             configuration<Pack, binary_trie, typename Pack::materialization_type, keyed_growth> &&
             std::same_as<effective_choice<typename Pack::layout_type, lifted_layout>,
                          lifted_layout> &&
             ((common_option<Options> || keyed_option<Options>) && ...) &&
             compact_settings<T, compact_pack<T, Options...>>
struct tree_choice<T, Pack, Options...> {
    /** Effective settings with defaults applied. */
    using settings = compact_pack<T, Options...>;
    /** Canonical type independent of option order. */
    using type = compact_impl<compact_store<T, settings>, typename Pack::materialization_type,
                              resolved_path<settings>, typename settings::empty_type,
                              typename settings::parent_type, typename settings::key_of_value>;
};

/** Report effective choices and operations to tree_traits. */
template <class Store, class Retention, class Bits, class Empty, class Parent, class Extract>
struct tree_model<compact_impl<Store, Retention, Bits, Empty, Parent, Extract>> {
    /** Root-first decisions. */
    using topology_type = binary_trie;
    /** Chosen retention and checkpoints. */
    using materialization_type = Retention;
    /** Changes by key. */
    using growth_type = keyed_growth;
    /** Implicit unary edges. */
    using layout_type = lifted_layout;
    /** Borrowed arena. */
    using store_type = Store;
    /** Field layout. */
    using storage_type = Store;
    /** Configured ordered parent callback. */
    using reduction_type = Parent;
};
}  // namespace detail

/**
 Bind a fixed-depth authenticated trie that omits unary paths.

 Supply sparse_empty and sparse_parent. The default retains multi-key
 prefixes, uses 256 low-bit-first decisions and has no interior checkpoints.
 For full compression select materialization with compressed_commitments
 of patricia_paths. All arenas, paths, scratch and proof outputs must be
 disjoint. Keep callback semantics unchanged until the binding is destroyed.

 @tparam T Copyable commitment with nonthrowing copy and move construction.
 @tparam Options Compatible retention, orientation, depth, storage and callbacks.
*/
template <class T, class... Options>
    requires(detail::tree_option<Options> && ...) &&
                detail::authenticated_paths<typename detail::tree_pack<
                    materialization<compressed_commitments<>>, Options...>::materialization_type>
using basic_compressed_sparse_tree =
    detail::selected_tree<T, topology<binary_trie>, materialization<compressed_commitments<>>,
                          growth<keyed_growth>, Options...>::type;
}  // namespace webcpp::intrusive
#endif
