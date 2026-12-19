// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_DATA_FORMATS_BENCODE_HPP
#define WEBCPP_DATA_FORMATS_BENCODE_HPP

#include <webcpp/data_formats/config.hpp>

#include <webcpp/bencode.hpp>

namespace webcpp::data_formats {

/** The bencode library under the data_formats family spelling.

    A namespace alias: every symbol keeps its single owner, ::webcpp::bencode.
    Argument-dependent lookup, specializations and diagnostics name the owner.
    An alias cannot be reopened: declare specializations with a qualified
    name, for example through this alias, never by reopening the namespace.
*/
namespace bencode = ::webcpp::bencode;

}  // namespace webcpp::data_formats

#endif  // WEBCPP_DATA_FORMATS_BENCODE_HPP
