// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serializer.hpp>

#include <array>
#include <cstddef>
#include <iostream>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    auto document = bc::parse(bc::as_bytes("d4:name7:example4:sizei1024ee"));
    if (!document) {
        return 1;
    }
    bc::serializer writer;
    if (!writer.reset(*document)) {
        return 1;
    }

    // Each read may split a length, a payload or a number. Use the bytes
    // before reusing the same array, and leave the source unchanged.
    std::array<std::byte, 3> chunk{};
    while (!writer.done()) {
        auto count = writer.read(chunk);
        if (!count || *count == 0 || *count > chunk.size()) {
            return 1;
        }
        auto part = bc::bytes_view{chunk}.first(*count);
        std::cout << bc::as_text(part);
        if (!std::cout) {
            return 1;
        }
    }
    std::cout << '\n';
    return 0;
}

// end::program[]
