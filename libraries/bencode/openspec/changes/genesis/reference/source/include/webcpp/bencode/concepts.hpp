// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_CONCEPTS_HPP
#define WEBCPP_BENCODE_CONCEPTS_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/types.hpp>

namespace webcpp::bencode {

/** A read-only four-kind value, owning or borrowed, with exact scalar access.
 @tparam T Value type whose const interface is inspected.
*/
template <class T>
concept value_like = requires(T const& v) {
    { v.kind() } -> std::same_as<kind>;
    { v.is_integer() } -> std::same_as<bool>;
    { v.is_byte_string() } -> std::same_as<bool>;
    { v.is_list() } -> std::same_as<bool>;
    { v.is_dictionary() } -> std::same_as<bool>;
    { v.try_as_integer()->decimal() } -> std::convertible_to<std::string_view>;
    { v.try_as_byte_string()->view() } -> std::convertible_to<bytes_view>;
    v.try_as_list()->begin();
    v.try_as_dictionary()->begin();
};

/** A source-bound value with constant-time access to its original encoding.
 @tparam T Source handle with a stable byte span and absolute interval.
*/
template <class T>
concept encoded_bytes_provider = requires(T const& v) {
    { v.encoded_bytes() } -> std::same_as<bytes_view>;
    { v.source_range() } -> std::same_as<source_range>;
};

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_CONCEPTS_HPP
