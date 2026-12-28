// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 RFC 3986's syntax of a URI (its appendix A): whether a string is a URI-reference, and whether it
 is an absolute URI. The loader holds every `$id` to it, and the IR's check every resource's URI.

 Each check reads the string once, left to right, without allocating and without recursion; it
 knows no engine, so the loader and the IR may include it, which they may not do with Boost.URL
 or webcpp::lexical. `test/uri_test.cpp` checks it against webcpp::lexical's rules over Boost.URL.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_URI_RFC3986_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_URI_RFC3986_HPP

#include <webcpp/json_schema/config.hpp>

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace webcpp::json_schema::detail {

namespace rfc3986 {

/** The bytes of `s` before `end`, all of them when `end` is past them (`npos` included). */
constexpr std::string_view before(std::string_view s, std::size_t end) noexcept {
    s.remove_suffix(s.size() - std::min(end, s.size()));
    return s;
}

/** The bytes of `s` from `start` on, none when `start` is past them (`npos` included). */
constexpr std::string_view from(std::string_view s, std::size_t start) noexcept {
    s.remove_prefix(std::min(start, s.size()));
    return s;
}

/** `ALPHA`. */
constexpr bool alpha(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/** `DIGIT`. */
constexpr bool digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

/** `HEXDIG`, either case, as ABNF reads it. */
constexpr bool hexdig(char c) noexcept {
    return digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/** `unreserved`: `ALPHA / DIGIT / "-" / "." / "_" / "~"`. */
constexpr bool unreserved(char c) noexcept {
    return alpha(c) || digit(c) || c == '-' || c == '.' || c == '_' || c == '~';
}

/** `sub-delims`: `"!" / "$" / "&" / "'" / "(" / ")" / "*" / "+" / "," / ";" / "="`. */
constexpr bool sub_delim(char c) noexcept {
    return c == '!' || c == '$' || c == '&' || c == '\'' || c == '(' || c == ')' || c == '*' ||
           c == '+' || c == ',' || c == ';' || c == '=';
}

/**
 Whether every byte of `s` is one `allowed` takes, or the start of a `pct-encoded`: `%` and two
 `HEXDIG`.
*/
template <class Allowed>
constexpr bool chars_of(std::string_view s, Allowed allowed) noexcept {
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%') {
            if (i + 2 >= s.size() || !hexdig(s[i + 1]) || !hexdig(s[i + 2])) {
                return false;
            }
            i += 2;
        } else if (!allowed(s[i])) {
            return false;
        }
    }
    return true;
}

/** `pchar`, but `pct-encoded`: `unreserved / sub-delims / ":" / "\@"`. */
constexpr bool pchar(char c) noexcept {
    return unreserved(c) || sub_delim(c) || c == ':' || c == '@';
}

/** A path's byte, `pchar` or `/`. */
constexpr bool path_char(char c) noexcept {
    return pchar(c) || c == '/';
}

/** A query's or a fragment's byte: `pchar / "/" / "?"`. */
constexpr bool query_char(char c) noexcept {
    return pchar(c) || c == '/' || c == '?';
}

/** `scheme`: `ALPHA *( ALPHA / DIGIT / "+" / "-" / "." )`. */
constexpr bool scheme(std::string_view s) noexcept {
    return !s.empty() && alpha(s.front()) && std::ranges::all_of(from(s, 1), [](char c) {
        return alpha(c) || digit(c) || c == '+' || c == '-' || c == '.';
    });
}

/** `dec-octet`: 0 to 255 in decimal, without a leading zero. */
constexpr bool dec_octet(std::string_view s) noexcept {
    if (s.empty() || s.size() > 3 || (s.size() > 1 && s.front() == '0') ||
        !std::ranges::all_of(s, digit)) {
        return false;
    }
    unsigned value = 0;
    for (const char c : s) {
        value = (value * 10U) + static_cast<unsigned>(c - '0');
    }
    return value <= 255U;
}

/** `IPv4address`: four `dec-octet` joined by `.`. */
constexpr bool ipv4(std::string_view s) noexcept {
    for (int octet = 0; octet < 4; ++octet) {
        const std::size_t dot = s.find('.');
        const bool last = octet == 3;
        if (last != (dot == std::string_view::npos) || !dec_octet(before(s, dot))) {
            return false;
        }
        s = from(s, dot + 1);
    }
    return true;
}

/** `h16`: one to four `HEXDIG`. */
constexpr bool h16(std::string_view s) noexcept {
    return !s.empty() && s.size() <= 4 && std::ranges::all_of(s, hexdig);
}

/**
 How many of an `IPv6address`'s eight groups `group` takes: 1 for an `h16`, 2 for the
 `IPv4address` that may stand last; 0 for anything else.
*/
constexpr std::size_t groups_of(std::string_view group, bool last) noexcept {
    if (last && group.find('.') != std::string_view::npos) {
        return ipv4(group) ? 2 : 0;
    }
    return h16(group) ? 1 : 0;
}

/**
 `IPv6address`: at most eight `h16` joined by `:`, the last two of which may be an `IPv4address`,
 with one `::` standing for one group or more; a full address has eight groups.
*/
constexpr bool ipv6(std::string_view s) noexcept {
    std::size_t groups = 0;
    bool elided = s.starts_with("::");
    if (!elided && s.starts_with(':')) {
        return false;
    }
    std::size_t i = elided ? 2 : 0;
    while (i < s.size()) {
        const std::size_t end = std::min(s.find(':', i), s.size());
        const std::size_t taken = groups_of(before(from(s, i), end - i), end == s.size());
        groups += taken;
        if (taken == 0 || groups > 8 || end == s.size()) {
            return taken != 0 && (elided ? groups <= 7 : groups == 8);
        }
        if (end + 1 == s.size()) {
            return false;  // a single ":" closes nothing
        }
        if (s[end + 1] == ':') {
            if (elided) {
                return false;  // a second "::"
            }
            elided = true;
            i = end + 2;
        } else {
            i = end + 1;
        }
    }
    return elided && groups <= 7;  // the address ends with its "::"
}

/**
 `IPvFuture`: `"v" 1*HEXDIG "." 1*( unreserved / sub-delims / ":" )`.

 Tip: ABNF reads `"v"` in either case (RFC 5234 section 2.3), but Boost.URL 1.92, and with it
 webcpp::lexical and the URL policy, take only `v`; so does this check, so that no URI it accepts
 is one they refuse.
*/
constexpr bool ipv_future(std::string_view s) noexcept {
    const std::size_t dot = s.find('.');
    if (!s.starts_with('v') || dot == std::string_view::npos || dot == 1 || dot + 1 == s.size()) {
        return false;
    }
    return std::ranges::all_of(before(from(s, 1), dot - 1), hexdig) &&
           std::ranges::all_of(from(s, dot + 1),
                               [](char c) { return unreserved(c) || sub_delim(c) || c == ':'; });
}

/**
 The host and the port of an authority: an `IP-literal` in brackets or a `reg-name`, which every
 `IPv4address` also is, then `":" port` or nothing.
*/
constexpr bool host_and_port(std::string_view s) noexcept {
    std::string_view port;
    if (s.starts_with('[')) {
        const std::size_t close = s.find(']');
        if (close == std::string_view::npos) {
            return false;
        }
        const std::string_view literal = before(from(s, 1), close - 1);
        const std::string_view rest = from(s, close + 1);
        if ((!ipv6(literal) && !ipv_future(literal)) || (!rest.empty() && !rest.starts_with(':'))) {
            return false;
        }
        port = from(rest, 1);
    } else {
        const std::size_t colon = s.find(':');
        if (!chars_of(before(s, colon), [](char c) { return unreserved(c) || sub_delim(c); })) {
            return false;
        }
        port = colon == std::string_view::npos ? std::string_view() : from(s, colon + 1);
    }
    return std::ranges::all_of(port, digit);
}

/** `authority`: `[ userinfo "\@" ] host [ ":" port ]`. */
constexpr bool authority(std::string_view s) noexcept {
    if (const std::size_t at = s.find('@'); at != std::string_view::npos) {
        const auto userinfo = [](char c) { return unreserved(c) || sub_delim(c) || c == ':'; };
        if (!chars_of(before(s, at), userinfo)) {
            return false;
        }
        s = from(s, at + 1);
    }
    return host_and_port(s);
}

/**
 The part between the scheme (or the start) and the query: `"//" authority path-abempty`, else a
 path of `pchar` and `/` that does not start with `//`. The first segment of a relative path
 holds no `:`, which the caller has seen to.
*/
constexpr bool hier_part(std::string_view s) noexcept {
    if (s.starts_with("//")) {
        s = from(s, 2);
        const std::size_t slash = s.find('/');
        if (!authority(before(s, slash))) {
            return false;
        }
        s = slash == std::string_view::npos ? std::string_view() : from(s, slash);
    }
    return chars_of(s, path_char);
}

/**
 Whether `s` is a URI (with a scheme) or, when `relative` is true, a relative reference; with a
 fragment when `fragment` is true.
*/
constexpr bool reference(std::string_view s, bool relative, bool fragment) noexcept {
    // A scheme is what stands before the first ":" when no "/", "?" or "#" comes first; a
    // relative reference's first segment holds no ":".
    const std::size_t first = s.find_first_of(":/?#");
    if (first != std::string_view::npos && s[first] == ':') {
        if (!scheme(before(s, first))) {
            return false;
        }
        s = from(s, first + 1);
    } else if (!relative) {
        return false;
    }
    if (const std::size_t hash = s.find('#'); hash != std::string_view::npos) {
        if (!fragment || !chars_of(from(s, hash + 1), query_char)) {
            return false;
        }
        s = before(s, hash);
    }
    if (const std::size_t question = s.find('?'); question != std::string_view::npos) {
        if (!chars_of(from(s, question + 1), query_char)) {
            return false;
        }
        s = before(s, question);
    }
    return hier_part(s);
}

}  // namespace rfc3986

/**
 Whether `s` is an RFC 3986 URI-reference (section 4.1): a URI, or a relative reference, either
 with a query and a fragment. The empty string is one.
*/
constexpr bool is_uri_reference(std::string_view s) noexcept {
    return rfc3986::reference(s, true, true);
}

/**
 Whether `s` is an RFC 3986 absolute URI (section 4.3): a scheme, `:`, the part after it and a
 query, and no fragment.
*/
constexpr bool is_absolute_uri(std::string_view s) noexcept {
    return rfc3986::reference(s, false, false);
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_URI_RFC3986_HPP
