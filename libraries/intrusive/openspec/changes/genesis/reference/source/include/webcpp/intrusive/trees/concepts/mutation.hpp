// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Minimum access needed by ordered extension, replacement and keyed removal. */
#ifndef WEBCPP_INTRUSIVE_TREES_CONCEPTS_MUTATION_HPP
#define WEBCPP_INTRUSIVE_TREES_CONCEPTS_MUTATION_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/frontier_traits.hpp>

#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace webcpp::intrusive::trees {
namespace detail {
/** A signature for detecting explicit postorder insertion without evaluating a callback. */
template <class T>
using parent_function = boost::system::result<T> (*)(std::uint64_t, T const&, T const&);
}  // namespace detail

/**
 Extend an ordered sequence using a level table or a postorder append operation.

 A level table publishes a successful carry atomically. A postorder binding
 instead accepts a ready value and an explicit parent. A failed insertion must
 preserve the previous prefix. Input conversions can impose further constraints.

 @tparam Tree Mutable external state or binding.
*/
template <class Tree>
concept appendable = appendable_frontier<Tree> ||
                     requires(Tree& tree_ref, Tree::value_type next_value,
                              detail::parent_function<typename Tree::value_type> node_parent) {
                         {
                             tree_ref.append(std::move(next_value), node_parent)
                         } -> std::same_as<boost::system::result<void>>;
                     };

/**
 Replace one leaf by its ordinal and invalidate affected ancestors.

 A successful edit keeps the extent unchanged. The caller may have to recompute
 dirty nodes before observing a root.

 @tparam Tree Mutable binding with position-based replacement.
*/
template <class Tree>
concept updatable = requires(Tree& tree_ref, Tree::value_type next_value) {
    {
        tree_ref.update_leaf(std::size_t{}, std::move(next_value))
    } -> std::same_as<boost::system::result<void>>;
};

/**
 Read and remove a leaf by key with explicit scratch storage.

 The key determines a path. Erasing an absent key leaves the tree unchanged.
 A failed operation must preserve the previously published state.

 @tparam Tree Mutable keyed binding with caller-supplied update frames.
*/
template <class Tree>
concept keyed = requires(Tree& tree_ref, Tree::key_type const& leaf_key,
                         std::span<typename Tree::frame_type> work_space) {
    {
        std::as_const(tree_ref).at(leaf_key)
    } -> std::same_as<boost::system::result<typename Tree::value_type>>;
    { tree_ref.erase(leaf_key, work_space) } -> std::same_as<boost::system::result<void>>;
};
}  // namespace webcpp::intrusive::trees

#endif
