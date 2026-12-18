// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/concepts.hpp>
#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/views.hpp>

#include <cstdint>
#include <iostream>

// tag::program[]
namespace bc = webcpp::bencode;

template <bc::value_like source>
bc::result<std::uint16_t> read_port(source const& input) {
    auto number = input.try_as_integer();
    if (!number) {
        return number.error();
    }
    return number->template to<std::uint16_t>();
}

int main() {
    auto const bytes = bc::as_bytes("i6881e");
    auto owning = bc::parse(bytes);
    auto indexed = bc::views::parse_view(bytes);
    if (!owning || !indexed) {
        return 1;
    }

    auto first = read_port(*owning);
    auto second = read_port(indexed->root());
    if (!first || !second || *first != *second) {
        return 1;
    }
    std::cout << "DOM port " << *first << ", indexed port " << *second << '\n';
    return 0;
}

// end::program[]
