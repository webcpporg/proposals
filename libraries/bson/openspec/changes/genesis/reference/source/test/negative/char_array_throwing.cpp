// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: without an error code too, a character array would be measured up
// to its first zero byte; the refusal is declared in both exception modes.
#include <webcpp/bson.hpp>

#include <map>
#include <string>

int main() {
    std::map<std::string, int> out;
    webcpp::bson::parse_into(out, "\x05\x00\x00\x00\x00");
    return out.empty() ? 0 : 1;
}
