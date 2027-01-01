// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Configure a caller-managed tree by its independent capabilities. */
#ifndef WEBCPP_INTRUSIVE_BASIC_TREE_HPP
#define WEBCPP_INTRUSIVE_BASIC_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/trees/make_tree.hpp>

namespace webcpp::intrusive {
/**
 Choose a tree by topology, retained records, growth and physical storage.

 The default accepts sequential inputs and keeps completed roots by height.
 Select `materialization<all_nodes>` to retain the full fixed tree. Add
 `growth<append_only>` to keep an append history in postorder. For a key
 space select `topology<binary_trie>` and supply sparse empty and parent rules.
 The type borrows its records. The caller owns their lifetime and synchronization.

 @tparam T Commitment stored in a node.
 @tparam Options Named settings resolved by `make_tree` before a binding is constructed.
*/
template <class T, class... Options>
using basic_tree = make_tree<T, Options...>::type;
}  // namespace webcpp::intrusive

#endif
