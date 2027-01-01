// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Bind one Merkle construction independently of its provider. */
#ifndef WEBCPP_INTRUSIVE_MERKLE_FRONTIER_HPP
#define WEBCPP_INTRUSIVE_MERKLE_FRONTIER_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>

namespace webcpp::intrusive::merkle {
/**
    Selects a frontier whose commitments and operations come from one rule set.

    Use this alias when the application already has a type that describes
    its construction. The alias takes the stored commitment type from
    `Rules::value_type` and applies `frontier_traits<Rules>` last. A count
    option such as `boost::intrusive::size_type<std::uint64_t>` still takes
    effect. There is no additional container or run-time dispatch.

    Allocate the selected type's `storage_for<required_levels(n)>` for a
    known maximum of `n` leaves. Construct the binding with the array and,
    for stateful rules, a rule instance. The caller keeps the slots stable
    and exclusive throughout the binding's lifetime.

    Append records with `append_range` and a projection. The rules convert
    the selected leaf when needed and combine ordered children. With five
    leaves the live roots cover four leaves and one leaf. Inspect both with
    `roots()`, or call `root()` when the rules also model `root_reduction`.
    A root query preserves both peaks for the next append.

    @tparam Rules Bound reduction with a commitment type and an ordered parent.
    @tparam Options Additional frontier options, resolved before the named rules.
    @note The storage, failure and iterator guarantees are those of
    `basic_frontier`. A successful append invalidates existing iterators.
*/
template <class Rules, class... Options>
using frontier =
    webcpp::intrusive::frontier<typename Rules::value_type, Options..., frontier_traits<Rules>>;
}  // namespace webcpp::intrusive::merkle
#endif
