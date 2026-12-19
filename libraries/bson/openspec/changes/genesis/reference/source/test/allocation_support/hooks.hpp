// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BSON_TEST_ALLOCATION_HOOKS_HPP
#define WEBCPP_BSON_TEST_ALLOCATION_HOOKS_HPP

#include <cstddef>

namespace allocation_hooks {

/** The number of global allocations since the program started. */
std::size_t count() noexcept;

}  // namespace allocation_hooks

#endif  // WEBCPP_BSON_TEST_ALLOCATION_HOOKS_HPP
