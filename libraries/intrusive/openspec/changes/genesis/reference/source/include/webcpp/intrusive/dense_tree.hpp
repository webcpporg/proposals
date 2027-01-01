// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Select the dense representation from named tree options. */
#ifndef WEBCPP_INTRUSIVE_DENSE_TREE_HPP
#define WEBCPP_INTRUSIVE_DENSE_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

#include <concepts>
#include <cstddef>

namespace webcpp::intrusive {
namespace detail {

/** Resolve this family only when every supplied setting is supported. */
template <class T, class Pack, class... Options>
    requires configuration<Pack, binary_topology, all_nodes, fixed_extent> &&
             (common_option<Options> && ...) &&
             (std::same_as<effective_choice<typename Pack::layout_type, inorder_layout>,
                           inorder_layout> ||
              std::same_as<typename Pack::layout_type, heap_layout>) &&
             dense_store<effective_choice<typename Pack::storage_type, dense_aos<T>>, T>
struct tree_choice<T, Pack, Options...> {
    /** Canonical implementation after resolving order and record format separately. */
    using type = dense_tree<T, effective_choice<typename Pack::layout_type, inorder_layout>,
                            effective_choice<typename Pack::storage_type, dense_aos<T>>>;
};

/** Recover the chosen configuration directly from the resolved binding. */
template <class T, class Order, class Store>
struct tree_model<dense_tree<T, Order, Store>> {
    /** Logical child positions. */
    using topology_type = binary_topology;
    /** Records that remain accessible. */
    using materialization_type = all_nodes;
    /** Permitted changes to the logical extent. */
    using growth_type = fixed_extent;
    /** Mapping of an in-order position to an offset. */
    using layout_type = Order;
    /** Format of the borrowed records. */
    using store_type = Store;
    /** Original name of the dense order. */
    using storage_type = Order;
    /** Bound parent type, or void for explicit callbacks. */
    using reduction_type = void;
};
}  // namespace detail

/**
 Bind a fixed number of leaves in an external dense table.

 Use `bind` with the real extent and an array of dense slots, or choose
 `storage<dense_soa<T>>` to supply separate values and dirty flags. Both
 accept in-order or heap layout without changing logical positions. Iteration includes
 real positions whose commitments have not been computed yet. Supply padding
 separately and recompute affected parents after editing leaves.

 @tparam T Commitment at a retained position.
 @tparam Options Additional options compatible with this representation.
*/
template <class T, class... Options>
    requires(detail::tree_option<Options> && ...) &&
                detail::configuration<
                    detail::tree_pack<topology<binary_topology>, materialization<all_nodes>,
                                      growth<fixed_extent>, Options...>,
                    binary_topology, all_nodes, fixed_extent>
using basic_dense_tree =
    detail::selected_tree<T, topology<binary_topology>, materialization<all_nodes>,
                          growth<fixed_extent>, Options...>::type;
}  // namespace webcpp::intrusive

#endif
