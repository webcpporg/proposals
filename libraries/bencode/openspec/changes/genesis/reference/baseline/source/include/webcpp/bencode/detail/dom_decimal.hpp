// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_DETAIL_DOM_DECIMAL_HPP
#define WEBCPP_BENCODE_DETAIL_DOM_DECIMAL_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/diagnostic.hpp>

#include <charconv>
#include <concepts>
#include <string_view>
#include <type_traits>

namespace webcpp::bencode::detail {

/** Accepts integral numeric types with unambiguous decimal semantics. */
template <class T>
concept dom_integer_type =
    std::integral<T> && std::same_as<T, std::remove_cv_t<T>> && !std::same_as<T, bool> &&
    !std::same_as<T, char> && !std::same_as<T, wchar_t> && !std::same_as<T, char8_t> &&
    !std::same_as<T, char16_t> && !std::same_as<T, char32_t>;

/** Converts a validated decimal from an owned or indexed integer with range checks. */
template <dom_integer_type T>
result<T> dom_decimal_to(std::string_view decimal) noexcept {
    if (decimal.empty()) {
        return fail(errc::invalid_integer, 0, stage::convert);
    }
    if constexpr (std::unsigned_integral<T>) {
        if (decimal.front() == '-') {
            return fail(errc::integer_overflow, 0, stage::convert);
        }
    }
    T converted{};
    auto const end = decimal.data() + decimal.size();
    auto const r = std::from_chars(decimal.data(), end, converted);
    if (r.ec == std::errc::result_out_of_range) {
        return fail(errc::integer_overflow, 0, stage::convert);
    }
    if (r.ec != std::errc{} || r.ptr != end) {
        return fail(errc::invalid_integer, 0, stage::convert);
    }
    return converted;
}

}  // namespace webcpp::bencode::detail

#endif  // WEBCPP_BENCODE_DETAIL_DOM_DECIMAL_HPP
