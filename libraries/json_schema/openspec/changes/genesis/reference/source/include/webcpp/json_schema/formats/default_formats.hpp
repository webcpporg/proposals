// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The default format set: every format of every dialect, checked by webcpp::lexical.

 @see "Formats", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_FORMATS_DEFAULT_FORMATS_HPP
#define WEBCPP_JSON_SCHEMA_FORMATS_DEFAULT_FORMATS_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/regex/walk_work.hpp>
#include <webcpp/json_schema/formats/format_set.hpp>

#include <webcpp/lexical/date_time.hpp>
#include <webcpp/lexical/email.hpp>
#include <webcpp/lexical/hostname.hpp>
#include <webcpp/lexical/ip.hpp>
#include <webcpp/lexical/json_pointer.hpp>
#include <webcpp/lexical/regex.hpp>
#include <webcpp/lexical/uri.hpp>
#include <webcpp/lexical/uri_template.hpp>
#include <webcpp/lexical/uuid.hpp>

#include <array>
#include <cstdint>
#include <memory_resource>
#include <string_view>

namespace webcpp::json_schema {

namespace detail {

/** `time`, whose second may be 60, a leap second, as RFC 3339 and every dialect's suite have it. */
inline bool is_time_format(std::string_view s) noexcept {
    return lexical::is_time(s, lexical::leap_seconds::allowed);
}

/** `relative-json-pointer`, as 2020-12 has it: an index may be moved, as in `0+1`. */
inline bool is_relative_json_pointer_format(std::string_view s) noexcept {
    return lexical::is_relative_json_pointer(s, lexical::index_manipulation::allowed);
}

/**
 `iri`; a long one that is not ASCII is mapped in the default resource, whose exhaustion ends the
 program: a validation calls @ref is_iri_format_in.
*/
// NOLINTNEXTLINE(bugprone-exception-escape)
inline bool is_iri_format(std::string_view s) noexcept {
    return lexical::is_iri(s);
}

/** `iri`, a long one mapped in `resource`. */
inline bool is_iri_format_in(std::string_view s, std::pmr::memory_resource& resource) {
    return lexical::is_iri(s, resource);
}

/** `iri-reference`, in the default resource as @ref is_iri_format. */
// NOLINTNEXTLINE(bugprone-exception-escape)
inline bool is_iri_reference_format(std::string_view s) noexcept {
    return lexical::is_iri_reference(s);
}

/** `iri-reference`, a long one mapped in `resource`. */
inline bool is_iri_reference_format_in(std::string_view s, std::pmr::memory_resource& resource) {
    return lexical::is_iri_reference(s, resource);
}

/**
 The steps of `idn-hostname`, which looks each character up in the tables of IDNA, and of
 `hostname`, which decodes the labels in Punycode and does the same.
*/
inline std::uint64_t idn_format_work(std::string_view s) noexcept {
    return 1 + (std::uint64_t{2} * s.size());
}

}  // namespace detail

/**
 The default format set: the 19 formats that drafts 4 to 2020-12 define, each checked by
 webcpp::lexical.

 They are `date-time`, `date`, `time`, `duration`, `email`, `idn-email`, `hostname`,
 `idn-hostname`, `ipv4`, `ipv6`, `uri`, `uri-reference`, `iri`, `iri-reference`, `uuid`,
 `uri-template`, `json-pointer`, `relative-json-pointer` and `regex`, whatever the dialect of the
 schema: draft 4, which has six of them, asserts the others too. `time` admits a leap second,
 `23:59:60Z`, and `relative-json-pointer` 2020-12's index manipulation, `0+1`. OpenAPI 3.0's own
 names, such as `int32` and `password`, are not in it, and annotate.

 No check allocates, but `iri`'s and `iri-reference`'s for a value that is not ASCII and longer
 than 1,024 bytes once mapped to a URI: a validation takes that from its own allocator, and a
 program that calls the entry's `check` itself from the default resource.

 @return The set, whose entries live as long as the program.
 @see "Formats", in the guide.
*/
[[nodiscard]] inline format_set default_formats() noexcept {
    static const auto entries = std::to_array<format_entry>({
        {.name = "date-time", .check = lexical::is_date_time},
        {.name = "date", .check = lexical::is_date},
        {.name = "time", .check = detail::is_time_format},
        {.name = "duration", .check = lexical::is_duration},
        {.name = "email", .check = lexical::is_email},
        {.name = "idn-email", .check = lexical::is_idn_email},
        {
            .name = "hostname",
            .check = lexical::is_hostname,
            .work = detail::idn_format_work,
        },
        {
            .name = "idn-hostname",
            .check = lexical::is_idn_hostname,
            .work = detail::idn_format_work,
        },
        {.name = "ipv4", .check = lexical::is_ipv4},
        {.name = "ipv6", .check = lexical::is_ipv6},
        {.name = "uri", .check = lexical::is_uri},
        {.name = "uri-reference", .check = lexical::is_uri_reference},
        {.name = "iri", .check = detail::is_iri_format, .check_in = detail::is_iri_format_in},
        {
            .name = "iri-reference",
            .check = detail::is_iri_reference_format,
            .check_in = detail::is_iri_reference_format_in,
        },
        {.name = "uuid", .check = lexical::is_uuid},
        {.name = "uri-template", .check = lexical::is_uri_template},
        {.name = "json-pointer", .check = lexical::is_json_pointer},
        {.name = "relative-json-pointer", .check = detail::is_relative_json_pointer_format},
        {.name = "regex", .check = lexical::is_regex, .work = detail::regex::format_work},
    });
    return entries;
}

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_FORMATS_DEFAULT_FORMATS_HPP
