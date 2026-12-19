// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: BSON element names are text, so a map needs std::string keys.
#include <webcpp/bson.hpp>

#include <map>

int main() {
    std::map<int, int> out;
    boost::system::error_code ec;
    std::byte const input[5] = {std::byte{5}};
    webcpp::bson::parse_into(out, webcpp::bson::byte_view(input), ec);
    return ec ? 0 : 1;
}
