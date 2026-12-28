// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The judgment of a valid pattern against a backend: the features of the pattern, which lexical's
 `feature_report` found, compared with the backend's table, and the backend's limits and thread
 strategy; and the words a refusal says it in.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_REGEX_JUDGE_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_REGEX_JUDGE_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/errors.hpp>
#include <webcpp/json_schema/regex/regex_policy.hpp>

#include <webcpp/lexical/regex/features.hpp>
#include <webcpp/lexical/regex/walk.hpp>

#include <boost/static_string/static_string.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <string_view>

namespace webcpp::json_schema::detail::regex {

/**
 Whether the policy `R` has an emitter that a walk feeds, and compiles what it wrote: the compiler
 then walks each pattern once, for its features and its text.
*/
template <class R, class Allocator>
concept emits = requires(const R::template emitter<Allocator>& written, std::string_view pattern,
                         const Allocator& allocator, std::size_t step_budget) {
    typename R::template emitter<Allocator>;
    typename R::template emitter<Allocator>(pattern, allocator);
    R::compile_emitted(written, allocator, step_budget);
};

/** What a backend makes of a valid pattern. */
struct judgment {
    /** The features the backend refuses: the pattern is `errc::unsupported_regex` when any. */
    lexical::ecma262::features refused;
    /** The features its table marks `wrong` or `not_measured`. */
    lexical::ecma262::features unverified;
    /** Every reason the pattern is dangerous, accepted or not. */
    regex_danger dangers = regex_danger::none;
};

/**
 Judges a pattern's features against a backend.

 @param found The pattern's features, `core` among them.
 @param table The backend's feature table.
 @param limits The limits the backend proves.
 @param threading The backend's thread strategy.
*/
[[nodiscard]] constexpr judgment judge(lexical::ecma262::features found, const feature_table& table,
                                       regex_engine_limits limits,
                                       regex_thread_safety threading) noexcept {
    judgment j;
    for (std::size_t n = 0; n < lexical::ecma262::feature_count; ++n) {
        const auto f = static_cast<lexical::ecma262::feature>(n);
        if (!found.has(f)) {
            continue;
        }
        switch (table.of(f)) {
            case feature_status::verified: break;
            case feature_status::refused: j.refused.set(f); break;
            case feature_status::wrong:
            case feature_status::not_measured: j.unverified.set(f); break;
        }
    }
    if (!j.unverified.empty()) {
        j.dangers = j.dangers | regex_danger::unverified;
    }
    if (!limits.all()) {
        j.dangers = j.dangers | regex_danger::unbounded;
    }
    if (!threading.proven) {
        j.dangers = j.dangers | regex_danger::unsynchronised;
    }
    return j;
}

/**
 Judges a pattern's features against the policy `R`.

 @tparam R The regex policy.
 @param found The pattern's features.
*/
template <class R>
[[nodiscard]] constexpr judgment judge(lexical::ecma262::features found) noexcept {
    return judge(found, R::features, R::limits, R::threading);
}

/** The words of a refusal, inline: 256 bytes, cut as a diagnostic's texts are. */
using words = boost::static_strings::static_string<256>;

/** The longest prefix of `text` of at most `n` bytes that splits no UTF-8 sequence. */
constexpr std::string_view prefix_at_boundary(std::string_view text, std::size_t n) noexcept {
    if (n >= text.size()) {
        return text;
    }
    // Back off to the lead byte of the sequence the cut would split.
    while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xC0U) == 0x80U) {
        --n;
    }
    text.remove_suffix(text.size() - n);
    return text;
}

/**
 Appends `text` to `out`, as much of it as fits, never part of a UTF-8 sequence.

 Tip: `append` throws only past `max_size()`, which the cut rules out, hence the exemption.
*/
// NOLINTNEXTLINE(bugprone-exception-escape)
inline void append_fitting(words& out, std::string_view text) noexcept {
    const std::string_view kept = prefix_at_boundary(text, out.max_size() - out.size());
    out.append(kept.data(), kept.size());
}

/** Appends `n` in decimal. */
inline void append_number(words& out, std::size_t n) noexcept {
    std::array<char, 24> digits{};
    const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), n);
    append_fitting(out, std::string_view(digits.data(), written.ptr));
}

/** Appends the names of the features of `set`, separated by ", ". */
inline void append_features(words& out, lexical::ecma262::features set) noexcept {
    bool first = true;
    for (std::size_t n = 0; n < lexical::ecma262::feature_count; ++n) {
        const auto f = static_cast<lexical::ecma262::feature>(n);
        if (set.has(f)) {
            append_fitting(out, first ? "" : ", ");
            append_fitting(out, lexical::ecma262::feature_name(f));
            first = false;
        }
    }
}

/**
 The words of the reasons `dangers`, in a fixed order: `unverified` with its features, then
 `unbounded`, then `unsynchronised`, joined by "; ".
*/
inline void append_dangers(words& out, regex_danger dangers,
                           lexical::ecma262::features unverified) noexcept {
    bool first = true;
    const auto next = [&](std::string_view name) noexcept {
        append_fitting(out, first ? "" : "; ");
        append_fitting(out, name);
        first = false;
    };
    if ((dangers & regex_danger::unverified) != regex_danger::none) {
        next("unverified: ");
        append_features(out, unverified);
    }
    if ((dangers & regex_danger::unbounded) != regex_danger::none) {
        next("unbounded");
    }
    if ((dangers & regex_danger::unsynchronised) != regex_danger::none) {
        next("unsynchronised");
    }
}

/**
 Why lexical's walk did not judge a pattern valid within the limits asked: too long, nested past
 the bound asked, or past lexical's ceiling, with the clamp of the bound asked.

 @param walked The walk's answer; its verdict is `too_long` or `beyond_bounds`.
 @param asked The limits the options asked for.
*/
inline words beyond_limits(const lexical::ecma262::walk_result& walked,
                           regex_limits asked) noexcept {
    words out;
    if (walked.verdict == lexical::ecma262::verdict::too_long) {
        append_fitting(out, "longer than regex_limits.max_length, ");
        append_number(out, asked.max_length);
        append_fitting(out, " bytes");
        return out;
    }
    if (walked.nesting_applied < asked.max_nesting) {
        append_fitting(out, "nested past lexical's ceiling of ");
        append_number(out, lexical::ecma262::limits::nesting_ceiling);
        append_fitting(out, "; regex_limits.max_nesting ");
        append_number(out, asked.max_nesting);
        append_fitting(out, " was clamped to it");
        return out;
    }
    append_fitting(out, "nested past regex_limits.max_nesting, ");
    append_number(out, asked.max_nesting);
    return out;
}

/**
 The `what` of a refused pattern: the pattern, then its reason in parentheses. The pattern is cut,
 with "...", so that the reason is kept whole when the two pass 256 bytes; a reason longer than
 half of them is cut too.

 @param pattern The pattern.
 @param reason Why it is refused; empty for the pattern alone.
*/
inline words pattern_and_reason(std::string_view pattern, std::string_view reason) noexcept {
    words out;
    if (reason.empty()) {
        append_fitting(out, pattern);
        return out;
    }
    constexpr std::size_t room = words::static_capacity;
    const std::size_t reason_room = std::min(reason.size(), room / 2);
    const std::size_t pattern_room = room - reason_room - 3;  // " (" and ")"
    const auto fit = [&](std::string_view text, std::size_t room_of_text) noexcept {
        if (text.size() <= room_of_text) {
            append_fitting(out, text);
            return;
        }
        append_fitting(out, prefix_at_boundary(text, room_of_text - 3));
        append_fitting(out, "...");
    };
    fit(pattern, pattern_room);
    append_fitting(out, " (");
    fit(reason, reason_room);
    append_fitting(out, ")");
    return out;
}

}  // namespace webcpp::json_schema::detail::regex

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_REGEX_JUDGE_HPP
