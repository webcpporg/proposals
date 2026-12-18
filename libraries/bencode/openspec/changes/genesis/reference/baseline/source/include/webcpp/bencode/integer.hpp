// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_INTEGER_HPP
#define WEBCPP_BENCODE_INTEGER_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/detail/dom_allocate.hpp>
#include <webcpp/bencode/detail/dom_decimal.hpp>

#include <boost/container/string.hpp>

#include <array>
#include <charconv>
#include <concepts>
#include <limits>
#include <memory>
#include <string_view>
#include <utility>

namespace webcpp::bencode {

namespace detail {
template <class A, bool Stable>
class dom_builder;
}

/** Minimal signed decimal digits of an owned Bencode integer.
 @tparam A Allocator used for the decimal storage.
*/
template <class A = default_allocator>
class basic_integer {
    using chars = typename std::allocator_traits<A>::template rebind_alloc<char>;
    using storage = boost::container::basic_string<char, std::char_traits<char>, chars>;
    storage digits_;

    template <class, bool>
    friend class detail::dom_builder;

    // Called only after the common reader has consumed a valid decimal.
    static basic_integer from_validated_decimal(std::string_view s, A const& alloc) {
        basic_integer out(alloc);
        out.digits_.assign(s.data(), s.size());
        return out;
    }

public:
    /** Allocator of this value. */
    using allocator_type = A;

    /** Constructs integer zero with a default allocator. */
    explicit basic_integer()
        requires std::default_initializable<A>
        : basic_integer(A{}) {}

    /** Builds integer zero.
     @param alloc Allocator retained for decimal storage.
    */
    explicit basic_integer(A const& alloc) : digits_(chars(alloc)) {}

    /** Converts an integral value directly to minimal decimal.
     @tparam T Signed or unsigned integral source type.
     @param number Integer to represent exactly.
     @param alloc Allocator for the digits.
    */
    template <detail::dom_integer_type T>
    explicit basic_integer(T number, A const& alloc = A{}) : basic_integer(alloc) {
        std::array<char, std::numeric_limits<T>::digits10 + 3> data{};
        auto r = std::to_chars(data.data(), data.data() + data.size(), number);
        digits_.assign(data.data(), static_cast<std::size_t>(r.ptr - data.data()));
    }

    /** Copies digits using the specified allocator.
     @param other Source of the decimal digits.
     @param a Destination allocator.
    */
    basic_integer(basic_integer const& other, A const& a) : digits_(other.digits_, chars(a)) {}

    /** Transfers compatible storage, otherwise moves digits to the requested allocator.
     @param other Source of the decimal digits.
     @param a Destination allocator.
    */
    basic_integer(basic_integer&& other, A const& a)
        : digits_(std::move(other.digits_), chars(a)) {}

    /** Validates and owns a decimal without the wire delimiters.
     @param s Minimal decimal form with an optional minus sign.
     @param alloc Allocator for the digits.
     @return The exact integer or a grammar or storage error.
    */
    static result<basic_integer> from_decimal(std::string_view s, A const& alloc = A{}) {
        auto const start = static_cast<std::size_t>(s.starts_with('-'));
        if (s.size() == start || (s[start] == '0' && s.size() != 1)) {
            return fail(errc::invalid_integer, start, stage::dom);
        }
        for (auto i = start; i != s.size(); ++i) {
            if (s[i] < '0' || s[i] > '9') {
                return fail(errc::invalid_integer, i, stage::dom);
            }
        }
        return detail::dom_attempt(
            [&]() -> result<basic_integer> { return from_validated_decimal(s, alloc); });
    }

    /** Returns the allocator used for owned storage.
     @return Allocator associated with this integer.
    */
    [[nodiscard]] A get_allocator() const noexcept { return A(digits_.get_allocator()); }

    /** Borrows the signed decimal spelling.
     @note Empty backing storage represents zero.
     @return Decimal digits and any minus sign without the wire delimiters.
    */
    [[nodiscard]] std::string_view decimal() const noexcept {
        if (digits_.empty()) {
            return "0";
        }
        return {digits_.data(), digits_.size()};
    }

    /** Converts to an integral destination with checked sign and range.
     @tparam T Signed or unsigned integral destination type.
     @return The exact number or an integer overflow diagnostic.
    */
    template <detail::dom_integer_type T>
    [[nodiscard]] result<T> to() const noexcept {
        return detail::dom_decimal_to<T>(decimal());
    }

    /** Compares the exact integer independently of the allocator.
     @param a Left operand.
     @param b Right operand.
     @return True if the decimal values are equal.
    */
    friend bool operator==(basic_integer const& a, basic_integer const& b) noexcept {
        return a.decimal() == b.decimal();
    }
};

/** An exact integer with the default allocator. */
using integer = basic_integer<>;

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_INTEGER_HPP
