// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Select the mmr representation from named tree options. */
#ifndef WEBCPP_INTRUSIVE_MMR_TREE_HPP
#define WEBCPP_INTRUSIVE_MMR_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/mmr.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

#include <concepts>
#include <cstddef>
#include <optional>
#include <span>

namespace webcpp::intrusive {
namespace detail {

/** Resolve this family only when every supplied setting is supported. */
template <class T, class Pack, class... Options>
    requires configuration<Pack, binary_topology, all_nodes, append_only> &&
             (common_option<Options> && ...) &&
             std::same_as<effective_choice<typename Pack::layout_type, postorder_layout>,
                          postorder_layout> &&
             std::same_as<
                 effective_choice<typename Pack::storage_type, std::span<std::optional<T>>>,
                 std::span<std::optional<T>>>
struct tree_choice<T, Pack, Options...> {
    /** Canonical implementation for this physical representation. */
    using type = mmr<T>;
};

/** Recover the chosen configuration directly from the resolved binding. */
template <class T>
struct tree_model<mmr<T>> {
    /** Logical child positions. */
    using topology_type = binary_topology;
    /** Records that remain accessible. */
    using materialization_type = all_nodes;
    /** Permitted changes to the logical extent. */
    using growth_type = append_only;
    /** Legacy spelling of the address rule. */
    using storage_type = postorder_storage;
    /** Position mapping, independent of optional lifetime. */
    using layout_type = postorder_layout;
    /** Caller-owned optional slots shared by both append-only representations. */
    using store_type = std::span<std::optional<T>>;
    /** Bound parent type, or void for explicit callbacks. */
    using reduction_type = void;
};
}  // namespace detail

/**
 Keep every leaf and completed parent of an append-only forest in postorder.

 Bind a span of disengaged optional commitments. A parent receives its
 postorder position. Iteration visits all retained values, while `roots()`
 visits only the completed peaks. Destruction releases active commitments.

 @tparam T Commitment at a retained position.
 @tparam Options Additional options compatible with this representation.
*/
template <class T, class... Options>
    requires(detail::tree_option<Options> && ...) &&
                detail::configuration<
                    detail::tree_pack<topology<binary_topology>, materialization<all_nodes>,
                                      growth<append_only>, Options...>,
                    binary_topology, all_nodes, append_only>
using basic_mmr = detail::selected_tree<T, topology<binary_topology>, materialization<all_nodes>,
                                        growth<append_only>, Options...>::type;
}  // namespace webcpp::intrusive

#endif
