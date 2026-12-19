// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a multimap could hold the same key twice and could not report a
// repeated key on input, so it is never a destination.
#include <webcpp/ubjson/adapters/parse_into.hpp>

#include <map>
#include <string>
#include <string_view>

int main() {
    std::multimap<std::string, int> out;
    boost::system::error_code ec;
    webcpp::ubjson::parse_into(out, std::string_view{}, ec);
    return 0;
}
