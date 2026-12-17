// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/parse.hpp>

#include <iostream>
#include <string_view>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    using namespace std::string_view_literals;
    auto const torrent = bc::as_bytes(
        "d8:announce21:https://example.org/a4:info"
        "d6:lengthi1e4:name1:x12:piece lengthi16384e6:pieces20:"
        "\x11\xf6\xad\x8e\xc5\x2a\x29\x84\xab\xaa\xfd\x7c\x3b\x51\x65\x03\x78\x5c\x20\x72"
        "ee"sv);
    auto document = bc::parse(torrent);
    if (!document) {
        std::cerr << "Invalid document at byte " << document.error().offset.value << '\n';
        return 1;
    }
    auto root = document->try_as_dictionary();
    if (!root) {
        return 1;
    }
    auto info = root->at("info");
    if (!info || !info->is_dictionary()) {
        return 1;
    }
    auto name = info->if_dictionary()->at("name");
    if (!name || !name->is_byte_string()) {
        return 1;
    }
    // The fixture's display name is known ASCII. Keep the piece hashes binary.
    std::cout << "File " << bc::as_text(name->if_byte_string()->view()) << '\n';
    return 0;
}

// end::program[]
