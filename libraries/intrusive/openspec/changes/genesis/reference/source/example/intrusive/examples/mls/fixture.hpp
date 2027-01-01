// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_EXAMPLES_MLS_FIXTURE_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_MLS_FIXTURE_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/mls/tree.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace example::mls {
/// Convert a public field to lowercase hexadecimal for display.
[[nodiscard]] inline std::string hex(std::span<std::uint8_t const> input_bytes) {
    constexpr char hex_digits[] = "0123456789abcdef";
    std::string hex_text;
    for (auto byte_value : input_bytes) {
        hex_text += hex_digits[byte_value >> 4];
        hex_text += hex_digits[byte_value & 15];
    }
    return hex_text;
}

/// Decode the vector driver's hexadecimal notation, where a dash denotes a blank.
[[nodiscard]] inline bool decode(std::string_view hex_text,
                                 webcpp::intrusive::examples::mls::bytes& output_bytes) {
    output_bytes.clear();
    if (hex_text == "-")
        return true;
    if (hex_text.size() % 2)
        return false;
    constexpr std::string_view hex_digits = "0123456789abcdef";
    for (std::size_t byte_id = 0; byte_id < hex_text.size(); byte_id += 2) {
        auto high_digit = hex_digits.find(hex_text[byte_id]);
        auto low_digit = hex_digits.find(hex_text[byte_id + 1]);
        if (high_digit >= 16 || low_digit >= 16)
            return false;
        output_bytes.push_back(static_cast<std::uint8_t>(high_digit * 16 + low_digit));
    }
    return true;
}

}  // namespace example::mls
#endif
