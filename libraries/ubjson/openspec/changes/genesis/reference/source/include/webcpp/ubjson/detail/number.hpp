// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_UBJSON_DETAIL_NUMBER_HPP
#define WEBCPP_UBJSON_DETAIL_NUMBER_HPP

#include <webcpp/ubjson/config.hpp>

#include <webcpp/ubjson/detail/utf8.hpp>
#include <webcpp/ubjson/error.hpp>
#include <webcpp/ubjson/types.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::ubjson::detail {

/** The JSON number grammar of RFC 8259 section 6, resumable at any byte.

    number = [ "-" ] int [ frac ] [ exp ]; int = "0" / digit1-9 *digit;
    frac = "." 1*digit; exp = ("e" / "E") [ "-" / "+" ] 1*digit.
    No whitespace, no "+" sign, no leading zero, no bare dot, no NaN or
    Infinity. Being ASCII, an accepted text is also valid UTF-8.
*/
class number_grammar {
    enum class state : std::uint8_t {
        start,
        sign,
        zero,
        integer,
        dot,
        fraction,
        exponent,
        exponent_sign,
        exponent_digits,
    };
    state state_{};
    bool integral_{true};

    static constexpr bool digit(unsigned char c) noexcept { return c >= '0' && c <= '9'; }

public:
    /** Start a new number. */
    void reset() noexcept { *this = {}; }

    /** Check one fragment after the previous ones.
        @param part Next characters.
        @return Index of the first character the grammar refuses, or no_error.
    */
    std::size_t feed(byte_view part) noexcept {
        auto const* p = reinterpret_cast<unsigned char const*>(part.data());
        for (std::size_t i = 0; i < part.size(); ++i) {
            unsigned char const c = p[i];
            switch (state_) {
                case state::start:
                    if (c == '-')
                        state_ = state::sign;
                    else if (c == '0')
                        state_ = state::zero;
                    else if (c >= '1' && c <= '9')
                        state_ = state::integer;
                    else
                        return i;
                    break;
                case state::sign:
                    if (c == '0')
                        state_ = state::zero;
                    else if (c >= '1' && c <= '9')
                        state_ = state::integer;
                    else
                        return i;
                    break;
                case state::zero:
                case state::integer:
                    if (state_ == state::integer && digit(c)) {
                        break;
                    } else if (c == '.') {
                        state_ = state::dot;
                        integral_ = false;
                    } else if (c == 'e' || c == 'E') {
                        state_ = state::exponent;
                        integral_ = false;
                    } else {
                        return i;
                    }
                    break;
                case state::dot:
                    if (!digit(c))
                        return i;
                    state_ = state::fraction;
                    break;
                case state::fraction:
                    if (digit(c))
                        break;
                    if (c != 'e' && c != 'E')
                        return i;
                    state_ = state::exponent;
                    break;
                case state::exponent:
                    if (c == '+' || c == '-')
                        state_ = state::exponent_sign;
                    else if (digit(c))
                        state_ = state::exponent_digits;
                    else
                        return i;
                    break;
                case state::exponent_sign:
                    if (!digit(c))
                        return i;
                    state_ = state::exponent_digits;
                    break;
                case state::exponent_digits:
                    if (!digit(c))
                        return i;
                    break;
            }
        }
        return no_error;
    }

    /** Whether the text so far is a complete number. */
    [[nodiscard]] bool accepting() const noexcept {
        return state_ == state::zero || state_ == state::integer || state_ == state::fraction ||
               state_ == state::exponent_digits;
    }

    /** Whether the text so far has neither fraction nor exponent. */
    [[nodiscard]] bool integral() const noexcept { return integral_; }
};

/** Check a complete number text.
    @param text Characters to check.
    @return Index of the first refused character (the size for a truncated
    number, including an empty text), or no_error.
*/
[[nodiscard]] inline std::size_t check_number(std::string_view text) noexcept {
    number_grammar g;
    auto const bad = g.feed(as_bytes(text));
    if (bad != no_error)
        return bad;
    return g.accepting() ? no_error : text.size();
}

/** Whether a valid number text is spelled without fraction or exponent.
    @param text A text accepted by check_number.
    @return True for an integral spelling.
*/
[[nodiscard]] inline bool integral_spelling(std::string_view text) noexcept {
    return text.find_first_of(".eE") == std::string_view::npos;
}

/** Convert a JSON number text exactly to an integer type.

    The value, not the spelling, decides: "1.0", "10e-1" and "0.1e1" are 1.
    Nothing is rounded.
    @tparam T Integral destination other than bool.
    @param text Characters of a valid JSON number.
    @return The value; unsupported_value when it is not an integer;
    integer_overflow when T cannot hold it; invalid_number for a text the
    grammar refuses.
*/
template <class T>
    requires std::integral<T> && (!std::same_as<T, bool>)
[[nodiscard]] boost::system::result<T> number_to_integer(std::string_view text) noexcept {
    if (check_number(text) != no_error)
        return make_error_code(errc::invalid_number);
    std::size_t i = 0;
    bool const negative = text[0] == '-';
    if (negative)
        ++i;
    // Significant digits are the integer and fraction digits without leading
    // zeros; the scale counts the fraction digits.
    std::size_t const int_begin = i;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9')
        ++i;
    std::size_t const int_end = i;
    std::size_t frac_begin = i, frac_end = i;
    if (i < text.size() && text[i] == '.') {
        frac_begin = ++i;
        while (i < text.size() && text[i] >= '0' && text[i] <= '9')
            ++i;
        frac_end = i;
    }
    // Saturate the exponent: beyond this bound only its sign matters. The bound
    // exceeds any digit count a text can hold, so trailing zeros never turn a
    // saturated negative exponent positive, and bound * 10 + 9 fits int64.
    constexpr std::int64_t bound = 1'000'000'000'000'000;
    std::int64_t exponent = 0;
    if (i < text.size()) {
        ++i;
        bool exp_negative = false;
        if (text[i] == '+' || text[i] == '-')
            exp_negative = text[i++] == '-';
        for (; i < text.size(); ++i)
            exponent = (std::min)(bound, exponent * 10 + (text[i] - '0'));
        if (exp_negative)
            exponent = -exponent;
    }
    exponent -= static_cast<std::int64_t>(frac_end - frac_begin);
    // Walk the digit sequence int_part followed by frac_part.
    auto digit_at = [&](std::size_t k) -> char {
        std::size_t const n_int = int_end - int_begin;
        return k < n_int ? text[int_begin + k] : text[frac_begin + (k - n_int)];
    };
    std::size_t first = 0, last = (int_end - int_begin) + (frac_end - frac_begin);
    while (first < last && digit_at(first) == '0')
        ++first;
    if (first == last)
        return T{0};
    while (digit_at(last - 1) == '0') {
        --last;
        ++exponent;
    }
    if (exponent < 0)
        return make_error_code(errc::unsupported_value);
    // At most 20 decimal digits fit in 64 bits.
    if (static_cast<std::int64_t>(last - first) + exponent > 20)
        return make_error_code(errc::integer_overflow);
    std::uint64_t magnitude = 0;
    constexpr auto top = (std::numeric_limits<std::uint64_t>::max)();
    auto push = [&](unsigned d) {
        if (magnitude > (top - d) / 10)
            return false;
        magnitude = magnitude * 10 + d;
        return true;
    };
    for (std::size_t k = first; k < last; ++k)
        if (!push(static_cast<unsigned>(digit_at(k) - '0')))
            return make_error_code(errc::integer_overflow);
    for (std::int64_t k = 0; k < exponent; ++k)
        if (!push(0))
            return make_error_code(errc::integer_overflow);
    if (!negative) {
        if (!std::in_range<T>(magnitude))
            return make_error_code(errc::integer_overflow);
        return static_cast<T>(magnitude);
    }
    if constexpr (std::is_unsigned_v<T>) {
        return make_error_code(errc::integer_overflow);
    } else {
        // -magnitude fits iff magnitude - 1 <= max.
        using U = std::make_unsigned_t<T>;
        auto const limit =
            static_cast<std::uint64_t>(static_cast<U>((std::numeric_limits<T>::max)())) + 1;
        if (magnitude > limit)
            return make_error_code(errc::integer_overflow);
        return static_cast<T>(-static_cast<T>(magnitude - 1) - 1);
    }
}

/** An integer in the range of a generic integer event, -2^64 to 2^64-1. */
struct generic_integer {
    /** The value is -1 - argument when true, else argument. */
    bool negative{};
    /** The event's argument. */
    std::uint64_t argument{};
};

/** Read an integral spelling as a generic integer event would carry it.
    @param text Characters of a valid JSON number without fraction or
    exponent, an optional minus sign and digits.
    @return The sign and argument (zero for "-0"), or nothing beyond the
    range from -2^64 to 2^64-1.
*/
[[nodiscard]] inline std::optional<generic_integer> to_generic_integer(
    std::string_view text) noexcept {
    bool const negative = !text.empty() && text.front() == '-';
    auto digits = text.substr(negative ? 1 : 0);
    digits.remove_prefix((std::min)(digits.find_first_not_of('0'), digits.size()));
    constexpr auto top = (std::numeric_limits<std::uint64_t>::max)();
    std::uint64_t magnitude = 0;
    for (char const c : digits) {
        auto const d = static_cast<unsigned>(c - '0');
        if (magnitude > (top - d) / 10) {
            // Only -2^64 has a magnitude beyond 64 bits and an argument within them.
            if (negative && digits == "18446744073709551616")
                return generic_integer{true, top};
            return std::nullopt;
        }
        magnitude = magnitude * 10 + d;
    }
    if (!negative || magnitude == 0)
        return generic_integer{false, magnitude};
    return generic_integer{true, magnitude - 1};
}

/** Spell an unsigned value in decimal.
    @param value Value.
    @param out Storage for at least 20 characters.
    @return Number of characters written.
*/
inline std::size_t spell_unsigned(std::uint64_t value, char* out) noexcept {
    char digits[20];
    std::size_t n = 0;
    do {
        digits[n++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value);
    for (std::size_t i = 0; i < n; ++i)
        out[i] = digits[n - 1 - i];
    return n;
}

}  // namespace webcpp::ubjson::detail

#endif  // WEBCPP_UBJSON_DETAIL_NUMBER_HPP
