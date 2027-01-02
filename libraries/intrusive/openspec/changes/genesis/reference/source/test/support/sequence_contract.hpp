// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TEST_SEQUENCE_CONTRACT_HPP
#define WEBCPP_TEST_SEQUENCE_CONTRACT_HPP

#include <concepts>
#include <iterator>
#include <ranges>
#include <type_traits>

namespace webcpp::test {
// ELM-001. A projection can return a position by value. Check the actual
// reference and value independently instead of assuming reference is T&.
template <class Range, class Iter, class Value, class Ref>
concept sequence_side =
    std::ranges::forward_range<Range> && std::ranges::common_range<Range> &&
    std::ranges::sized_range<Range> && std::same_as<Iter, std::ranges::iterator_t<Range>> &&
    std::same_as<Value, std::ranges::range_value_t<Range>> &&
    std::same_as<Value, std::iter_value_t<Iter>> &&
    std::same_as<Value, typename std::iterator_traits<Iter>::value_type> &&
    std::same_as<Ref, std::ranges::range_reference_t<Range>> &&
    std::same_as<Ref, std::iter_reference_t<Iter>> &&
    std::same_as<Ref, typename std::iterator_traits<Iter>::reference> &&
    std::same_as<typename Range::difference_type, std::iter_difference_t<Iter>> &&
    std::same_as<typename Range::difference_type,
                 typename std::iterator_traits<Iter>::difference_type> &&
    std::same_as<typename Range::size_type, std::ranges::range_size_t<Range>>;

template <class Tree>
concept sequence_contract =
    sequence_side<Tree, typename Tree::iterator, typename Tree::value_type,
                  typename Tree::reference> &&
    sequence_side<Tree const, typename Tree::const_iterator, typename Tree::value_type,
                  typename Tree::const_reference> &&
    std::convertible_to<typename Tree::iterator, typename Tree::const_iterator> &&
    requires(Tree& mutable_tree, Tree const& const_tree) {
        { const_tree.cbegin() } -> std::same_as<typename Tree::const_iterator>;
        { const_tree.cend() } -> std::same_as<typename Tree::const_iterator>;
        { mutable_tree.begin() == const_tree.cend() } -> std::convertible_to<bool>;
    };

template <class Tree>
concept reverse_contract =
    std::ranges::bidirectional_range<Tree const> &&
    requires(Tree& mutable_tree, Tree const& const_tree) {
        { mutable_tree.rbegin() } -> std::same_as<typename Tree::reverse_iterator>;
        { mutable_tree.rend() } -> std::same_as<typename Tree::reverse_iterator>;
        { const_tree.rbegin() } -> std::same_as<typename Tree::const_reverse_iterator>;
        { const_tree.rend() } -> std::same_as<typename Tree::const_reverse_iterator>;
        { *mutable_tree.rbegin() } -> std::same_as<typename Tree::reference>;
        { *const_tree.rbegin() } -> std::same_as<typename Tree::const_reference>;
        requires std::same_as<typename Tree::value_type,
                              std::iter_value_t<typename Tree::const_reverse_iterator>>;
    };
}  // namespace webcpp::test
#endif
