// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Map named tree options to a concrete binding and its traits. */
#ifndef WEBCPP_INTRUSIVE_TREES_MAKE_TREE_HPP
#define WEBCPP_INTRUSIVE_TREES_MAKE_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/bucket_tree.hpp>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>
#include <webcpp/intrusive/dense_tree.hpp>
#include <webcpp/intrusive/incremental_tree.hpp>
#include <webcpp/intrusive/mmr_tree.hpp>
#include <webcpp/intrusive/radix_tree.hpp>
#include <webcpp/intrusive/sparse_tree.hpp>
#include <webcpp/intrusive/succinct.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

namespace webcpp::intrusive {
/**
 Resolve explicit tree options and dependent defaults at compile time.

 For an incompatible choice this template has no nested `type`. Use a dependent
 requirement to test a configuration without constructing any records.

 @tparam T Commitment stored by the binding.
 @tparam Options Named options. The final selection of each setting wins.
*/
template <class T, class... Options>
struct make_tree {};

/**
 Select exactly one supported representation.

 The type contains no option list, runtime representation tag or dispatch
 object. Reordering independent choices preserves identity.

 @tparam T Commitment stored by the binding.
 @tparam Options Compatible tree options.
*/
template <class T, class... Options>
    requires requires { typename detail::selected_tree<T, Options...>::type; }
struct make_tree<T, Options...> {
    /** Canonical binding, identical to the corresponding convenience alias. */
    using type = detail::selected_tree<T, Options...>::type;
    /** Effective choices and capabilities, without any runtime state. */
    using traits_type = tree_traits<type>;
};
}  // namespace webcpp::intrusive

#endif
