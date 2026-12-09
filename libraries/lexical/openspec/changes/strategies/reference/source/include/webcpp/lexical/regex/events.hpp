// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The events the walk of an ECMA-262 pattern reports, one struct per construct, each with its
 place in the pattern.

 @see "Regular expressions for engines", in the guide.
*/
#ifndef WEBCPP_LEXICAL_REGEX_EVENTS_HPP
#define WEBCPP_LEXICAL_REGEX_EVENTS_HPP

#include <webcpp/lexical/config.hpp>

#include <webcpp/lexical/regex/property.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace webcpp::lexical::ecma262 {

/** The modifiers in force: ECMA-262's flags `i`, `m` and `s`, which a modifier group changes. */
struct modifiers {
    /** ignoreCase. */
    bool i = false;
    /** multiline: `^` and `$` at line terminators. */
    bool m = false;
    /** dotAll: `.` matches line terminators. */
    bool s = false;

    /** Whether two sets of modifiers are one. */
    friend constexpr bool operator==(modifiers, modifiers) noexcept = default;
};

/**
 How many code points a construct matches, at least and at most. Sums and products saturate at
 `unbounded`; a backreference counts as 0 to `unbounded`.
*/
struct width {
    /** What `max` holds when there is no bound. */
    static constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();
    /** The least. */
    std::size_t min = 0;
    /** The most, or `unbounded`. */
    std::size_t max = 0;

    /** Whether two widths are one. */
    friend constexpr bool operator==(width, width) noexcept = default;
};

/** Where an event is, and what is in force there. */
struct place {
    /** The first byte of the construct in the pattern. */
    std::size_t first = 0;
    /** The byte after it. */
    std::size_t last = 0;
    /** The modifiers in force at the construct. */
    ecma262::modifiers in_force;
    /** How many groups and lookarounds are open around it. */
    std::uint8_t depth = 0;
    /** Whether it is inside a lookbehind. */
    bool in_lookbehind = false;
    /** Whether it is inside a class. */
    bool in_class = false;
};

/** How a literal code point was written. */
enum class escape_form : std::uint8_t {
    /** Written as itself. */
    none,
    /** An identity escape of a syntax character, `/`, or `-` in a class: `\\.`. */
    identity,
    /** A control letter: `\\f`, `\\n`, `\\r`, `\\t`, `\\v`, and `\\b` in a class. */
    control_letter,
    /** `\\cX`. */
    control,
    /** `\\0`. */
    null,
    /** `\\xHH`. */
    hex,
    /** `\\uHHHH`. */
    unicode,
    /** `\\uHHHH\\uHHHH`, an escaped surrogate pair joined into one code point. */
    surrogate_pair,
    /** `\\u{H...}`. */
    unicode_brace,
};

/** An assertion's kind. */
enum class assertion_kind : std::uint8_t {
    /** `^`. */
    start,
    /** `$`. */
    end,
    /** `\\b`. */
    word_boundary,
    /** `\\B`. */
    not_word_boundary,
};

/** A class escape's kind, before its negation. */
enum class class_kind : std::uint8_t {
    /** `\\d`. */
    digit,
    /** `\\w`. */
    word,
    /** `\\s`. */
    space,
};

/** A group's kind. */
enum class group_kind : std::uint8_t {
    /** `(...)`. */
    capturing,
    /** `(?<name>...)`. */
    named,
    /** `(?:...)`. */
    non_capturing,
    /** `(?ims-ims:...)`. */
    modifiers,
};

/** The events of a walk, one struct each; a visitor's member `on_<name>` takes one. */
namespace event {

/** The start of the pattern. */
struct pattern_begin {
    /** Where. */
    place at;
    /** The pattern's capturing groups. */
    std::size_t capturing_groups = 0;
};

/** The end of the pattern. */
struct pattern_end {
    /** Where. */
    place at;
    /** The width of the whole pattern. */
    width w;
};

/** A `|`: the alternative it opens. */
struct alternative {
    /** Where. */
    place at;
    /** The index of the alternative it opens in its disjunction, from 1. */
    std::size_t index = 0;
};

/** A code point, in a class or not. */
struct literal {
    /** Where. */
    place at;
    /** The code point; an escaped surrogate pair is one. */
    char32_t code_point = 0;
    /** How it was written. */
    escape_form form = escape_form::none;
};

/** `.`. */
struct dot {
    /** Where. */
    place at;
};

/** `^`, `$`, `\\b` or `\\B`. */
struct assertion {
    /** Where. */
    place at;
    /** Which. */
    assertion_kind kind = assertion_kind::start;
};

/** `\\d`, `\\D`, `\\w`, `\\W`, `\\s` or `\\S`, in a class or not. */
struct class_escape {
    /** Where. */
    place at;
    /** Which class. */
    class_kind kind = class_kind::digit;
    /** Whether it is the upper-case, negated form. */
    bool negated = false;
};

/** `\\p{...}` or `\\P{...}`, in a class or not. */
struct property {
    /** Where. */
    place at;
    /** The property, resolved by `lookup_property`. */
    ecma262::property value{ecma262::property::kind::binary, 0};
    /** Whether it is `\\P`. */
    bool negated = false;
};

/** `[` or `[^`. */
struct class_begin {
    /** Where. */
    place at;
    /** Whether it is `[^`. */
    bool inverted = false;
};

/** A range in a character class, such as `a-z`. */
struct class_range {
    /** Where. */
    place at;
    /** The first code point. */
    char32_t first = 0;
    /** The last. */
    char32_t last = 0;
    /** How the first code point was written. */
    escape_form first_form = escape_form::none;
    /** How the last code point was written. */
    escape_form last_form = escape_form::none;
};

/** A class's `]`. */
struct class_end {
    /** Where. */
    place at;
    /** Its items: literals, ranges, escapes and properties; 0 for `[]` and `[^]`. */
    std::size_t items = 0;
    /** Whether the class is inverted, `[^...]`. */
    bool inverted = false;
};

/** A group's opening. */
struct group_begin {
    /** Where. */
    place at;
    /** Which kind. */
    group_kind kind = group_kind::non_capturing;
    /** Its number, from 1, for a capturing or named group; else 0. */
    std::size_t number = 0;
    /** Its name as written, `\\u` escapes included; empty but for a named group. */
    std::string_view raw_name;
    /** Whether an earlier group of the pattern has its name (ES2025's duplicate names). */
    bool duplicate_name = false;
    /** The modifiers a modifier group turns on. */
    modifiers set;
    /** The modifiers it turns off. */
    modifiers cleared;
};

/** A group's `)`. */
struct group_end {
    /** Where. */
    place at;
    /** Which kind. */
    group_kind kind = group_kind::non_capturing;
    /** Its number, or 0. */
    std::size_t number = 0;
    /** Its width. */
    width w;
};

/** `(?=`, `(?!`, `(?<=` or `(?<!`. */
struct lookaround_begin {
    /** Where. */
    place at;
    /** Whether it is a lookbehind. */
    bool behind = false;
    /** Whether it is negative. */
    bool negative = false;
};

/** A lookaround's `)`. */
struct lookaround_end {
    /** Where. */
    place at;
    /** Whether it is a lookbehind. */
    bool behind = false;
    /** Whether it is negative. */
    bool negative = false;
    /** The width of what it holds. */
    width w;
    /** How many top-level alternatives it holds. */
    std::size_t alternatives = 1;
    /** Whether every top-level alternative has one fixed width, the same for all. */
    bool equal_widths = true;
};

/** `\\N` or `\\k<name>`. */
struct backreference {
    /** Where. */
    place at;
    /** The group's number; for a name, the first group of that name. */
    std::size_t group = 0;
    /** How many groups have its name: several under ES2025's duplicate names, 1 for `\\N`. */
    std::size_t groups_of_name = 1;
    /** The name as written, `\\u` escapes included; empty for `\\N`. */
    std::string_view raw_name;
    /**
     Whether no referenced group's closing parenthesis precedes the reference in the pattern.

     Matching order can differ from source order. In `(?<=\\1(a))b`, this is true, and ECMA-262
     evaluates `(a)` before `\\1` inside the lookbehind.
    */
    bool forward = false;
    /** Whether a group it names lies inside a quantified atom, whose captures ECMA-262 resets at
        each iteration. */
    bool into_quantified = false;
};

/** `*`, `+`, `?`, `{n}`, `{n,}` or `{n,m}`, lazy or not, after the atom it repeats. */
struct quantifier {
    /** Where. */
    place at;
    /** The least count, saturated at `width::unbounded - 1`. */
    std::size_t min = 0;
    /** The most, saturated at `width::unbounded - 1`, or `width::unbounded` when absent. */
    std::size_t max = 0;
    /** Whether it is greedy (no `?` after it). */
    bool greedy = true;
    /** Whether it is written with braces, `{n}`, `{n,}` or `{n,m}`. */
    bool braces = false;
    /** The first byte of the atom it repeats. */
    std::size_t atom_first = 0;
    /** The width of that atom. */
    width atom_width;
    /** The number of the first capturing group inside the atom. */
    std::size_t first_group = 0;
    /** The number after the last; equal to `first_group` when the atom holds none. */
    std::size_t end_group = 0;
    /** The lower bound's digits in the pattern, empty for `*`, `+`, or `?`. */
    std::string_view raw_min;
    /** The upper bound's digits in the pattern, the same as `raw_min` for `{n}` and empty for
        `{n,}`, `*`, `+`, and `?`. */
    std::string_view raw_max;
};

}  // namespace event

/**
 What the walk learns of one capturing group before its events, from the text: an entry of the
 scratch table the caller gives a walk whose visitor handles backreferences.
*/
struct group_facts {
    /** The byte of the group's `(`. */
    std::size_t open = 0;
    /** The byte of the group's `)`. */
    std::size_t close = 0;
    /** The number of the next group with the same name, 0 when none: the groups of a name are a
        chain from the first, so a backreference finds them all without reading the text again. */
    std::size_t next_of_name = 0;
    /** Whether the group has a name. */
    bool named = false;
    /** Whether the group lies inside a quantified atom, itself included. */
    bool quantified = false;
};

/** The events, by name: a visitor declares those it handles as a set of them. */
enum class event_kind : std::uint32_t {
    /** `event::pattern_begin`. */
    pattern_begin = 1U << 0U,
    /** `event::pattern_end`. */
    pattern_end = 1U << 1U,
    /** `event::alternative`. */
    alternative = 1U << 2U,
    /** `event::literal`. */
    literal = 1U << 3U,
    /** `event::dot`. */
    dot = 1U << 4U,
    /** `event::assertion`. */
    assertion = 1U << 5U,
    /** `event::class_escape`. */
    class_escape = 1U << 6U,
    /** `event::property`. */
    property = 1U << 7U,
    /** `event::class_begin`. */
    class_begin = 1U << 8U,
    /** `event::class_range`. */
    class_range = 1U << 9U,
    /** `event::class_end`. */
    class_end = 1U << 10U,
    /** `event::group_begin`. */
    group_begin = 1U << 11U,
    /** `event::group_end`. */
    group_end = 1U << 12U,
    /** `event::lookaround_begin`. */
    lookaround_begin = 1U << 13U,
    /** `event::lookaround_end`. */
    lookaround_end = 1U << 14U,
    /** `event::backreference`. */
    backreference = 1U << 15U,
    /** `event::quantifier`. */
    quantifier = 1U << 16U,
};

/** A set of events: the ones a visitor handles. */
class event_set {
public:
    /** The empty set. */
    constexpr event_set() noexcept = default;

    /** The set of one event. */
    // NOLINTNEXTLINE(google-explicit-constructor,hicpp-explicit-conversions,misc-explicit-constructor)
    constexpr event_set(event_kind kind) noexcept : bits_(static_cast<std::uint32_t>(kind)) {}

    /** Every event. */
    [[nodiscard]] static constexpr event_set all() noexcept {
        event_set every;
        every.bits_ = (1U << 17U) - 1U;
        return every;
    }

    /** Whether the set holds `kind`. */
    [[nodiscard]] constexpr bool has(event_kind kind) const noexcept {
        return (bits_ & static_cast<std::uint32_t>(kind)) != 0;
    }

    /** The union of two sets. */
    friend constexpr event_set operator|(event_set a, event_set b) noexcept {
        a.bits_ |= b.bits_;
        return a;
    }

    /** Whether two sets are one. */
    friend constexpr bool operator==(event_set, event_set) noexcept = default;

private:
    std::uint32_t bits_ = 0;
};

/** The union of two events, as a set. */
constexpr event_set operator|(event_kind a, event_kind b) noexcept {
    return event_set(a) | event_set(b);
}

}  // namespace webcpp::lexical::ecma262

#endif  // WEBCPP_LEXICAL_REGEX_EVENTS_HPP
