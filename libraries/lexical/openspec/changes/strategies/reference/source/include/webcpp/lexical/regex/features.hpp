// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The features of an ECMA-262 pattern: the constructs where regex engines were seen to differ
 (json_schema's engine spike, lexical's feasibility study). A backend's table says, per feature,
 whether it is verified; lexical only labels a pattern with the features it uses, each from one
 event of the walk.

 @see "Regular expressions for engines", in the guide.
*/
#ifndef WEBCPP_LEXICAL_REGEX_FEATURES_HPP
#define WEBCPP_LEXICAL_REGEX_FEATURES_HPP

#include <webcpp/lexical/config.hpp>

#include <webcpp/lexical/regex/walk.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace webcpp::lexical::ecma262 {

/**
 A feature of a pattern. The numbers are fixed: a feature is never renumbered nor its number
 reused, and a new one takes the next number.
*/
enum class feature : std::uint8_t {
    /** BMP literals, concatenation, alternation, greedy `*` `+` `?`, `(?:)`: every pattern. */
    core = 0,
    /** A code point above U+FFFF, literal or escaped. */
    literal_astral = 1,
    /** `\\u{...}`. */
    escape_unicode_brace = 2,
    /** An escaped surrogate pair, `\\uD83D\\uDC32`. */
    escape_surrogate_pair = 3,
    /** `\\cX` or `\\0`. */
    escape_control = 4,
    /** `.`. */
    dot = 5,
    /** `\\d` or `\\D`. */
    class_digit = 6,
    /** `\\w` or `\\W`. */
    class_word = 7,
    /** `\\s` or `\\S`. */
    class_space = 8,
    /** `\\D`, `\\W` or `\\S`. */
    class_escape_negated = 9,
    /** `[^...]`. */
    class_inverted = 10,
    /** `[]`. */
    class_empty = 11,
    /** `[^]`. */
    class_inverted_empty = 12,
    /** A range in a class that ends above U+FFFF. */
    class_range_astral = 13,
    /** A class escape or a property inside a class: `[\\d\\s]`, `[^\\W\\d]`. */
    class_holds_escape = 14,
    /** `\\p{...}` of General_Category. */
    property_general_category = 15,
    /** `\\p{...}` of Script. */
    property_script = 16,
    /** `\\p{...}` of Script_Extensions. */
    property_script_extensions = 17,
    /** `\\p{...}` of a binary property. */
    property_binary = 18,
    /** `\\P{...}`. */
    property_negated = 19,
    /** `^`. */
    anchor_start = 20,
    /** `$`. */
    anchor_end = 21,
    /** `\\b` or `\\B`. */
    word_boundary = 22,
    /** A modifier group, `(?i:...)`, `(?-i:...)`. */
    modifier_group = 23,
    /** `^` or `$` under `m`. */
    multiline = 24,
    /** `.` under `s`. */
    dot_all = 25,
    /** Any atom under `i`. */
    ignore_case = 26,
    /** Under `i`, a literal or range whose case orbit leaves ASCII (K and U+212A, s and U+017F). */
    ignore_case_non_ascii = 27,
    /** `\\w`, `\\W`, `\\b`, `\\B` or a property under `i`. */
    ignore_case_class = 28,
    /** `(...)`. */
    group_capturing = 29,
    /** `(?<name>...)`. */
    group_named = 30,
    /** A name an earlier group has (ES2025). */
    group_named_duplicate = 31,
    /** `(?=...)` or `(?!...)`. */
    lookahead = 32,
    /** `(?!...)` or `(?<!...)`. */
    lookaround_negative = 33,
    /** A lookbehind of one fixed width. */
    lookbehind_fixed = 34,
    /** A lookbehind of a bounded, variable width. */
    lookbehind_variable = 35,
    /** A lookbehind of unbounded width. */
    lookbehind_unbounded = 36,
    /** A lookbehind whose top-level alternatives differ in width. */
    lookbehind_unequal_alternatives = 37,
    /** A capturing group or a backreference inside a lookbehind. */
    lookbehind_capture = 38,
    /** `\\N`. */
    backreference = 39,
    /** `\\k<name>`. */
    backreference_named = 40,
    /** A backreference whose target groups all close later in the pattern. */
    backreference_forward = 41,
    /** A backreference to a group inside a quantified atom: its capture reset. */
    backreference_into_quantified = 42,
    /** A backreference under `i`. */
    backreference_ignore_case = 43,
    /** A lazy quantifier. */
    quantifier_lazy = 44,
    /** A quantifier in braces, `{n,m}`. */
    quantifier_counted = 45,
    /** A quantifier bound over 1,000. */
    quantifier_large = 46,
    /** A quantified atom that can match the empty string. */
    quantified_nullable = 47,
};

/** How many features there are. */
inline constexpr std::size_t feature_count = 48;

/**
 The name of a feature: its enumerator, as reports, tables and messages write it.

 @param f A feature; one past the last named is answered with an empty name.
*/
[[nodiscard]] constexpr std::string_view feature_name(feature f) noexcept {
    constexpr std::array<std::string_view, feature_count> names{
        "core",
        "literal_astral",
        "escape_unicode_brace",
        "escape_surrogate_pair",
        "escape_control",
        "dot",
        "class_digit",
        "class_word",
        "class_space",
        "class_escape_negated",
        "class_inverted",
        "class_empty",
        "class_inverted_empty",
        "class_range_astral",
        "class_holds_escape",
        "property_general_category",
        "property_script",
        "property_script_extensions",
        "property_binary",
        "property_negated",
        "anchor_start",
        "anchor_end",
        "word_boundary",
        "modifier_group",
        "multiline",
        "dot_all",
        "ignore_case",
        "ignore_case_non_ascii",
        "ignore_case_class",
        "group_capturing",
        "group_named",
        "group_named_duplicate",
        "lookahead",
        "lookaround_negative",
        "lookbehind_fixed",
        "lookbehind_variable",
        "lookbehind_unbounded",
        "lookbehind_unequal_alternatives",
        "lookbehind_capture",
        "backreference",
        "backreference_named",
        "backreference_forward",
        "backreference_into_quantified",
        "backreference_ignore_case",
        "quantifier_lazy",
        "quantifier_counted",
        "quantifier_large",
        "quantified_nullable",
    };
    const auto n = static_cast<std::size_t>(f);
    return n < names.size() ? names[n] : std::string_view();
}

/** A set of features: room for 128. */
class features {
public:
    /** The empty set. */
    constexpr features() noexcept = default;

    /** Whether the set holds `f`. */
    [[nodiscard]] constexpr bool has(feature f) const noexcept {
        const auto n = static_cast<std::size_t>(f);
        return ((words_[n / 64] >> (n % 64)) & 1U) != 0;
    }

    /** Adds `f`. */
    // lint-std: std::bitset::set
    constexpr features& set(feature f) noexcept {
        const auto n = static_cast<std::size_t>(f);
        words_[n / 64] |= std::uint64_t{1} << (n % 64);
        return *this;
    }

    /** Whether the set is empty. */
    [[nodiscard]] constexpr bool empty() const noexcept { return words_[0] == 0 && words_[1] == 0; }

    /** Whether the two sets share a feature. */
    [[nodiscard]] constexpr bool intersects(features other) const noexcept {
        return (words_[0] & other.words_[0]) != 0 || (words_[1] & other.words_[1]) != 0;
    }

    /** Whether every feature of this set is in `other`. */
    [[nodiscard]] constexpr bool subset_of(features other) const noexcept {
        return (words_[0] & ~other.words_[0]) == 0 && (words_[1] & ~other.words_[1]) == 0;
    }

    /** The union of two sets. */
    [[nodiscard]] constexpr features joined(features other) const noexcept {
        features both = *this;
        both.words_[0] |= other.words_[0];
        both.words_[1] |= other.words_[1];
        return both;
    }

    /** Whether two sets are one. */
    friend constexpr bool operator==(features, features) noexcept = default;

private:
    std::array<std::uint64_t, 2> words_{};
};

/** A visitor that labels a pattern with its features, each from one event. */
struct feature_report {
    /** It handles every event. */
    static constexpr event_set handles = event_set::all();

    /** The features found. */
    features found;

    /** `core`, for every valid pattern. */
    constexpr void on_pattern_begin(const event::pattern_begin& /*e*/) noexcept {
        found.set(feature::core);
    }

    /** Nothing. */
    constexpr void on_pattern_end(const event::pattern_end& /*e*/) noexcept {}

    /** Nothing: alternation is `core`. */
    constexpr void on_alternative(const event::alternative& /*e*/) noexcept {}

    /** Astral code points, escapes, and case folding under `i`. */
    constexpr void on_literal(const event::literal& e) noexcept {
        if (e.code_point > 0xFFFF) {
            found.set(feature::literal_astral);
        }
        record_escape(e.form);
        if (e.at.in_force.i) {
            found.set(feature::ignore_case);
            if (orbit_leaves_ascii(e.code_point, e.code_point)) {
                found.set(feature::ignore_case_non_ascii);
            }
        }
    }

    /** `.`, under `s` or not. */
    constexpr void on_dot(const event::dot& e) noexcept {
        found.set(feature::dot);
        if (e.at.in_force.s) {
            found.set(feature::dot_all);
        }
    }

    /** Anchors and word boundaries, under `m` and `i`. */
    constexpr void on_assertion(const event::assertion& e) noexcept {
        switch (e.kind) {
            case assertion_kind::start:
            case assertion_kind::end:
                found.set(e.kind == assertion_kind::start ? feature::anchor_start
                                                          : feature::anchor_end);
                if (e.at.in_force.m) {
                    found.set(feature::multiline);
                }
                break;
            case assertion_kind::word_boundary:
            case assertion_kind::not_word_boundary:
                found.set(feature::word_boundary);
                if (e.at.in_force.i) {
                    found.set(feature::ignore_case).set(feature::ignore_case_class);
                }
                break;
        }
    }

    /** `\\d`, `\\w`, `\\s` and their negations. */
    constexpr void on_class_escape(const event::class_escape& e) noexcept {
        switch (e.kind) {
            case class_kind::digit: found.set(feature::class_digit); break;
            case class_kind::word: found.set(feature::class_word); break;
            case class_kind::space: found.set(feature::class_space); break;
        }
        if (e.negated) {
            found.set(feature::class_escape_negated);
        }
        if (e.at.in_class) {
            found.set(feature::class_holds_escape);
        }
        if (e.at.in_force.i) {
            found.set(feature::ignore_case);
            if (e.kind == class_kind::word) {
                found.set(feature::ignore_case_class);
            }
        }
    }

    /** `\\p{...}` by kind, negated, in a class, under `i`. */
    constexpr void on_property(const event::property& e) noexcept {
        switch (e.value.which()) {
            case property::kind::general_category:
                found.set(feature::property_general_category);
                break;
            case property::kind::script: found.set(feature::property_script); break;
            case property::kind::script_extensions:
                found.set(feature::property_script_extensions);
                break;
            case property::kind::binary: found.set(feature::property_binary); break;
        }
        if (e.negated) {
            found.set(feature::property_negated);
        }
        if (e.at.in_class) {
            found.set(feature::class_holds_escape);
        }
        if (e.at.in_force.i) {
            found.set(feature::ignore_case).set(feature::ignore_case_class);
        }
    }

    /** `[^`. */
    constexpr void on_class_begin(const event::class_begin& e) noexcept {
        if (e.inverted) {
            found.set(feature::class_inverted);
        }
        if (e.at.in_force.i) {
            found.set(feature::ignore_case);
        }
    }

    /** Astral ranges, endpoint escapes, and case folding under `i`. */
    constexpr void on_class_range(const event::class_range& e) noexcept {
        if (e.last > 0xFFFF) {
            found.set(feature::class_range_astral);
        }
        record_escape(e.first_form);
        record_escape(e.last_form);
        if (e.at.in_force.i && orbit_leaves_ascii(e.first, e.last)) {
            found.set(feature::ignore_case_non_ascii);
        }
    }

    /** `[]` and `[^]`. */
    constexpr void on_class_end(const event::class_end& e) noexcept {
        if (e.items == 0) {
            found.set(e.inverted ? feature::class_inverted_empty : feature::class_empty);
        }
    }

    /** Groups by kind, duplicate names, captures in a lookbehind. */
    constexpr void on_group_begin(const event::group_begin& e) noexcept {
        switch (e.kind) {
            case group_kind::capturing: found.set(feature::group_capturing); break;
            case group_kind::named: found.set(feature::group_named); break;
            case group_kind::modifiers: found.set(feature::modifier_group); break;
            case group_kind::non_capturing: break;
        }
        if (e.duplicate_name) {
            found.set(feature::group_named_duplicate);
        }
        const bool captures = e.kind == group_kind::capturing || e.kind == group_kind::named;
        if (captures && e.at.in_lookbehind) {
            found.set(feature::lookbehind_capture);
        }
    }

    /** Nothing: a group's width is not a feature. */
    constexpr void on_group_end(const event::group_end& /*e*/) noexcept {}

    /** Lookaheads and negative lookarounds. */
    constexpr void on_lookaround_begin(const event::lookaround_begin& e) noexcept {
        if (!e.behind) {
            found.set(feature::lookahead);
        }
        if (e.negative) {
            found.set(feature::lookaround_negative);
        }
    }

    /** Lookbehinds by width. */
    constexpr void on_lookaround_end(const event::lookaround_end& e) noexcept {
        if (!e.behind) {
            return;
        }
        if (e.w.max == width::unbounded) {
            found.set(feature::lookbehind_unbounded);
        } else if (e.w.min != e.w.max) {
            found.set(feature::lookbehind_variable);
        } else {
            found.set(feature::lookbehind_fixed);
        }
        if (e.alternatives > 1 && !e.equal_widths) {
            found.set(feature::lookbehind_unequal_alternatives);
        }
    }

    /** Backreferences and their facts. */
    constexpr void on_backreference(const event::backreference& e) noexcept {
        found.set(e.raw_name.empty() ? feature::backreference : feature::backreference_named);
        if (e.forward) {
            found.set(feature::backreference_forward);
        }
        if (e.into_quantified) {
            found.set(feature::backreference_into_quantified);
        }
        if (e.at.in_lookbehind) {
            found.set(feature::lookbehind_capture);
        }
        if (e.at.in_force.i) {
            found.set(feature::ignore_case).set(feature::backreference_ignore_case);
        }
    }

    /** Lazy, counted, large and nullable quantifiers. */
    constexpr void on_quantifier(const event::quantifier& e) noexcept {
        constexpr std::size_t large = 1000;
        if (!e.greedy) {
            found.set(feature::quantifier_lazy);
        }
        if (e.braces) {
            found.set(feature::quantifier_counted);
        }
        if (e.min > large || (e.max != width::unbounded && e.max > large)) {
            found.set(feature::quantifier_large);
        }
        if (e.atom_width.min == 0) {
            found.set(feature::quantified_nullable);
        }
    }

private:
    /** Records the escape form of a literal or range endpoint. */
    constexpr void record_escape(escape_form form) noexcept {
        switch (form) {
            case escape_form::unicode_brace: found.set(feature::escape_unicode_brace); break;
            case escape_form::surrogate_pair: found.set(feature::escape_surrogate_pair); break;
            case escape_form::control:
            case escape_form::null: found.set(feature::escape_control); break;
            default: break;
        }
    }

    // Whether a code point in [first, last] has a case orbit that leaves ASCII under ECMA-262's
    // simple case folding: a non-ASCII one, or k, K, s or S (U+212A and U+017F fold to them).
    [[nodiscard]] static constexpr bool orbit_leaves_ascii(char32_t first, char32_t last) noexcept {
        if (last >= 0x80) {
            return true;
        }
        constexpr std::array<char32_t, 4> folded_into{U'k', U'K', U's', U'S'};
        return std::ranges::any_of(folded_into,
                                   [&](char32_t c) { return first <= c && c <= last; });
    }
};

/** A pattern's walk and its features. */
struct report {
    /** The walk's answer. */
    walk_result walk;
    /** The features, empty unless the pattern is valid. */
    features found;
};

/**
 The features of `pattern`: its walk with `feature_report`.

 @param pattern Any byte string.
 @param scratch One entry per capturing group (`capturing_groups(pattern)`).
 @param bounds The length and the nesting judged.
*/
[[nodiscard]] constexpr report report_features(std::string_view pattern,
                                               std::span<group_facts> scratch,
                                               limits bounds = {}) noexcept {
    feature_report r;
    const walk_result w = walk(pattern, r, scratch, bounds);
    return {.walk = w, .found = w.verdict == verdict::valid ? r.found : features{}};
}

}  // namespace webcpp::lexical::ecma262

#endif  // WEBCPP_LEXICAL_REGEX_FEATURES_HPP
