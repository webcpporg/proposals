// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Replace an incremental prefix without evaluating its final root. */
#ifndef WEBCPP_INTRUSIVE_ALGORITHM_ASSIGN_RANGE_HPP
#define WEBCPP_INTRUSIVE_ALGORITHM_ASSIGN_RANGE_HPP

#include <webcpp/intrusive/config.hpp>

#include <boost/system/result.hpp>
#include <utility>
#include <webcpp/intrusive/algorithm/append.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>

namespace webcpp::intrusive {
/**
    Replaces a frontier's current prefix in a single pass without finalizing it.

    Use this operation to reuse an existing table for a new sequence. For
    bound rules, pass a range or an iterator and sentinel. For explicit rules,
    also pass the ordered parent operation after the input. Either form accepts
    an optional final projection, such as a pointer to a record member.

    The reset happens before the first append, even for empty input. It
    invalidates all old iterators and references and preserves the table
    capacity. A later failure retains the successful part of the replacement.
    If the original prefix must survive a failure, build in a separate table.

    @tparam State Writable frontier whose selected table can be cleared.
    @tparam Args Arguments accepted by the matching `append_range` overload.
    @param open_roots Destination to clear and refill.
    @param input_args Ordered input, explicit parent when required and optional projection.
    @pre The source and any data used by the projection are disjoint from
    the slots that will be cleared.
    @return Success or the first append error. No closing operation is called.
    @note One table reset followed by linear work in the attempted leaves and
    the cost of the user operations. The algorithm uses constant extra storage.
*/
template <resettable_frontier State, class... Args>
    requires requires(State& state_ref, Args&&... range_args) {
        webcpp::intrusive::append_range(state_ref, std::forward<Args>(range_args)...);
    }
[[nodiscard]] boost::system::result<void> assign_range(State& open_roots, Args&&... input_args) {
    frontier_access<State>::access(open_roots).clear();
    return webcpp::intrusive::append_range(open_roots, std::forward<Args>(input_args)...);
}
}  // namespace webcpp::intrusive
#endif
