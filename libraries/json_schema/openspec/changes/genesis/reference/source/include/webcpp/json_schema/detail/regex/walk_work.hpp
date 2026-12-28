// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_JSON_SCHEMA_DETAIL_REGEX_WALK_WORK_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_REGEX_WALK_WORK_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/lexical/regex.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace webcpp::json_schema::detail::regex {

/** The bytes of a pattern that lexical's walk reads in one step, at least. */
inline constexpr std::size_t walked_unit = 8;

/**
 The steps of lexical's walk of `pattern`, at most: one for each @ref walked_unit bytes, as often as
 the pattern is read. For each group with a name, and each reference to one, the walk reads the
 pattern again up to it, to look for the name; each is written with a `<`.

 A pattern longer than `longest`, the walk's limit, counts one step: nothing reads it.
*/
constexpr std::uint64_t walk_work(std::string_view pattern, std::size_t longest) noexcept {
    if (pattern.size() > longest) {
        return 1;
    }
    const auto names = static_cast<std::uint64_t>(std::ranges::count(pattern, '<'));
    return 1 + ((1 + names) * pattern.size() / walked_unit);
}

/** The steps of the check of the format `regex`. */
inline std::uint64_t format_work(std::string_view text) noexcept {
    return walk_work(text, lexical::max_regex_length);
}

}  // namespace webcpp::json_schema::detail::regex

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_REGEX_WALK_WORK_HPP
