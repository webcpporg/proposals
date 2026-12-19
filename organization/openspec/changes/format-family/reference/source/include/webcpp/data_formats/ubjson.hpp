// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_DATA_FORMATS_UBJSON_HPP
#define WEBCPP_DATA_FORMATS_UBJSON_HPP

#include <webcpp/data_formats/config.hpp>

#include <webcpp/ubjson.hpp>

namespace webcpp::data_formats {

/** The ubjson library under the data_formats family spelling.

    A namespace alias: every symbol keeps its single owner, ::webcpp::ubjson.
    Argument-dependent lookup, specializations and diagnostics name the owner.
    An alias cannot be reopened: declare specializations with a qualified
    name, for example through this alias, never by reopening the namespace.
*/
namespace ubjson = ::webcpp::ubjson;

}  // namespace webcpp::data_formats

#endif  // WEBCPP_DATA_FORMATS_UBJSON_HPP
