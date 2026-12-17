// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode.hpp>

#include <iostream>
#include <string_view>
#include <utility>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    using namespace std::string_view_literals;
    // SHA-1 of a single piece containing 1,024 zero bytes.
    auto const pieces = bc::as_bytes(
        "\x60\xca\xcb\xf3\xd7\x2e\x1e\x78\x34\x20\x3d\xa6\x08\x03\x7b\x1b\xf8\x3b\x40\xe8"sv);

    bc::dictionary info;
    if (!info.insert(bc::byte_string{"name"}, bc::value{"example"}) ||
        !info.insert(bc::byte_string{"pieces"}, bc::value{bc::byte_string{pieces}}) ||
        !info.insert(bc::byte_string{"length"}, bc::value{1024}) ||
        !info.insert(bc::byte_string{"piece length"}, bc::value{16384})) {
        return 1;
    }

    bc::value const document{std::move(info)};
    auto encoded = bc::serialize(document);
    if (!encoded || !bc::validate_canonical(*encoded)) {
        return 1;
    }
    std::cout << "Canonical info dictionary, " << encoded->size() << " bytes\n";
    return 0;
}

// end::program[]
