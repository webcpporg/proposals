// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_TOOLS_JSON_SCHEMA_POT_HPP
#define WEBCPP_TOOLS_JSON_SCHEMA_POT_HPP

#include <webcpp/json_schema/output/messages.hpp>

#include <ostream>

namespace webcpp::tools {

/**
 Writes the catalogue of json_schema's messages, the domain `webcpp_json_schema`.

 One entry per error kind: its context is the kind's name and its `msgid` the English template.
 The templates hold no quote and no backslash, which messages_test checks, so nothing is
 escaped.

 @param out Where the catalogue goes.
*/
inline void write_pot(std::ostream& out) {
    out << "# Copyright (c) 2026 WebCpp.org\n"
           "#\n"
           "# Distributed under the Boost Software License, Version 1.0. (See\n"
           "# accompanying file LICENSE_1_0.txt or copy at\n"
           "# https://www.boost.org/LICENSE_1_0.txt)\n"
           "#\n"
           "# The messages of webcpp::json_schema, domain webcpp_json_schema. Printed by\n"
           "# tools/make_pot.cpp from output/messages.hpp; never edited by hand.\n"
           "msgid \"\"\n"
           "msgstr \"\"\n"
           "\"Content-Type: text/plain; charset=UTF-8\\n\"\n";
    for (const auto& m : webcpp::json_schema::detail::message_table()) {
        out << "\nmsgctxt \"" << m.name << "\"\nmsgid \"" << m.text << "\"\nmsgstr \"\"\n";
    }
}

}  // namespace webcpp::tools

#endif  // WEBCPP_TOOLS_JSON_SCHEMA_POT_HPP
