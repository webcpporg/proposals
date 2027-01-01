// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Configure reduced binary streams over external levels. */
#ifndef WEBCPP_INTRUSIVE_INCREMENTAL_TREE_HPP
#define WEBCPP_INTRUSIVE_INCREMENTAL_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

#include <concepts>
#include <cstddef>
#include <optional>
#include <span>
#include <type_traits>

namespace webcpp::intrusive {
namespace detail {
/** Bound rules are stored by value. A declared input type requires a checked conversion. */
template <class Rules, class T>
concept stream_rules =
    requires { sizeof(Rules); } && std::is_object_v<Rules> && (!std::is_abstract_v<Rules>) &&
    (std::move_constructible<Rules> || std::default_initializable<Rules>) &&
    applicable_rules<Rules, T> &&
    (!requires { typename Rules::leaf_type; } || converts_leaf<Rules, typename Rules::leaf_type> ||
     converts_leaf<Rules, typename Rules::leaf_type&>);

/** Compact state keeps only the complete trees represented by set bits. */
template <class T, class Pack, class... Options>
    requires configuration<Pack, binary_topology, subtree_roots, append_only> &&
             ((common_option<Options> || level_option<Options>) && ...) &&
             std::same_as<effective_choice<typename Pack::layout_type, level_layout>,
                          level_layout> &&
             std::same_as<
                 effective_choice<typename Pack::storage_type, std::span<std::optional<T>>>,
                 std::span<std::optional<T>>> &&
             std::is_nothrow_move_constructible_v<T> &&
             peak_count<effective_choice<typename Pack::size_type, std::size_t>> &&
             stream_rules<effective_choice<typename Pack::traits_type, external_reduction<T>>, T>
struct tree_choice<T, Pack, Options...> {
    /** Reuse the existing checked level table with no forwarding object. */
    using type =
        basic_frontier<T, effective_choice<typename Pack::traits_type, external_reduction<T>>,
                       effective_choice<typename Pack::size_type, std::size_t>>;
};

/** Recover traits from the canonical type without keeping an option pack. */
template <class T, class Rules, class Count>
struct tree_model<basic_frontier<T, Rules, Count>> {
    /** Combine consecutive children. */
    using topology_type = binary_topology;
    /** Keep completed roots only. */
    using materialization_type = subtree_roots;
    /** Append the next input. */
    using growth_type = append_only;
    /** Legacy spelling of the address rule. */
    using storage_type = level_storage;
    /** Position mapping, independent of optional lifetime. */
    using layout_type = level_layout;
    /** Caller-owned optional slots shared by both append-only representations. */
    using store_type = std::span<std::optional<T>>;
    /** An explicit callback is supplied at the call site. */
    using reduction_type =
        std::conditional_t<std::same_as<Rules, external_reduction<T>>, void, Rules>;
};
}  // namespace detail

/**
 Append leaves while keeping one commitment per occupied binary level.

 Supply a stable optional array using `storage_for<required_levels(n)>`.
 Iteration returns completed subtrees from left to right. Thirteen leaves
 retain three values, covering eight, four and one inputs. A successful edit
 invalidates iterators. A root query preserves all levels.

 @tparam T Commitment held at a completed level.
 @tparam Options Reduction, counter and compatible structural settings.
 @note This alias fixes the reduced representation. Use `basic_mmr` for postorder history.
*/
template <class T, class... Options>
    requires(detail::tree_option<Options> && ...) &&
                detail::configuration<detail::tree_pack<Options...>, binary_topology, subtree_roots,
                                      append_only>
using basic_incremental_tree = detail::selected_tree<T, Options...>::type;
}  // namespace webcpp::intrusive

#endif
