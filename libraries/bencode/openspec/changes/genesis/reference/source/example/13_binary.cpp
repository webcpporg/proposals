// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serialize.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>
#include <iterator>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    std::array<std::byte, 256> input{};
    for (std::size_t i = 0; i < input.size(); ++i) {
        input[i] = static_cast<std::byte>(i);
    }

    bc::value const blob{bc::byte_string{input}};
    bc::bytes wire;
    auto written = bc::serialize(blob, std::back_inserter(wire));
    if (!written) {
        return 1;
    }
    auto decoded = bc::parse(wire);
    if (!decoded || !decoded->is_byte_string()) {
        return 1;
    }
    auto data = decoded->if_byte_string()->view();
    if (!std::ranges::equal(input, data)) {
        return 1;
    }
    std::cout << "Preserved all " << data.size() << " octets in " << wire.size()
              << " encoded bytes\n";
    return 0;
}

// end::program[]
