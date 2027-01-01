// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Observation contracts independent of record layout. */
#ifndef WEBCPP_INTRUSIVE_TREES_CONCEPTS_TRAVERSAL_HPP
#define WEBCPP_INTRUSIVE_TREES_CONCEPTS_TRAVERSAL_HPP

#include <webcpp/intrusive/config.hpp>

#include <boost/system/result.hpp>
#include <concepts>
#include <ranges>

namespace webcpp::intrusive::trees {
/**
 Describe a tree binding with separate leaf and record counts.

 The count of leaves is independent of the number of elements retained.
 `empty()` agrees with a zero size. A record limit bounds the size.

 @tparam Tree Binding or external type with constant-time capacity inspection.
*/
template <class Tree>
concept readable = requires(Tree const& tree_ref) {
    { tree_ref.leaf_count() } -> std::unsigned_integral;
    { tree_ref.size() } -> std::unsigned_integral;
    { tree_ref.capacity() } -> std::unsigned_integral;
    { tree_ref.empty() } -> std::same_as<bool>;
};

/**
 Visit the primary sequence independently through copies of a const iterator.

 Its distance equals `size()`. The sequence can contain positions or references to values.
 Callers must keep the binding and backing records alive until iteration ends.

 @tparam Tree Readable binding supporting multipass traversal.
*/
template <class Tree>
concept traversable = readable<Tree> && std::ranges::forward_range<Tree const>;

/**
 Access retained leaves and nodes separately.

 Both ranges must refer to the current state and omit absent positions.
 Their elements can be physical commitments or logical positions.

 @tparam Tree Readable binding with a node range and a leaf range.
*/
template <class Tree>
concept materialized = readable<Tree> && requires(Tree const& tree_ref) {
    { tree_ref.nodes() } -> std::ranges::forward_range;
    { tree_ref.leaves() } -> std::ranges::forward_range;
};

/**
 Inspect one root without supplying additional callbacks.

 A pointer can be null for an uninitialized binding. A result can report a
 failed computation. Querying leaves the previous state available for use.

 @tparam Tree Readable binding with a single commitment observer.
*/
template <class Tree>
concept single_root = readable<Tree> && requires(Tree const& tree_ref) {
    typename Tree::value_type;
    requires std::same_as<decltype(tree_ref.root()), typename Tree::value_type const*> ||
                 std::same_as<decltype(tree_ref.root()),
                              boost::system::result<typename Tree::value_type>>;
};
}  // namespace webcpp::intrusive::trees

#endif
