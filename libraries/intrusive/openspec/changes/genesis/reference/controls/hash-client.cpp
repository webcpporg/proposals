// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <cstdint>
#include <webcpp/hash/digest.hpp>
#include <webcpp/hash/kdf.hpp>

int main() {
    constexpr std::array<std::uint8_t, 3> input_bytes{97, 98, 99};
    std::array<std::uint8_t, 32> output_bytes{};
    auto answer =
        webcpp::hash::digest_of<webcpp::hash::digests::sha2_256>(output_bytes, input_bytes);
    return answer && output_bytes[0] == 0xba && output_bytes[31] == 0xad ? 0 : 1;
}
