// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_EXAMPLES_CT_CONSISTENCY_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_CT_CONSISTENCY_HPP
#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/ct/frontier.hpp>

namespace webcpp::intrusive::examples::ct {
/// Combine the children of a log node for the consistency proof algorithms.
[[nodiscard]] inline auto parent(rfc9162::value_type const& left_child,
                                 rfc9162::value_type const& right_child) {
    return rfc9162{}.parent(0, left_child, right_child);
}
}  // namespace webcpp::intrusive::examples::ct
#endif
