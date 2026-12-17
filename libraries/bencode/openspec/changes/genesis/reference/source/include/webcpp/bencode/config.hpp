// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_CONFIG_HPP
#define WEBCPP_BENCODE_CONFIG_HPP

#include <webcpp/config.hpp>

#if !defined(WEBCPP_HAS_EXCEPTIONS) && !defined(WEBCPP_BENCODE_NO_EXCEPTIONS)
/** Suppress exception-dependent operations in Bencode. */
#define WEBCPP_BENCODE_NO_EXCEPTIONS
#endif

#endif  // WEBCPP_BENCODE_CONFIG_HPP
