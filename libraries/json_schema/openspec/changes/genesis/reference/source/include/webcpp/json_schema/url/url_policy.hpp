// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 What a URL policy provides: a URI reference resolved against a base and normalized, in a buffer
 of a fixed capacity.

 @see "Customization", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_URL_URL_POLICY_HPP
#define WEBCPP_JSON_SCHEMA_URL_URL_POLICY_HPP

#include <webcpp/json_schema/config.hpp>

#include <boost/static_string/static_string.hpp>
#include <boost/system/result.hpp>

#include <concepts>
#include <string_view>

namespace webcpp::json_schema {

/**
 A URL policy: a type with a `capacity`, the longest URI it writes, and two static functions.

 `resolve(base, ref, out)` writes to `out` the reference `ref` resolved against `base`, as a strict
 parser does (RFC 3986 section 5.2), and normalized (section 6.2.2), with the fragment `ref` has.
 It answers an error, and never raises one, for a string that is no URI reference, a base without
 a scheme, or a URI longer than `capacity`, whose error is
 `boost::system::errc::value_too_large`. Two references to one resource give one text, which is
 what json_schema looks a resource up by.

 `is_absolute(ref)` is whether `ref` is a URI, one with a scheme.

 @tparam U The policy.
 @see "Customization", in the guide.
*/
template <class U>
concept url_policy = requires(std::string_view base, std::string_view ref,
                              boost::static_strings::static_string<U::capacity>& out) {
    { U::resolve(base, ref, out) } -> std::same_as<boost::system::result<void>>;
    { U::is_absolute(ref) } -> std::same_as<bool>;
};

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_URL_URL_POLICY_HPP
