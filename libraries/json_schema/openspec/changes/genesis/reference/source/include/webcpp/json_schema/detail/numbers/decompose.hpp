// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 Every number json_schema compares, as its exact decimal: a schema's operand, and an instance's
 integer or double; and what the loader keeps of a schema's double.

 A double is the decimal its shortest round-trip text denotes, never its binary value and never
 a value rounded to `Number`, on the instance's side and the schema's alike: the double `1.1` is
 the decimal 1.1, and the double 2^64 is 18446744073709552000.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_NUMBERS_DECOMPOSE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_NUMBERS_DECOMPOSE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/numbers/arithmetic.hpp>
#include <webcpp/json_schema/ir/number.hpp>
#include <webcpp/json_schema/numbers/number.hpp>

#include <webcpp/document/number.hpp>

#include <boost/json/value.hpp>

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

namespace webcpp::json_schema::detail {

/** The decomposition of `i`, exact for `INT64_MIN` too. */
inline decomposed decompose_int64(std::int64_t i) noexcept {
    const bool negative = i < 0;
    const std::uint64_t m =
        negative ? 0 - static_cast<std::uint64_t>(i) : static_cast<std::uint64_t>(i);
    return {.negative = negative, .coefficient = {.high = 0, .low = m}, .exponent = 0};
}

/** The decomposition of a schema's number: an integer exactly, a `Number` by its traits. */
template <class Number>
decomposed decompose(const ir::number<Number>& n) noexcept {
    if (const auto* i = std::get_if<0>(&n)) {
        return decompose_int64(*i);
    }
    if (const auto* u = std::get_if<1>(&n)) {
        return {.negative = false, .coefficient = {.high = 0, .low = *u}, .exponent = 0};
    }
    const auto* number = std::get_if<2>(&n);
    return number == nullptr ? decomposed{} : number_traits<Number>::decompose(*number);
}

/**
 The shortest text that reads back as the finite `d`, in scientific form: "1.8446744073709552e+19".

 Tip: the form is named: the default one writes a large integral double in fixed notation, with
 every digit of its binary value: 2^60 as 1152921504606846976, not 1.152921504606847e+18.
*/
inline std::string_view shortest_text(double d, std::array<char, 32>& buffer) noexcept {
    const auto written = std::to_chars(buffer.data(), buffer.data() + buffer.size(), d,
                                       std::chars_format::scientific);
    if (written.ec != std::errc{}) {
        return {};
    }
    return {buffer.data(), static_cast<std::size_t>(written.ptr - buffer.data())};
}

/**
 The decimal the shortest round-trip text of `d` denotes, exactly, 17 significant digits at most;
 nothing for an infinity or a NaN.
*/
inline std::optional<decomposed> decompose_double(double d) noexcept {
    if (!std::isfinite(d)) {
        return std::nullopt;
    }
    std::array<char, 32> buffer{};
    const std::string_view text = shortest_text(d, buffer);
    const std::size_t e = text.find('e');
    if (e == std::string_view::npos) {
        return std::nullopt;
    }
    const bool negative = text.front() == '-';
    std::string_view mantissa = text;
    mantissa.remove_suffix(text.size() - e);
    mantissa.remove_prefix(negative ? 1 : 0);
    u128 coefficient = 0U;
    std::int64_t exponent = 0;
    bool after_point = false;
    for (const char c : mantissa) {
        if (c == '.') {
            after_point = true;
            continue;
        }
        coefficient = coefficient * 10U + static_cast<unsigned>(c - '0');
        exponent -= after_point ? 1 : 0;
    }
    std::string_view power = text;
    power.remove_prefix(e + 1);
    power.remove_prefix(power.front() == '+' ? 1 : 0);
    int written_exponent = 0;
    const auto read = std::from_chars(power.data(), power.data() + power.size(), written_exponent);
    if (read.ec != std::errc{}) {
        return std::nullopt;
    }
    return decomposed{
        .negative = negative,
        .coefficient = from_u128(coefficient),
        .exponent = static_cast<std::int32_t>(exponent + written_exponent),
    };
}

/**
 The decomposition of an instance's number: an integer exactly, a double as above; nothing for
 any other value.
*/
inline std::optional<decomposed> decompose_value(const boost::json::value& v) noexcept {
    if (const auto* i = v.if_int64()) {
        return decompose_int64(*i);
    }
    if (const auto* u = v.if_uint64()) {
        return decomposed{.negative = false, .coefficient = {.high = 0, .low = *u}, .exponent = 0};
    }
    if (const auto* d = v.if_double()) {
        return decompose_double(*d);
    }
    return std::nullopt;
}

/**
 The integer `value` is, when it is one that `std::int64_t` or `std::uint64_t` holds.

 Tip: the integer is the decimal's, which for a double at or past 2^53 is its shortest text's,
 not its binary value's, so a schema's double and the same double in an instance stay equal.
*/
template <class Number>
std::optional<ir::number<Number>> integer_of(const decomposed& value) noexcept {
    const magnitude m = normalize(value);
    if (m.exponent < 0 || digits(m.coefficient) + m.exponent > 20) {
        return std::nullopt;
    }
    const auto whole = scale(m.coefficient, m.exponent);
    if (!whole) {
        return std::nullopt;
    }
    const u128 two_to_63 = u128{1U} << 63;
    if (value.negative && *whole <= two_to_63) {
        const auto twos_complement = 0 - static_cast<std::uint64_t>(*whole);
        return ir::number<Number>{
            std::in_place_index<0>,
            static_cast<std::int64_t>(twos_complement),
        };
    }
    if (!value.negative && *whole < two_to_63) {
        return ir::number<Number>{std::in_place_index<0>, static_cast<std::int64_t>(*whole)};
    }
    if (!value.negative && *whole <= u128{std::numeric_limits<std::uint64_t>::max()}) {
        return ir::number<Number>{std::in_place_index<1>, static_cast<std::uint64_t>(*whole)};
    }
    return std::nullopt;
}

/** Whether `a` and `b` are the same decimal: a zero of either sign is zero. */
inline bool same_decimal(const decomposed& a, const decomposed& b) noexcept {
    const magnitude x = normalize(a);
    const magnitude y = normalize(b);
    if (x.coefficient != y.coefficient || x.exponent != y.exponent) {
        return false;
    }
    return a.negative == b.negative || x.coefficient == u128{0U};
}

/** The decomposition of `d`, digits read by webcpp::document; nothing past `decomposed`'s exponent.
 */
inline std::optional<decomposed> decompose_digits(const document::decimal_digits& d) noexcept {
    u128 coefficient = 0U;
    for (std::uint32_t i = 0; i < d.count; ++i) {
        coefficient = coefficient * 10U + static_cast<unsigned>(d.digits[i] - '0');
    }
    const std::int64_t exponent = std::int64_t{d.point} - std::int64_t{d.count};
    if (exponent < std::numeric_limits<std::int32_t>::min() ||
        exponent > std::numeric_limits<std::int32_t>::max()) {
        return std::nullopt;
    }
    return decomposed{
        .negative = d.negative,
        .coefficient = from_u128(coefficient),
        .exponent = static_cast<std::int32_t>(exponent),
    };
}

/**
 `text`, a JSON number, as a `Number` that holds it exactly; nothing when `Number` would round it.

 The digits are read by webcpp::document's `scan_number`, never through a double; a decimal type
 of Boost.Decimal is built from them by `to_decimal`, which refuses what it cannot hold exactly,
 and any other `Number` is read by its traits and compared with them. A number of more than 34
 significant digits is refused for every `Number`.
*/
template <class Number>
std::optional<Number> exact_number_of_text(std::string_view text) noexcept {
    // Each result is checked before it is read: unsafe_value() reads it without value()'s
    // throw, which a noexcept function must not reach.
    const auto digits = document::scan_number(text);
    if (!digits) {
        return std::nullopt;
    }
    if constexpr (document::decimal_type<Number>) {
        const auto n = document::to_decimal<Number>(digits.unsafe_value());
        if (!n) {
            return std::nullopt;
        }
        return n.unsafe_value();
    } else {
        const auto exact = decompose_digits(digits.unsafe_value());
        const auto n = number_traits<Number>::from_chars(text);
        if (!exact || !n ||
            !same_decimal(number_traits<Number>::decompose(n.unsafe_value()), *exact)) {
            return std::nullopt;
        }
        return n.unsafe_value();
    }
}

/**
 What the loader keeps of a schema's double, by invariant 7: the decimal of its shortest text,
 as an integer when it is one that fits `std::int64_t` or `std::uint64_t`, else as a `Number`
 read from that text; nothing for an infinity, a NaN, or a value `Number` cannot hold exactly.

 Tip: a shortest text holds up to 17 significant digits, which `decimal64_t`'s 16 may not: such
 a number is refused, as its text is (`errc::invalid_number`), never rounded, since a rounded bound
 would move a verdict either way. `decimal128_t` holds every one.
*/
template <class Number>
std::optional<ir::number<Number>> schema_number_of_double(double d) noexcept {
    const auto value = decompose_double(d);
    if (!value) {
        return std::nullopt;
    }
    if (auto integer = integer_of<Number>(*value)) {
        return integer;
    }
    std::array<char, 32> buffer{};
    auto n = exact_number_of_text<Number>(shortest_text(d, buffer));
    if (!n) {
        return std::nullopt;
    }
    return ir::number<Number>{std::in_place_index<2>, *std::move(n)};
}

/**
 Whether the instance's `v` is an integer: an `int64_t` or a `uint64_t`, or, when
 `integer_by_value`, a double without a fraction (every dialect but draft 4).

 Tip: draft 4 asks how the number is written, which a double does not say: `1.0` is none. An
 integer that neither 64-bit type holds is a double too, so one that such an integer may round to
 is taken for one, `1e60` with it.
*/
inline bool is_integer_value(const boost::json::value& v, bool integer_by_value) noexcept {
    if (v.is_int64() || v.is_uint64()) {
        return true;
    }
    const auto* d = v.if_double();
    if (d == nullptr || !std::isfinite(*d) || std::trunc(*d) != *d) {
        return false;
    }
    constexpr double low = -9223372036854775808.0;   // -2^63, which -2^63 - 1 rounds to
    constexpr double high = 18446744073709551616.0;  // 2^64, past every uint64_t
    return integer_by_value || *d <= low || *d >= high;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_NUMBERS_DECOMPOSE_HPP
