// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Target and exception settings shared by the intrusive headers. */
#ifndef WEBCPP_INTRUSIVE_CONFIG_HPP
#define WEBCPP_INTRUSIVE_CONFIG_HPP

#include <webcpp/config.hpp>

#if !defined(WEBCPP_HAS_EXCEPTIONS) && !defined(WEBCPP_INTRUSIVE_NO_EXCEPTIONS)
/// Defined when the project disables exceptions.
#define WEBCPP_INTRUSIVE_NO_EXCEPTIONS
#endif

#endif
