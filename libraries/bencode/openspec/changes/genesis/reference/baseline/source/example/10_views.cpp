// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/views.hpp>

#include <iostream>
#include <ranges>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    auto const input = bc::as_bytes("l1:xi-42e0:i18446744073709551616ei7ee");
    auto document = bc::views::parse_view(input);
    if (!document) {
        return 1;
    }
    auto array = document->root().try_as_array();
    if (!array) {
        return 1;
    }

    // The original signed decimal spelling remains exact even above UINT64_MAX.
    auto numbers = *array | bc::views::integers | std::views::take(2) |
                   std::views::transform([](auto v) { return bc::as_text(v.payload_bytes()); });
    for (auto decimal : numbers) {
        std::cout << decimal << '\n';
    }
    return 0;
}

// end::program[]
