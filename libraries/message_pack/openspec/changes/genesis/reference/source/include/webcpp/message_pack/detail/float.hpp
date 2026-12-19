// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_DETAIL_FLOAT_HPP
#define WEBCPP_MESSAGE_PACK_DETAIL_FLOAT_HPP

#include <webcpp/message_pack/config.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace webcpp::message_pack::detail {

/** Widen binary32 bits to the binary64 bits of the same value, NaN payloads included.

    The conversion is integer arithmetic only, so it never quiets a
    signaling NaN and never depends on the floating-point environment:
    zeroes and infinities keep their sign, subnormals are normalized, and a
    NaN keeps its sign, quiet bit and payload, shifted into the wider
    fraction.
    @param bits A binary32 bit pattern.
    @return The binary64 bit pattern of the same value.
*/
[[nodiscard]] constexpr std::uint64_t widen_binary32(std::uint32_t bits) noexcept {
    auto const sign = static_cast<std::uint64_t>(bits >> 31) << 63;
    auto const exponent = (bits >> 23) & 0xffu;
    auto const fraction = static_cast<std::uint64_t>(bits & 0x7fffffu);
    if (exponent == 0xffu)
        return sign | (std::uint64_t{0x7ff} << 52) | (fraction << 29);
    if (exponent != 0)
        return sign | (static_cast<std::uint64_t>(exponent + 896) << 52) | (fraction << 29);
    if (fraction == 0)
        return sign;
    // A subnormal is fraction * 2^-149: make its highest set bit the implicit one.
    auto const top = 31 - std::countl_zero(static_cast<std::uint32_t>(fraction));
    auto const rest = fraction & ((std::uint64_t{1} << top) - 1);
    return sign | (static_cast<std::uint64_t>(top + 874) << 52) | (rest << (52 - top));
}

/** The binary32 bits of a double that binary32 represents exactly, if any.

    Signed zeroes and infinities narrow. A NaN narrows only when the low 29
    bits of its payload are zero, keeping sign, quiet bit and payload. A
    finite value outside the binary32 range is refused before any
    conversion, which would otherwise be undefined.
    @param value A binary64 value.
    @param out Receives the binary32 bits on success.
    @return True when narrowing loses nothing.
*/
[[nodiscard]] inline bool narrow_exactly(double value, std::uint32_t& out) noexcept {
    auto const bits = std::bit_cast<std::uint64_t>(value);
    auto const sign = static_cast<std::uint32_t>(bits >> 63) << 31;
    if (std::isnan(value)) {
        if ((bits & 0x1fffffffULL) != 0)
            return false;
        out = sign | 0x7f800000u | static_cast<std::uint32_t>((bits >> 29) & 0x7fffffULL);
        return true;
    }
    if (std::isfinite(value) && std::fabs(value) > (std::numeric_limits<float>::max)())
        return false;
    auto const narrow = static_cast<float>(value);
    if (static_cast<double>(narrow) != value)
        return false;
    out = std::bit_cast<std::uint32_t>(narrow);
    return true;
}

}  // namespace webcpp::message_pack::detail

#endif  // WEBCPP_MESSAGE_PACK_DETAIL_FLOAT_HPP
