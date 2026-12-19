// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_CONFIG_HPP
#define WEBCPP_MESSAGE_PACK_CONFIG_HPP

#include <webcpp/config.hpp>

#ifdef __MRDOCS__
/** Suppress the throwing convenience operations of MessagePack.

    Defined when webcpp has no exceptions, or by the developer alone. Every
    operation reports data and configuration errors as values in both
    builds; only the convenience overloads that throw on failure depend on
    this switch.
*/
#define WEBCPP_MESSAGE_PACK_NO_EXCEPTIONS
#undef WEBCPP_MESSAGE_PACK_NO_EXCEPTIONS
#endif

#if !defined(WEBCPP_HAS_EXCEPTIONS) && !defined(WEBCPP_MESSAGE_PACK_NO_EXCEPTIONS)
#define WEBCPP_MESSAGE_PACK_NO_EXCEPTIONS
#endif

#endif  // WEBCPP_MESSAGE_PACK_CONFIG_HPP
