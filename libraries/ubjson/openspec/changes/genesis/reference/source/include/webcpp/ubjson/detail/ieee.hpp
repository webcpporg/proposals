// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_UBJSON_DETAIL_IEEE_HPP
#define WEBCPP_UBJSON_DETAIL_IEEE_HPP

#include <webcpp/ubjson/config.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace webcpp::ubjson::detail {

/** Widen binary32 bits to binary64 bits without changing the value.

    Finite values convert exactly. Infinities keep their sign, and a NaN
    keeps its sign, its quiet bit and its payload, shifted into the wider
    fraction; no hardware conversion is involved, so a signaling NaN stays
    signaling.
    @param bits The binary32 pattern.
    @return The binary64 pattern of the same value.
*/
[[nodiscard]] inline std::uint64_t widen_binary32(std::uint32_t bits) noexcept {
    auto const exponent = (bits >> 23) & 0xffU;
    if (exponent == 0xffU) {
        auto const sign = static_cast<std::uint64_t>(bits >> 31) << 63;
        auto const fraction = static_cast<std::uint64_t>(bits & 0x7fffffU) << 29;
        return sign | (std::uint64_t{0x7ff} << 52) | fraction;
    }
    return std::bit_cast<std::uint64_t>(static_cast<double>(std::bit_cast<float>(bits)));
}

/** Narrow binary64 bits to binary32 bits only when nothing is lost.

    A finite value narrows when float holds it exactly, signed zero
    included. An infinity narrows. A NaN narrows when its payload fits the
    narrower fraction. Out-of-range values are refused before any
    conversion, so no undefined floating conversion happens.
    @param bits The binary64 pattern.
    @return The binary32 pattern, or nothing when narrowing would change the value.
*/
[[nodiscard]] inline std::optional<std::uint32_t> exact_binary32(std::uint64_t bits) noexcept {
    auto const exponent = (bits >> 52) & 0x7ffU;
    if (exponent == 0x7ffU) {
        auto const fraction = bits & ((std::uint64_t{1} << 52) - 1);
        if ((fraction & ((std::uint64_t{1} << 29) - 1)) != 0)
            return std::nullopt;
        auto const sign = static_cast<std::uint32_t>(bits >> 63) << 31;
        return sign | 0x7f800000U | static_cast<std::uint32_t>(fraction >> 29);
    }
    auto const value = std::bit_cast<double>(bits);
    if (std::fabs(value) > static_cast<double>((std::numeric_limits<float>::max)()))
        return std::nullopt;
    auto const narrow = static_cast<float>(value);
    if (static_cast<double>(narrow) != value)
        return std::nullopt;
    return std::bit_cast<std::uint32_t>(narrow);
}

}  // namespace webcpp::ubjson::detail

#endif  // WEBCPP_UBJSON_DETAIL_IEEE_HPP
