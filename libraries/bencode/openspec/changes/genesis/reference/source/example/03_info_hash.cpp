// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/views.hpp>

#include <boost/hash2/sha1.hpp>
#include <boost/hash2/sha2.hpp>

#include <iostream>
#include <string_view>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    using namespace std::string_view_literals;
    // Hybrid torrent for a one-byte file named x containing the byte 0x78.
    auto const torrent = bc::as_bytes(
        "d8:announce21:https://example.org/a4:info"
        "d9:file treed1:xd0:d6:lengthi1e11:pieces root32:"
        "\x2d\x71\x16\x42\xb7\x26\xb0\x44\x01\x62\x7c\xa9\xfb\xac\x32\xf5"
        "\xc8\x53\x0f\xb1\x90\x3c\xc4\xdb\x02\x25\x87\x17\x92\x1a\x48\x81"
        "eee6:lengthi1e12:meta versioni2e4:name1:x12:piece lengthi16384e6:pieces20:"
        "\x11\xf6\xad\x8e\xc5\x2a\x29\x84\xab\xaa\xfd\x7c\x3b\x51\x65\x03\x78\x5c\x20\x72"
        "e12:piece layersdee"sv);

    auto index = bc::views::parse_view(torrent);
    if (!index) {
        return 1;
    }
    auto info = index->root().at("info");
    if (!info || info->kind() != bc::kind::dictionary) {
        return 1;
    }
    // Keep the input and the index alive while selecting the original subtree.
    auto original = info->encoded_bytes();
    boost::hash2::sha1_160 v1;
    boost::hash2::sha2_256 v2;
    v1.update(original.data(), original.size());
    v2.update(original.data(), original.size());
    std::cout << "v1 " << v1.result() << '\n' << "v2 " << v2.result() << '\n';
    return 0;
}

// end::program[]
