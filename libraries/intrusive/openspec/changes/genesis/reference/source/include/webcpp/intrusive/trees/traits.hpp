// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Resolve independent structural dimensions before selecting a binding. */
#ifndef WEBCPP_INTRUSIVE_TREES_TRAITS_HPP
#define WEBCPP_INTRUSIVE_TREES_TRAITS_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/trees/concepts.hpp>
#include <webcpp/intrusive/trees/operations.hpp>
#include <webcpp/intrusive/trees/options.hpp>

#include <boost/intrusive/options.hpp>
#include <boost/intrusive/pack_options.hpp>
#include <concepts>
#include <cstddef>
#include <optional>
#include <type_traits>
#include <utility>

namespace webcpp::intrusive {
namespace detail {
/** Information supplied by the representation that owns each operation. */
template <class Tree>
struct tree_model;

/** Distinguish a dependent default from an explicit, possibly invalid, void option. */
struct inferred {};

/** Resolve dependent choices after the last occurrence of a setting. */
template <class Explicit, class Default>
using effective_choice = std::conditional_t<std::same_as<Explicit, inferred>, Default, Explicit>;

/** Initial state of the Boost.Intrusive option fold. */
struct tree_defaults {
    /** Consecutive left and right children by default. */
    using topology_type = binary_topology;
    /** Retention follows the chosen topology. */
    using materialization_type = inferred;
    /** The normal mutation protocol follows retention. */
    using growth_type = inferred;
    /** Logical addressing is independent of field placement. */
    using layout_type = inferred;
    /** Physical state follows the final logical configuration. */
    using storage_type = inferred;
    /** Only an incremental binding accepts a bound reduction. */
    using traits_type = inferred;
    /** Only a level table has independently selectable count width. */
    using size_type = inferred;
    /** Optional bit accessor. */
    using path_type = inferred;
    /** Optional projection for record insertion. */
    using key_of_value = inferred;
};

/** Recognize only the options consumed by the common selector. */
template <class Option>
inline constexpr bool common_option = false;

/** Selection of one structural dimension. */
template <class Choice>
inline constexpr bool common_option<topology<Choice>> = true;

/** Selection of one structural dimension. */
template <class Choice>
inline constexpr bool common_option<materialization<Choice>> = true;

/** Selection of one structural dimension. */
template <class Choice>
inline constexpr bool common_option<growth<Choice>> = true;

/** Selection of one structural dimension. */
template <class Choice>
inline constexpr bool common_option<storage<Choice>> = true;

/** Select the rule for finding a logical record. */
template <class Choice>
inline constexpr bool common_option<node_layout<Choice>> = true;

/** Translate only legacy address markers before packing the independent dimensions. */
template <class Option>
struct normalized_option {
    /** Preserve the spelling of every other option. */
    using type = Option;
};

/** Keep an old layout marker from overwriting a previously selected record adapter. */
template <class Order>
    requires(std::same_as<Order, indexed_storage> || std::same_as<Order, heap_storage> ||
             std::same_as<Order, level_storage> || std::same_as<Order, postorder_storage>)
struct normalized_option<storage<Order>> {
    /** The legacy marker controls address calculation only. */
    using type = node_layout<Order>;
};

/** Additional options consumed by an individual tree family. */
template <class Option>
inline constexpr bool level_option = false;

/** Set the reduction rules of a level table. */
template <class Rules>
inline constexpr bool level_option<frontier_traits<Rules>> = true;

/** Set the independent leaf counter. */
template <class Count>
inline constexpr bool level_option<boost::intrusive::size_type<Count>> = true;

/** Recognize sparse choices even before the user includes their implementation. */
template <std::size_t Depth>
struct sparse_depth_option;
/** Named path bit order. */
template <class Bits>
struct sparse_bits_option;
/** Named parent callback. */
template <class Parent>
struct sparse_parent_option;
/** Named empty callback. */
template <class Empty>
struct sparse_empty_option;
/** Named sparse arena. */
template <class Store>
struct sparse_storage_option;
/** Classify options without instantiating the sparse binding. */
template <class Option>
inline constexpr bool keyed_option = false;

/** Forward the matching sparse option to the arena resolver. */
template <std::size_t Choice>
inline constexpr bool keyed_option<sparse_depth_option<Choice>> = true;

/** Forward the matching sparse option to the arena resolver. */
template <class Choice>
inline constexpr bool keyed_option<sparse_bits_option<Choice>> = true;

/** Forward the matching sparse option to the arena resolver. */
template <class Choice>
inline constexpr bool keyed_option<sparse_parent_option<Choice>> = true;

/** Forward the matching sparse option to the arena resolver. */
template <class Choice>
inline constexpr bool keyed_option<sparse_empty_option<Choice>> = true;

/** Forward the matching sparse option to the arena resolver. */
template <class Choice>
inline constexpr bool keyed_option<sparse_storage_option<Choice>> = true;

/** Forward the matching sparse option to the arena resolver. */
template <class Choice>
inline constexpr bool keyed_option<boost::intrusive::key_of_value<Choice>> = true;

/** Reject arbitrary types before instantiating the Boost option fold. */
template <class Option>
concept tree_option = common_option<Option> || level_option<Option> || keyed_option<Option>;

/** Pack explicit choices once, before deriving dependent defaults. */
template <class... Options>
using tree_pack =
    boost::intrusive::pack_options<tree_defaults,
                                   typename normalized_option<Options>::type...>::type;

/** Materializations that admit lookup and edit by key. */
template <class T>
inline constexpr bool keyed_materialization =
    std::same_as<T, occupied_paths> || std::same_as<T, compressed_paths>;

/** A canonical structural signature, independent of the order of option types. */
template <class Pack>
struct tree_shape {
    /** Ordered pairs or key decisions. */
    using topology_type = Pack::topology_type;
    /** Retain complete paths for a trie and completed levels otherwise. */
    using materialization_type =
        effective_choice<typename Pack::materialization_type,
                         std::conditional_t<std::same_as<topology_type, binary_trie>,
                                            occupied_paths, subtree_roots>>;
    /** Full tables have a fixed extent unless explicitly requested to grow. */
    using growth_type = effective_choice<
        typename Pack::growth_type,
        std::conditional_t<
            keyed_materialization<materialization_type>, keyed_growth,
            std::conditional_t<std::same_as<materialization_type, compact_nodes>, immutable_growth,
                               std::conditional_t<std::same_as<materialization_type, all_nodes>,
                                                  fixed_extent, append_only>>>>;
};

/** Match exactly one topology, retention and growth combination. */
template <class Pack, class Topology, class Materialization, class Growth>
concept configuration =
    std::same_as<typename tree_shape<Pack>::topology_type, Topology> &&
    std::same_as<typename tree_shape<Pack>::materialization_type, Materialization> &&
    std::same_as<typename tree_shape<Pack>::growth_type, Growth>;

/** A type only exists for a supported combination of validated settings. */
template <class T, class Pack, class... Options>
struct tree_choice {};

/** Prefix dictionaries borrow the record at its original address. */
template <class Materialization>
inline constexpr bool borrowed_record =
    std::same_as<Materialization, compressed_paths> ||
    std::same_as<Materialization, bucketed_paths> || std::same_as<Materialization, compact_nodes>;

/** Ensure that a bad option fails substitution before accessing its pack member. */
template <class T, tree_option... Options>
    requires std::is_object_v<T> && (!std::is_array_v<T>) && std::same_as<T, std::remove_cv_t<T>> &&
                 requires { sizeof(T); } && (!std::is_abstract_v<T>) &&
                 (std::move_constructible<T> ||
                  borrowed_record<typename tree_pack<Options...>::materialization_type>) &&
                 (!std::same_as<T, std::nullopt_t>) && (!std::same_as<T, std::in_place_t>)
using selected_tree = tree_choice<T, tree_pack<Options...>, Options...>;
}  // namespace detail

/**
 Inspect the canonical choices for a configured tree.

 Independent option permutations share one specialization. The representation
 supplies its topology, retention, growth, storage and reduction types. Capabilities
 are checked against expressions on the resulting type. No state is constructed.

 @tparam Tree Concrete tree binding without cv or reference qualifiers.
*/
template <class Tree>
struct tree_traits {
    /** Element of the primary sequence, such as a logical dense position. */
    using value_type = Tree::value_type;
    /** Commitment or record associated with a position. */
    using stored_type = Tree::stored_type;
    /** Logical organization of positions. */
    using topology_type = detail::tree_model<Tree>::topology_type;
    /** Records retained after publication. */
    using materialization_type = detail::tree_model<Tree>::materialization_type;
    /** Operations allowed to change the set of leaves. */
    using growth_type = detail::tree_model<Tree>::growth_type;
    /** Effective node address calculation. */
    using layout_type = detail::tree_model<Tree>::layout_type;
    /** Effective adapter, including its value and index types. */
    using store_type = detail::tree_model<Tree>::store_type;
    /** Static child or carry selection. */
    using topology_operations = trees::topology_traits<topology_type>;
    /** Static translation from positions to records. */
    using layout_operations = trees::layout_traits<layout_type>;
    /** Static operations on the backing record fields. */
    using storage_operations = trees::storage_traits<store_type>;
    /** Operations for retaining completed values. */
    using materialization_operations =
        trees::materialization_traits<materialization_type, layout_type>;
    /** Mutation protocol for the configured binding. */
    using growth_operations = trees::growth_traits<growth_type, layout_type>;
    /** Traversal for the retained sequence. */
    using traversal_operations = trees::traversal_traits<materialization_type, layout_type>;
    /** Invocation of the supplied reduction at a particular position. */
    using reduction_operations = trees::reduction_traits<layout_type>;
    /** Original layout marker for binary trees or arena for tries, kept for compatibility. */
    using storage_type = detail::tree_model<Tree>::storage_type;
    /** Bound reducer or parent operation, or void for caller-supplied parent callbacks. */
    using reduction_type = detail::tree_model<Tree>::reduction_type;
    /** Counter for the logical input extent. */
    using count_type = decltype(std::declval<Tree const&>().leaf_count());
    /** Whether the binding can be extended in order. */
    static constexpr bool supports_append = trees::appendable<Tree>;
    /** Whether both leaf and node ranges are available. */
    static constexpr bool retains_nodes = trees::materialized<Tree>;
    /** Whether the binding accepts an ordinal replacement. */
    static constexpr bool supports_update = trees::updatable<Tree>;
    /** Whether a key can be used for lookup and removal. */
    static constexpr bool supports_keys = trees::keyed<Tree>;
    /** Whether keys can be queried, including immutable indexes. */
    static constexpr bool supports_lookup = trees::key_readable<Tree>;
    /** Whether a terminal or commitment can be inserted by key. */
    static constexpr bool supports_insert = trees::key_insertable<Tree>;
    /** Whether a terminal or commitment can be removed by key. */
    static constexpr bool supports_erase = trees::key_erasable<Tree>;
    /** Whether the primary sequence supports multipass inspection. */
    static constexpr bool supports_traversal = trees::traversable<Tree>;
    /** Whether a single root can be requested without supplying further callbacks. */
    static constexpr bool has_single_root = trees::single_root<Tree>;
};
}  // namespace webcpp::intrusive

#endif
