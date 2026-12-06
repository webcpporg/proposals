// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CBOR_DETAIL_DOCUMENT_NUMBER_HPP
#define WEBCPP_CBOR_DETAIL_DOCUMENT_NUMBER_HPP
#include <array>
#include <bit>
#include <limits>
#include <optional>
#include <span>
#include <webcpp/cbor/config.hpp>
#include <webcpp/cbor/detail/numeric.hpp>
#include <webcpp/cbor/diagnostic.hpp>
#include <webcpp/document/number.hpp>
#include <webcpp/document/traits.hpp>

namespace webcpp::cbor::detail {
/** Caller-bounded little-endian decimal coefficient used before precision is known. */
struct document_coefficient {
    std::span<std::uint8_t> digits;
    std::size_t size{};

    /** Multiplies the coefficient and adds one small nonnegative value without truncation. */
    bool multiply_add(unsigned multiplier, unsigned carry) {
        for (std::size_t i = 0; i < size; ++i) {
            const auto value = static_cast<unsigned>(digits[i]) * multiplier + carry;
            digits[i] = static_cast<std::uint8_t>(value % 10);
            carry = value / 10;
        }
        while (carry != 0) {
            if (size == digits.size())
                return false;
            digits[size++] = static_cast<std::uint8_t>(carry % 10);
            carry /= 10;
        }
        return true;
    }

    /** Imports a native argument without relying on a larger integer type. */
    bool assign(std::uint64_t value) {
        size = 0;
        while (value != 0) {
            if (size == digits.size())
                return false;
            digits[size++] = static_cast<std::uint8_t>(value % 10);
            value /= 10;
        }
        return true;
    }

    /** Normalizes trailing zeros only after the complete coefficient and exponent are known. */
    std::optional<webcpp::document::decimal_digits> normalized(bool negative,
                                                               std::int64_t exponent) const {
        webcpp::document::decimal_digits result;
        if (size == 0)
            return result;
        std::size_t zeros = 0;
        while (zeros < size && digits[zeros] == 0)
            ++zeros;
        if (size - zeros > result.digits.size())
            return {};
        if (size > static_cast<std::size_t>((std::numeric_limits<std::int64_t>::max)()))
            return {};
        if (exponent > (std::numeric_limits<std::int64_t>::max)() - static_cast<std::int64_t>(size))
            return {};
        const auto point = exponent + static_cast<std::int64_t>(size);
        if (point < (std::numeric_limits<std::int32_t>::min)() ||
            point > (std::numeric_limits<std::int32_t>::max)())
            return {};
        result.negative = negative;
        result.point = static_cast<std::int32_t>(point);
        result.count = static_cast<std::uint32_t>(size - zeros);
        for (std::size_t i = 0; i < result.count; ++i)
            result.digits[i] = static_cast<char>('0' + digits[size - 1 - i]);
        return result;
    }
};

/** Compares canonical decimal values rather than their rounded display strings. */
inline bool same_document_digits(webcpp::document::decimal_digits const& a,
                                 webcpp::document::decimal_digits const& b) {
    return a.negative == b.negative && a.count == b.count && a.point == b.point &&
           std::equal(a.digits.begin(), a.digits.begin() + a.count, b.digits.begin());
}

/** Expands the exact IEEE rational with integer arithmetic; no decimal sees a double. */
inline std::optional<webcpp::document::decimal_digits> exact_binary_digits(float_bits value) {
    const auto bits = binary64_bits(value);
    const auto exponent = static_cast<int>((bits >> 52U) & 0x7ffU);
    if (exponent == 0x7ff)
        return {};
    std::uint64_t significand = bits & 0xfffffffffffffULL;
    int power = exponent == 0 ? -1074 : exponent - 1075;
    if (exponent != 0)
        significand |= std::uint64_t{1} << 52U;
    if (significand == 0)
        return webcpp::document::decimal_digits{};
    // 2^-1074 needs 751 decimal coefficient digits; the fixed bound covers all binary64 inputs.
    std::array<std::uint8_t, 800> storage{};
    document_coefficient coefficient{storage};
    while (power < 0 && (significand & 1U) == 0) {
        significand >>= 1U;
        ++power;
    }
    if (!coefficient.assign(significand))
        return {};
    const int decimal_exponent = power < 0 ? power : 0;
    for (int n = 0; n < (power < 0 ? -power : power); ++n)
        if (!coefficient.multiply_add(power < 0 ? 5U : 2U, 0))
            return {};
    return coefficient.normalized((bits >> 63U) != 0, decimal_exponent);
}

/** Converts a normalized exact decimal into a configured number and checks for rounding. */
template <class Number>
std::optional<Number> exact_document_number(webcpp::document::decimal_digits const& digits) {
    using codec = webcpp::document::number_codec<Number>;
    auto converted = codec::from_digits(digits);
    if (!converted)
        return {};
    if constexpr (std::same_as<Number, double>) {
        const auto exact =
            exact_binary_digits({float_width::binary64, std::bit_cast<std::uint64_t>(*converted)});
        if (!exact || !same_document_digits(digits, *exact))
            return {};
    } else {
        if (!codec::finite(*converted) || !same_document_digits(digits, codec::digits(*converted)))
            return {};
    }
    return *converted;
}

/** Encodes a signed native value using CBOR's negative argument without overflow. */
template <class Encoder>
auto write_document_integer(Encoder& encoder, std::int64_t value) {
    return value < 0 ? encoder.negative_integer(static_cast<std::uint64_t>(-(value + 1)))
                     : encoder.unsigned_integer(static_cast<std::uint64_t>(value));
}

/** Emits an exact normalized decimal as a native integer or tag 4 with a native/bignum mantissa. */
template <class Encoder>
basic_result<void, typename Encoder::traits_type> write_document_decimal(
    Encoder& encoder, webcpp::document::decimal_digits const& digits, bool prefer_integer) {
    if (prefer_integer) {
        if (auto value = webcpp::document::to_int64(digits))
            return write_document_integer(encoder, *value);
        if (auto value = webcpp::document::to_uint64(digits))
            return encoder.unsigned_integer(*value);
        if (digits.negative) {
            auto magnitude = digits;
            magnitude.negative = false;
            if (auto value = webcpp::document::to_uint64(magnitude))
                return encoder.negative_integer(*value - 1);
            if (digits.point == 20 &&
                std::string_view(digits.digits.data(), digits.count) == "18446744073709551616")
                return encoder.negative_integer((std::numeric_limits<std::uint64_t>::max)());
        }
    }
    auto result = encoder.tag(4);
    if (!result)
        return result.error();
    result = encoder.begin_array(2);
    if (!result)
        return result.error();
    result =
        write_document_integer(encoder, static_cast<std::int64_t>(digits.point) - digits.count);
    if (!result)
        return result.error();
    // 34 decimal digits fit in 113 bits. The little-endian magnitude remains integer-only.
    std::array<std::uint8_t, 16> magnitude{};
    std::size_t used = 0;
    for (std::size_t i = 0; i < digits.count; ++i) {
        unsigned carry = static_cast<unsigned>(digits.digits[i] - '0');
        for (std::size_t j = 0; j < used; ++j) {
            const auto next = static_cast<unsigned>(magnitude[j]) * 10U + carry;
            magnitude[j] = static_cast<std::uint8_t>(next & 255U);
            carry = next >> 8U;
        }
        while (carry) {
            magnitude[used++] = static_cast<std::uint8_t>(carry & 255U);
            carry >>= 8U;
        }
    }
    if (digits.negative && used != 0) {
        std::size_t at = 0;
        while (magnitude[at] == 0) {
            magnitude[at++] = 255;
        }
        --magnitude[at];
        while (used && magnitude[used - 1] == 0)
            --used;
    }
    if (used <= 8) {
        std::uint64_t argument = 0;
        for (std::size_t i = used; i != 0; --i)
            argument = (argument << 8U) | magnitude[i - 1];
        result = digits.negative ? encoder.negative_integer(argument)
                                 : encoder.unsigned_integer(argument);
    } else {
        result = encoder.tag(digits.negative ? 3 : 2);
        if (!result)
            return result.error();
        std::reverse(magnitude.begin(), magnitude.begin() + static_cast<std::ptrdiff_t>(used));
        result = encoder.bytes(bytes_view(magnitude).first(used));
    }
    if (!result)
        return result.error();
    return encoder.end_array();
}
}  // namespace webcpp::cbor::detail
#endif  // WEBCPP_CBOR_DETAIL_DOCUMENT_NUMBER_HPP
