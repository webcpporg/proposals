// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Detect independent key access, update and prefix operations. */
#ifndef WEBCPP_INTRUSIVE_TREES_CONCEPTS_KEY_HPP
#define WEBCPP_INTRUSIVE_TREES_CONCEPTS_KEY_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/trees/concepts/traversal.hpp>

#include <boost/system/result.hpp>
#include <concepts>
#include <ranges>
#include <span>

namespace webcpp::intrusive::trees {
namespace detail {
/** Checked commitment lookup can distinguish an invalid key from a miss. */
template <class Tree>
concept checked_lookup = requires(Tree const& tree_ref, Tree::key_type const& input_key) {
    { tree_ref.at(input_key) } -> std::same_as<boost::system::result<stored_value_t<Tree>>>;
};
/** Scratch belongs to the caller. */
template <class Tree>
concept framed_erase = requires(Tree& tree_ref, Tree::key_type const& input_key,
                                std::span<typename Tree::frame_type> work_space) {
    { tree_ref.erase(input_key, work_space) } -> std::same_as<boost::system::result<void>>;
};
}  // namespace detail
/**
 Find a borrowed record by exact key.

 A miss returns null.

 Keep records alive while a returned pointer is used.

 @tparam Tree Read-only record index.
*/
template <class Tree>
concept key_findable = requires(Tree const& tree_ref, Tree::key_type const& input_key) {
    { tree_ref.find(input_key) } -> std::same_as<stored_value_t<Tree> const*>;
};
/**
 Observe a record or a checked commitment without modifying the index.

 A pointer miss and a checked failure retain the semantics of the underlying query.

 @tparam Tree Binding with a key type and a value type.
*/
template <class Tree>
concept key_readable = key_findable<Tree> || detail::checked_lookup<Tree>;
/**
 Remove a key directly or with explicit update frames.

 Failure preserves membership.

 An absent key cannot invalidate an existing path.

 @tparam Tree Mutable binding.
*/
template <class Tree>
concept key_erasable =
    detail::framed_erase<Tree> || requires(Tree& tree_ref, Tree::key_type const& input_key) {
        requires std::same_as<decltype(tree_ref.erase(input_key)), bool> ||
                     std::same_as<decltype(tree_ref.erase(input_key)), boost::system::result<void>>;
    };
/**
 Insert a borrowed record or publish a commitment with caller scratch.

 A failed reservation leaves earlier associations unchanged.

 @tparam Tree Mutable keyed binding.
*/
template <class Tree>
concept key_insertable =
    requires(Tree& tree_ref, Tree::key_type const& input_key, stored_value_t<Tree>& next_value) {
        { tree_ref.insert(input_key, next_value) } -> std::same_as<boost::system::result<void>>;
    } || requires(Tree& tree_ref, Tree::key_type const& input_key,
                  stored_value_t<Tree> const& next_value,
                  std::span<typename Tree::frame_type> work_space) {
        {
            tree_ref.insert_or_assign(input_key, next_value, work_space)
        } -> std::same_as<boost::system::result<void>>;
    };
/**
 Enumerate records whose keys start with the query.

 An empty query selects all records. The binding determines the order.

 @tparam Tree Binding providing a descendant range.
*/
template <class Tree>
concept prefix_searchable = requires(Tree const& tree_ref, Tree::key_type const& input_key) {
    { tree_ref.prefix_range(input_key) } -> std::ranges::input_range;
};
/**
 Return the borrowed record at the longest stored prefix or null.

 An exact terminal wins over all shorter terminal prefixes.

 @tparam Tree Binding supporting longest match.
*/
template <class Tree>
concept longest_prefix_searchable =
    requires(Tree const& tree_ref, Tree::key_type const& input_key) {
        { tree_ref.longest_prefix(input_key) } -> std::same_as<stored_value_t<Tree> const*>;
    };
/**
 Enumerate records whose keys are prefixes of the query.

 Include an exact terminal and each shorter terminal at most once.

 @tparam Tree Binding providing a terminal ancestor range.
*/
template <class Tree>
concept prefix_enumerable = requires(Tree const& tree_ref, Tree::key_type const& input_key) {
    { tree_ref.common_prefixes(input_key) } -> std::ranges::input_range;
};
}  // namespace webcpp::intrusive::trees
#endif
