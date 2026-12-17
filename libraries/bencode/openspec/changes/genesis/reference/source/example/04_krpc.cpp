// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/serialize.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <string_view>
#include <utility>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    using namespace std::string_view_literals;
    auto const node_id = bc::as_bytes("abcdefghij0123456789"sv);
    auto const transaction = bc::as_bytes("\x00\xff"sv);
    bc::dictionary args;
    if (!args.insert(bc::byte_string{"id"}, bc::value{bc::byte_string{node_id}})) {
        return 1;
    }

    bc::dictionary query;
    if (!query.insert(bc::byte_string{"a"}, bc::value{std::move(args)}) ||
        !query.insert(bc::byte_string{"q"}, bc::value{"ping"}) ||
        !query.insert(bc::byte_string{"t"}, bc::value{bc::byte_string{transaction}}) ||
        !query.insert(bc::byte_string{"y"}, bc::value{"q"})) {
        return 1;
    }

    std::array<std::byte, 128> storage{};
    bc::value const request{std::move(query)};
    auto size = bc::serialize_into(request, storage);
    if (!size) {
        return 1;
    }
    auto datagram = bc::bytes_view{storage}.first(*size);
    std::cout << "KRPC ping, " << datagram.size() << " bytes\n";
    return 0;
}

// end::program[]
