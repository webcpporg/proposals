// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/stream_parser.hpp>

#include <array>
#include <iostream>
#include <string_view>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    // Split a sign, a decimal length and the payload. An empty chunk keeps the stream open.
    constexpr std::array<std::string_view, 7> chunks{"li-", "4",     "2e1",   "",
                                                     "0:",  "hello", "worlde"};
    bc::stream_parser parser;
    for (auto chunk : chunks) {
        auto progress = parser.write(bc::as_bytes(chunk));
        if (!progress || progress->consumed != chunk.size()) {
            return 1;
        }
    }
    auto end = parser.finish();
    if (!end || end->status != bc::parse_status::item_complete) {
        return 1;
    }
    auto document = parser.release();
    if (!document || !document->is_array()) {
        return 1;
    }
    auto first = document->if_array()->at(0);
    auto second = document->if_array()->at(1);
    if (!first || !first->is_integer() || !second || !second->is_byte_string()) {
        return 1;
    }
    std::cout << first->if_integer()->decimal() << ' '
              << bc::as_text(second->if_byte_string()->view()) << '\n';
    return 0;
}

// end::program[]
