// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** The base64 of `contentEncoding`: RFC 4648, section 4, checked, and decoded. */
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_BASE64_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_BASE64_HPP

#include <webcpp/json_schema/config.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>

namespace webcpp::json_schema::detail {

/** What @ref base64_values holds for a byte outside the alphabet. */
inline constexpr std::uint8_t not_base64 = 0xFF;

/** Each byte's six bits in the alphabet of RFC 4648, section 4, or @ref not_base64. */
inline constexpr std::array<std::uint8_t, 256> base64_values = [] {
    constexpr std::string_view alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::array<std::uint8_t, 256> values{};
    values.fill(not_base64);
    for (std::size_t i = 0; i < alphabet.size(); ++i) {
        values[static_cast<unsigned char>(alphabet[i])] = static_cast<std::uint8_t>(i);
    }
    return values;
}();

/**
 The characters of `text` before its padding, which is one or two `=` that end it.

 @param text The text, of a length that is a multiple of four.
 @return `text` without its padding.
*/
constexpr std::string_view without_padding(std::string_view text) noexcept {
    for (int i = 0; i < 2 && text.ends_with('='); ++i) {
        text.remove_suffix(1);
    }
    return text;
}

/**
 Whether `text` is base64, by RFC 4648, section 4: characters of its alphabet, four at a time, the
 last group padded with `=` where it stands for one byte or two; no space and no line break.

 Tip: the bits that padding leaves over are not looked at, which section 3.5 leaves to the decoder.

 @param text The text.
 @return Whether it decodes; the empty text does, to no bytes.
*/
constexpr bool is_base64(std::string_view text) noexcept {
    return text.size() % 4 == 0 && std::ranges::all_of(without_padding(text), [](char c) {
               return base64_values[static_cast<unsigned char>(c)] != not_base64;
           });
}

/**
 The bytes that `text` encodes.

 @param text The text.
 @param resource The resource of the bytes, taken once, at their size.
 @return The bytes, or nothing when @ref is_base64 refuses `text`.
 @throws std::bad_alloc When the resource throws it; without exceptions, the program ends.
*/
inline std::optional<std::pmr::string> base64_decode(std::string_view text,
                                                     std::pmr::memory_resource& resource) {
    if (!is_base64(text)) {
        return std::nullopt;
    }
    const std::string_view characters = without_padding(text);
    std::pmr::string bytes(&resource);
    bytes.reserve((characters.size() / 4 * 3) + 2);
    std::uint32_t bits = 0;
    unsigned count = 0;
    for (const char c : characters) {
        bits = (bits << 6U) | base64_values[static_cast<unsigned char>(c)];
        count += 6;
        if (count >= 8) {
            count -= 8;
            bytes.push_back(static_cast<char>((bits >> count) & 0xFFU));
        }
    }
    return bytes;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_BASE64_HPP
