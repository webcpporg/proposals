// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serialize.hpp>

#include <iostream>
#include <string>

int main() {
    namespace bc = webcpp::bencode;
    std::string line;
    while (std::getline(std::cin, line)) {
        auto obj = bc::parse(bc::as_bytes(line));
        if (!obj) {
            std::cout << "reject " << bc::make_error_code(obj.error().code).message() << '\n';
            continue;
        }
        auto bytes = bc::serialize(*obj);
        if (!bytes)
            return 2;
        std::cout << "accept " << bc::as_text(*bytes) << '\n';
    }
}
