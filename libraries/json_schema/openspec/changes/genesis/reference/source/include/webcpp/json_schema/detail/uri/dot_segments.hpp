// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 RFC 3986 section 5.2.4, the dot segments of a path removed in place: `/a/./b/../c` is `/a/c`.

 It knows no engine, as `rfc3986.hpp` does not.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_URI_DOT_SEGMENTS_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_URI_DOT_SEGMENTS_HPP

#include <webcpp/json_schema/config.hpp>

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace webcpp::json_schema::detail {

/**
 Removes the dot segments of the path at `path`, of `size` bytes, as RFC 3986's pseudocode does.

 An encoded dot, `%2e`, is no dot here: decode the path first. A `..` with no segment before it is
 dropped.

 @return The size of what is left, never more than `size`; the bytes past it are unspecified.
*/
constexpr std::size_t remove_dot_segments(char* path, std::size_t size) noexcept {
    std::size_t read = 0;
    std::size_t written = 0;  // never past `read`, so a write never reaches what is still to read
    const auto remove_last = [&written, path] {
        const std::size_t slash = std::string_view(path, written).rfind('/');
        written = slash == std::string_view::npos ? 0 : slash;
    };
    while (read != size) {
        const std::string_view rest(path + read, size - read);
        if (rest.starts_with("../")) {
            read += 3;
        } else if (rest.starts_with("./") || rest.starts_with("/./")) {
            read += 2;
        } else if (rest.starts_with("/../")) {
            read += 3;
            remove_last();
        } else if (rest == "/." || rest == "/..") {
            if (rest == "/..") {
                remove_last();
            }
            path[written++] = '/';
            read = size;
        } else if (rest == "." || rest == "..") {
            read = size;
        } else {
            // The first segment, with the "/" before it, up to the next one.
            const std::size_t next = read + std::min(rest.find('/', 1), rest.size());
            while (read != next) {
                path[written++] = path[read++];
            }
        }
    }
    return written;
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_URI_DOT_SEGMENTS_HPP
