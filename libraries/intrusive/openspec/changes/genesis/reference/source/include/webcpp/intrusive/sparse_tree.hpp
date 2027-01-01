// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Select the sparse representation from named tree options. */
#ifndef WEBCPP_INTRUSIVE_SPARSE_TREE_HPP
#define WEBCPP_INTRUSIVE_SPARSE_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/sparse.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

#include <concepts>
#include <cstddef>

namespace webcpp::intrusive {
namespace detail {
/** Resolve this family only when every supplied setting is supported. */
template <class T, class Pack, class... Options>
    requires configuration<Pack, binary_trie, occupied_paths, keyed_growth> &&
             std::same_as<effective_choice<typename Pack::layout_type, linked_layout>,
                          linked_layout> &&
             ((common_option<Options> || keyed_option<Options>) && ...) && (requires {
                 typename make_sparse_tree<T, Options...,
                                           sparse_storage<effective_choice<
                                               typename Pack::storage_type, sparse_aos<T>>>>::type;
             })
struct tree_choice<T, Pack, Options...> {
    /** Canonical implementation for this physical representation. */
    using type = make_sparse_tree<
        T, Options...,
        sparse_storage<effective_choice<typename Pack::storage_type, sparse_aos<T>>>>::type;
};

/** Recover the chosen configuration directly from the resolved binding. */
template <class T, std::size_t Depth, class Store, class Bits, class Empty, class Parent,
          class Extract>
struct tree_model<sparse_impl<T, Depth, Store, Bits, Empty, Parent, Extract>> {
    /** Logical child positions. */
    using topology_type = binary_trie;
    /** Records that remain accessible. */
    using materialization_type = occupied_paths;
    /** Permitted changes to the logical extent. */
    using growth_type = keyed_growth;
    /** Follow child indices. */
    using layout_type = linked_layout;
    /** Borrow the selected arena. */
    using store_type = Store;
    /** Physical storage selected at compile time. */
    using storage_type = Store;
    /** Bound parent type, or void for explicit callbacks. */
    using reduction_type = Parent;
};
}  // namespace detail

/**
 Keep only paths to occupied keys in a borrowed binary trie.

 Supply `sparse_empty` and `sparse_parent`. The default path uses 256 key bits.
 Choose `storage<sparse_soa<T>>` for separate value and link columns. Keep
 the arena alive and inspect `status()` after binding. Edits need disjoint
 caller frames. Iteration skips disengaged slots in physical order.

 @tparam T Commitment at a retained position.
 @tparam Options Additional options compatible with this representation.
*/
template <class T, class... Options>
    requires(detail::tree_option<Options> && ...) &&
                detail::configuration<
                    detail::tree_pack<topology<binary_trie>, materialization<occupied_paths>,
                                      growth<keyed_growth>, Options...>,
                    binary_trie, occupied_paths, keyed_growth>
using basic_sparse_tree =
    detail::selected_tree<T, topology<binary_trie>, materialization<occupied_paths>,
                          growth<keyed_growth>, Options...>::type;
}  // namespace webcpp::intrusive

#endif
