// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_EXAMPLES_SUPPORT_SEQUENCE_FIXTURE_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_SUPPORT_SEQUENCE_FIXTURE_HPP
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string_view>

namespace example {
using digest = std::array<std::uint8_t, 32>;

// Only the fixed lowercase anchors embedded in the examples are accepted here.
consteval digest from_hex(std::string_view hex_text) {
    if (hex_text.size() != 64) {
        std::abort();
    }
    constexpr std::string_view alphabet = "0123456789abcdef";
    digest raw_bytes{};
    for (std::size_t byte_index = 0; byte_index < raw_bytes.size(); ++byte_index) {
        auto const high_bits = alphabet.find(hex_text[2 * byte_index]);
        auto const low_bits = alphabet.find(hex_text[(2 * byte_index) + 1]);
        if (high_bits == std::string_view::npos || low_bits == std::string_view::npos) {
            std::abort();
        }
        raw_bytes[byte_index] = static_cast<std::uint8_t>((16 * high_bits) + low_bits);
    }
    return raw_bytes;
}
}  // namespace example
#endif
