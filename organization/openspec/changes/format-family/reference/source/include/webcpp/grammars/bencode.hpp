// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_GRAMMARS_BENCODE_HPP
#define WEBCPP_GRAMMARS_BENCODE_HPP

#include <webcpp/grammars/config.hpp>

#include <webcpp/bencode.hpp>

namespace webcpp::grammars {

/** The bencode library under the grammars family spelling.

    A namespace alias: every symbol keeps its single owner, ::webcpp::bencode.
    Argument-dependent lookup, specializations and diagnostics name the owner.
    An alias cannot be reopened: declare specializations with a qualified
    name, for example through this alias, never by reopening the namespace.
*/
namespace bencode = ::webcpp::bencode;

}  // namespace webcpp::grammars

#endif  // WEBCPP_GRAMMARS_BENCODE_HPP
