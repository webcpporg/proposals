// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/basic_parser.hpp>

int main() {
    // reason: A receiver must distinguish a pause from a diagnostic.
    auto receiver = [](webcpp::bencode::event const&) { return true; };
    static_assert(sizeof(webcpp::bencode::basic_parser<decltype(receiver)>) > 0);
}
