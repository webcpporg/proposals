// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Named choices for caller-managed trees. */
#ifndef WEBCPP_INTRUSIVE_TREES_OPTIONS_HPP
#define WEBCPP_INTRUSIVE_TREES_OPTIONS_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/trees/operations.hpp>

namespace webcpp::intrusive {
namespace detail {
/// Select the key orientation.
template <class Bits>
struct sparse_bits_option {
    /// Extend the previously resolved options.
    template <class Base>
    struct pack : Base {
        /// Selected key orientation.
        using path_type = Bits;
    };
};

}  // namespace detail

/** Select the key type and root-first decision function.

    Depth zero is the first decision from the root. Use the same operation for editing and
    for independent verification. A commitment visits low bits first by default. A record index
   starts at the high bit.

    @tparam Bits Bit reader taking a key and depth. A commitment reader also supplies key_type.
*/
template <class Bits>
using sparse_bits = detail::sparse_bits_option<Bits>;

/**
 Select the interpretation of child positions.

 The last option of this kind wins. Compatibility is checked on the resolved settings.

 @tparam Choice Type naming the interpretation of child positions.
*/
template <class Choice>
struct topology {
    /**
      Preserve earlier options and replace this setting.

      @tparam Base Previous settings in declaration order.
    */
    template <class Base>
    struct pack : Base {
        /** Selected type for this dimension. */
        using topology_type = Choice;
    };
};

/**
 Select which records survive a successful operation.

 The last option of this kind wins. Compatibility is checked on the resolved settings.

 @tparam Choice Type naming which records survive a successful operation.
*/
template <class Choice>
struct materialization {
    /**
      Preserve earlier options and replace this setting.

      @tparam Base Previous settings in declaration order.
    */
    template <class Base>
    struct pack : Base {
        /** Selected type for this dimension. */
        using materialization_type = Choice;
    };
};

/**
 Select the permitted changes to the set of leaves.

 The last option of this kind wins. Compatibility is checked on the resolved settings.

 @tparam Choice Type naming the permitted changes to the set of leaves.
*/
template <class Choice>
struct growth {
    /**
      Preserve earlier options and replace this setting.

      @tparam Base Previous settings in declaration order.
    */
    template <class Base>
    struct pack : Base {
        /** Selected type for this dimension. */
        using growth_type = Choice;
    };
};

/**
 Select the mapping from a logical node to a slot or link.

 The last option of this kind wins. Compatibility is checked on the resolved settings.

 @tparam Choice Type naming the mapping from a logical node to a slot or link.
*/
template <class Choice>
struct node_layout {
    /**
      Preserve earlier options and replace this setting.

      @tparam Base Previous settings in declaration order.
    */
    template <class Base>
    struct pack : Base {
        /** Selected type for this dimension. */
        using layout_type = Choice;
    };
};

/**
 Select the adapter for caller-owned records.

 The last adapter wins. For compatibility, the four original storage markers
 set only the node layout. Prefer an explicit `node_layout` for new code.

 @tparam Choice Type naming the adapter for caller-owned records.
*/
template <class Choice>
struct storage {
    /**
      Preserve earlier options and replace this setting.

      @tparam Base Previous settings in declaration order.
    */
    template <class Base>
    struct pack : Base {
        /** Selected type for this dimension. */
        using storage_type = Choice;
    };
};

/**
 Bind the reduction for a tree of completed subtree roots.

 This is the same setting as `frontier_traits`. A parent receives child height.
 Single-root queries also require closing and empty-prefix rules.

 @tparam Rules Reduction with a value type matching the commitment.
*/
template <class Rules>
using reduction = frontier_traits<Rules>;
}  // namespace webcpp::intrusive

#endif
