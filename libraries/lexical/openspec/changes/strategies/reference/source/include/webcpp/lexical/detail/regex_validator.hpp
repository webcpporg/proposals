// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The syntax of ECMA-262's Pattern[+UnicodeMode] and its early errors: a recursive-descent reader
// over well-formed UTF-8 that answers whether a pattern is one, and allocates nothing. What it
// needs to know of the whole pattern, the number of its groups, the groups a name names and where
// a group sits among the disjunctions, it reads again from the text when it needs it. The same
// reader, given a sink, reports each construct to it: the walk's second pass.

#ifndef WEBCPP_LEXICAL_DETAIL_REGEX_VALIDATOR_HPP
#define WEBCPP_LEXICAL_DETAIL_REGEX_VALIDATOR_HPP

#include <webcpp/lexical/config.hpp>

#include <webcpp/lexical/detail/regex_tables.hpp>
#include <webcpp/lexical/detail/regex_unicode.hpp>
#include <webcpp/lexical/detail/utf8.hpp>
#include <webcpp/lexical/regex/events.hpp>
#include <webcpp/lexical/regex/property.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace webcpp::lexical::detail {

/** What the validator answers of a pattern. */
enum class regex_verdict : std::uint8_t {
    /** An ECMA-262 pattern in u mode. */
    valid,
    /** Not an ECMA-262 pattern in u mode: a SyntaxError in JavaScript. */
    invalid,
    /** Nested deeper than the validator reads, and not judged. */
    beyond_bounds,
};

/** A pattern's verdict, and why when it is not valid. */
struct regex_check {
    /** The verdict. */
    regex_verdict verdict = regex_verdict::valid;
    /** Why the pattern is not valid, a literal; empty when it is. */
    std::string_view why;
    /** The byte where the fault was found; 0 when valid. */
    std::size_t offset = 0;
    /** The capturing groups the pattern holds; counted before its grammar is read. */
    std::size_t groups = 0;
};

/** The modifiers in force that the syntax reads: whether a pattern's text is under them. */
struct regex_place {
    /** Where the group that opens the disjunction starts, `npos` for the pattern's own. */
    std::size_t disjunction = std::string_view::npos;
    /** Which of the disjunction's alternatives holds the place, from 0. */
    std::size_t alternative = 0;
};

/** The code point at byte `at` of the well-formed UTF-8 `s` and the byte after it, or nothing. */
constexpr std::optional<char32_t> code_point_at(std::string_view s, std::size_t at,
                                                std::size_t* next = nullptr) noexcept {
    std::size_t i = at;
    char32_t cp = 0;
    if (!decode_utf8(s, i, cp)) {
        return std::nullopt;
    }
    if (next != nullptr) {
        *next = i;
    }
    return cp;
}

/** The value of the hexadecimal digit `c`, or nothing. */
constexpr std::optional<unsigned> hex_value(char32_t c) noexcept {
    if (c >= '0' && c <= '9') {
        return static_cast<unsigned>(c - '0');
    }
    if (c >= 'a' && c <= 'f') {
        return static_cast<unsigned>(c - 'a') + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return static_cast<unsigned>(c - 'A') + 10;
    }
    return std::nullopt;
}

/** `s.substr(at, count)` that cannot throw: the bytes of `s` from `at`, none past its end. */
constexpr std::string_view slice(std::string_view s, std::size_t at,
                                 std::size_t count = std::string_view::npos) noexcept {
    if (at >= s.size()) {
        return {};
    }
    return {s.data() + at, std::min(count, s.size() - at)};
}

/** `count` hexadecimal digits at byte `at` of `s`, as a number, moving `at` past them. */
constexpr std::optional<char32_t> hex_digits(std::string_view s, std::size_t& at,
                                             std::size_t count) noexcept {
    char32_t value = 0;
    for (std::size_t k = 0; k < count; ++k) {
        const std::optional<unsigned> digit =
            at + k < s.size() ? hex_value(static_cast<unsigned char>(s[at + k])) : std::nullopt;
        if (!digit) {
            return std::nullopt;
        }
        value = static_cast<char32_t>((value * 16) + *digit);
    }
    at += count;
    return value;
}

/**
 The code point of the escape after `\\u` at byte `at` of `s`, `{X...}` up to 10FFFF or `XXXX`, an
 escaped surrogate pair joined into one, moving `at` past it; nothing for a malformed one.
*/
constexpr std::optional<char32_t> unicode_escape(std::string_view s, std::size_t& at) noexcept {
    if (at < s.size() && s[at] == '{') {
        std::size_t i = at + 1;
        char32_t value = 0;
        std::size_t digits = 0;
        for (; i < s.size() && s[i] != '}'; ++i, ++digits) {
            const std::optional<unsigned> digit = hex_value(static_cast<unsigned char>(s[i]));
            if (!digit) {
                return std::nullopt;
            }
            value = static_cast<char32_t>((value * 16) + *digit);
            if (value > 0x10FFFF) {
                return std::nullopt;
            }
        }
        if (digits == 0 || i == s.size()) {
            return std::nullopt;
        }
        at = i + 1;
        return value;
    }
    const std::optional<char32_t> high = hex_digits(s, at, 4);
    if (!high || *high < 0xD800 || *high > 0xDBFF || slice(s, at, 2) != "\\u") {
        return high;
    }
    std::size_t after = at + 2;
    const std::optional<char32_t> low = hex_digits(s, after, 4);
    if (!low || *low < 0xDC00 || *low > 0xDFFF) {
        return high;
    }
    at = after;
    return static_cast<char32_t>(0x10000 + ((*high - 0xD800) << 10U) + (*low - 0xDC00));
}

/**
 The next code point of a group's name at byte `at` of `s`, a `\\u` escape decoded, moving `at`
 past it; nothing at the name's `>`, at the end, or on a malformed escape.
*/
constexpr std::optional<char32_t> name_code_point(std::string_view s, std::size_t& at) noexcept {
    if (at >= s.size() || s[at] == '>') {
        return std::nullopt;
    }
    if (s[at] != '\\') {
        return code_point_at(s, at, &at);
    }
    if (at + 1 >= s.size() || s[at + 1] != 'u') {
        return std::nullopt;
    }
    at += 2;
    return unicode_escape(s, at);
}

/** Whether the names that start at bytes `a` and `b` of `s`, after their `<`, are one. */
constexpr bool same_name(std::string_view s, std::size_t a, std::size_t b) noexcept {
    while (true) {
        const std::optional<char32_t> x = name_code_point(s, a);
        const std::optional<char32_t> y = name_code_point(s, b);
        if (x != y) {
            return false;
        }
        if (!x) {
            return true;
        }
    }
}

/**
 What the pattern's text holds at a byte, read by `next_token`: a parenthesis, a `|`, or anything
 else, an escape and a whole class each one token.
*/
enum class regex_token : std::uint8_t {
    /** A `(`. */
    open,
    /** A `)`. */
    close,
    /** A `|`. */
    bar,
    /** Anything else: a code point, an escape or a class. */
    other,
};

/** The token at byte `at` of `s`, moving `at` past it. An ill-formed byte reads as other. */
constexpr regex_token next_token(std::string_view s, std::size_t& at) noexcept {
    const char c = s[at];
    if (c == '[') {
        for (++at; at < s.size() && s[at] != ']'; ++at) {
            at += s[at] == '\\' ? 1 : 0;
        }
        at = std::min(at + 1, s.size());
        return regex_token::other;
    }
    if (c == '\\') {
        ++at;
        if (at == s.size()) {
            return regex_token::other;
        }
    }
    if (!code_point_at(s, at, &at)) {
        ++at;
    }
    switch (c) {
        case '(': return regex_token::open;
        case ')': return regex_token::close;
        case '|': return regex_token::bar;
        default: return regex_token::other;
    }
}

/** Whether the `(` at byte `at` of `s` opens a named group, `(?<` and no `=` or `!` after. */
constexpr bool opens_named_group(std::string_view s, std::size_t at) noexcept {
    return slice(s, at, 3) == "(?<" && at + 3 < s.size() && s[at + 3] != '=' && s[at + 3] != '!';
}

/** Whether the `(` at byte `at` of `s` opens a group that captures. */
constexpr bool opens_capture(std::string_view s, std::size_t at) noexcept {
    return slice(s, at, 2) != "(?" || opens_named_group(s, at);
}

/** The decimal digits at byte `at` of `s`, moving `at` past them. */
constexpr std::string_view decimal_digits(std::string_view s, std::size_t& at) noexcept {
    const std::size_t first = at;
    for (; at < s.size() && s[at] >= '0' && s[at] <= '9'; ++at) {
    }
    return slice(s, first, at - first);
}

/** Whether one decimal count exceeds another, even beyond the width type's range. */
constexpr bool decimal_greater(std::string_view a, std::string_view b) noexcept {
    a.remove_prefix(std::min(a.find_first_not_of('0'), a.size()));
    b.remove_prefix(std::min(b.find_first_not_of('0'), b.size()));
    return a.size() == b.size() ? a > b : a.size() > b.size();
}

/** A decimal count for width arithmetic, saturating before the arithmetic would wrap. */
constexpr std::size_t decimal_width(std::string_view digits) noexcept {
    constexpr std::size_t limit = ecma262::width::unbounded;
    std::size_t value = 0;
    for (const char c : digits) {
        const auto digit = static_cast<std::size_t>(c - '0');
        if (value > (limit - digit) / 10) {
            return limit;
        }
        value = (value * 10) + digit;
    }
    return value;
}

/** A counted quantifier's decimal bounds. An empty `max` means the upper bound is absent. */
struct brace_counts {
    std::string_view min;
    std::string_view max;
};

/** `{n}`, `{n,}` or `{n,m}` at byte `at`, moving `at` past it on success. */
constexpr std::optional<brace_counts> braces(std::string_view s, std::size_t& at) noexcept {
    if (at >= s.size() || s[at] != '{') {
        return std::nullopt;
    }
    std::size_t i = at + 1;
    const std::string_view min = decimal_digits(s, i);
    if (min.empty()) {
        return std::nullopt;
    }
    std::string_view max = min;
    if (i < s.size() && s[i] == ',') {
        ++i;
        max = decimal_digits(s, i);
    }
    if (i >= s.size() || s[i] != '}') {
        return std::nullopt;
    }
    at = i + 1;
    return brace_counts{.min = min, .max = max};
}

/** Whether a quantifier starts at byte `at` of `s`: `*`, `+`, `?` or braces. */
constexpr bool quantifier_at(std::string_view s, std::size_t at) noexcept {
    if (at >= s.size()) {
        return false;
    }
    const char c = s[at];
    if (c == '*' || c == '+' || c == '?') {
        return true;
    }
    return c == '{' && braces(s, at).has_value();
}

/** A pass that reports nothing: the validator, `is_regex`'s reader. */
struct null_regex_sink {
    /** Whether the reader builds and sends events. */
    static constexpr bool enabled = false;
    /** Whether the events need the facts of the scratch table. */
    static constexpr bool needs_facts = false;
    /** Whether sending an event never throws. */
    static constexpr bool nothrow = true;
};

/** What a pass learns of one capturing group before its events. */
using regex_group_facts = ecma262::group_facts;

/** Saturating arithmetic of widths. */
constexpr std::size_t width_add(std::size_t a, std::size_t b) noexcept {
    constexpr std::size_t unbounded = ecma262::width::unbounded;
    return (a == unbounded || b == unbounded || a > unbounded - b) ? unbounded : a + b;
}

constexpr std::size_t width_mul(std::size_t a, std::size_t b) noexcept {
    constexpr std::size_t unbounded = ecma262::width::unbounded;
    if (a == 0 || b == 0) {
        return 0;
    }
    return (a == unbounded || b == unbounded || a > unbounded / b) ? unbounded : a * b;
}

/**
 The reader of one pattern, well-formed UTF-8: `run` reads it once and answers it. With
 `null_regex_sink` it is the validator; with another sink, the same reading reports each construct
 to it (the walk's second pass).

 Tip: the reader descends into a group by calling itself, from `disjunction` through `group` and
 back, which `max_nesting` bounds; each of those functions is exempt from misc-no-recursion for
 that reason.
*/
template <class Sink>
class basic_regex_reader {
public:
    /** The deepest groups may nest that the reader reads; deeper is `beyond_bounds`. */
    static constexpr std::size_t nesting_limit = 64;

    /** A reader of `pattern`, well-formed UTF-8, judging groups nested at most `max_nesting`. */
    constexpr basic_regex_reader(std::string_view pattern, std::size_t max_nesting) noexcept
        requires(!Sink::enabled)
        : p_(pattern),
          requested_(max_nesting),
          max_nesting_(std::min(max_nesting, nesting_limit)) {}

    /** A reader that reports to `sink`, with the facts of `facts`, one per capturing group. */
    constexpr basic_regex_reader(std::string_view pattern, std::size_t max_nesting, Sink& sink,
                                 std::span<const regex_group_facts> facts) noexcept(Sink::nothrow)
        requires(Sink::enabled)
        : p_(pattern),
          requested_(max_nesting),
          max_nesting_(std::min(max_nesting, nesting_limit)),
          sink_(&sink),
          facts_(facts) {}

    /** Reads the pattern and answers it. */
    constexpr regex_check run() noexcept(Sink::nothrow) {
        count_groups();
        if constexpr (Sink::enabled) {
            if (!emit(ecma262::event::pattern_begin{
                    .at = place(0, 0, {}),
                    .capturing_groups = groups_,
                })) {
                return check_;
            }
        }
        const disjunction_info whole = disjunction({});
        if (!failed() && more()) {
            fail(peek() == ')' ? "an unmatched )" : "an unexpected character");
        }
        if constexpr (Sink::enabled) {
            if (!failed()) {
                emit(ecma262::event::pattern_end{
                    .at = place(p_.size(), p_.size(), {}),
                    .w = whole.w,
                });
            }
        }
        check_.groups = groups_;
        return check_;
    }

    /** Whether the sink stopped the reading. */
    [[nodiscard]] constexpr bool stopped() const noexcept { return stopped_; }

    /**
     The facts a capturing group's `(` at byte `open` gives: where it opens, whether it is named,
     and, when an earlier group has its name, the link from the last of them to it. Linking reads
     the earlier named groups through the table, never the text.
    */
    static constexpr void record_open(std::string_view pattern, std::size_t group, std::size_t open,
                                      std::span<regex_group_facts> facts) noexcept {
        if (group == 0 || group > facts.size()) {
            return;
        }
        regex_group_facts& g = facts[group - 1];
        g.open = open;
        g.named = opens_named_group(pattern, open);
        if (!g.named) {
            return;
        }
        for (std::size_t earlier = group - 1; earlier != 0; --earlier) {
            regex_group_facts& e = facts[earlier - 1];
            if (e.named && same_name(pattern, e.open + 3, open + 3)) {
                e.next_of_name = group;
                return;
            }
        }
    }

    /**
     The facts a group's `)` at byte `close` gives: where group `group` (0 when it does not
     capture) closes, and, when a quantifier follows, that the groups `first_inside` to `last`
     lie inside a quantified atom.
    */
    static constexpr void record_close(std::size_t group, std::size_t first_inside,
                                       std::size_t last, std::size_t close, bool quantified,
                                       std::span<regex_group_facts> facts) noexcept {
        if (group != 0 && group <= facts.size()) {
            facts[group - 1].close = close;
        }
        if (!quantified) {
            return;
        }
        for (std::size_t g = std::max<std::size_t>(first_inside, 1); g <= last && g <= facts.size();
             ++g) {
            facts[g - 1].quantified = true;
        }
    }

    /**
     Fills `facts`, one per capturing group of the valid `pattern`: where each closes, and whether
     it lies inside a quantified atom. One scan of the text; the stack of open groups is bounded by
     the nesting the pattern was judged at.
    */
    static constexpr void fill_facts(std::string_view pattern,
                                     std::span<regex_group_facts> facts) noexcept {
        struct open_group {
            std::size_t group = 0;  // its number from 1, or 0 when it does not capture
            std::size_t first_inside = 0;
        };

        std::array<open_group, nesting_limit + 1> stack{};
        std::size_t depth = 0;
        std::size_t groups = 0;
        for (std::size_t at = 0; at < pattern.size();) {
            const std::size_t token = at;
            switch (next_token(pattern, at)) {
                case regex_token::open:
                    if (depth < stack.size()) {
                        const bool capture = opens_capture(pattern, token);
                        if (capture) {
                            record_open(pattern, groups + 1, token, facts);
                        }
                        stack[depth] = {
                            .group = capture ? ++groups : 0,
                            .first_inside = capture ? groups : groups + 1,
                        };
                    }
                    ++depth;
                    break;
                case regex_token::close:
                    if (depth == 0) {
                        break;
                    }
                    --depth;
                    if (depth < stack.size()) {
                        record_close(stack[depth].group, stack[depth].first_inside, groups, token,
                                     quantifier_at(pattern, at), facts);
                    }
                    break;
                case regex_token::bar:
                case regex_token::other: break;
            }
        }
    }

private:
    /** The modifiers in force, ECMA-262's flags. */
    using flags = ecma262::modifiers;

    /** What a disjunction answers: its width, and its alternatives'. */
    struct disjunction_info {
        ecma262::width w;
        std::size_t alternatives = 1;
        bool equal_widths = true;
    };

    static constexpr char32_t none = 0xFFFFFFFF;
    // The longest \p{...} body that may name a property: past it, none does.
    static constexpr std::size_t longest_property = 64;

    std::string_view p_;
    std::size_t i_ = 0;
    std::size_t requested_;
    std::size_t max_nesting_;
    std::size_t depth_ = 0;
    std::size_t groups_ = 0;
    regex_check check_;
    Sink* sink_ = nullptr;
    std::span<const regex_group_facts> facts_;
    std::size_t next_group_ = 0;
    std::size_t lookbehinds_ = 0;
    bool in_class_ = false;
    bool stopped_ = false;

    [[nodiscard]] constexpr bool failed() const noexcept {
        return check_.verdict != regex_verdict::valid;
    }

    constexpr void fail(std::string_view why,
                        regex_verdict verdict = regex_verdict::invalid) noexcept {
        if (failed()) {
            return;
        }
        check_ = {.verdict = verdict, .why = why, .offset = i_};
    }

    // Events.

    [[nodiscard]] constexpr ecma262::place place(std::size_t first, std::size_t last,
                                                 flags f) const noexcept {
        return {
            .first = first,
            .last = last,
            .in_force = f,
            .depth = static_cast<std::uint8_t>(depth_),
            .in_lookbehind = lookbehinds_ > 0,
            .in_class = in_class_,
        };
    }

    // Sends an event; false, the reading ended, when the sink stops it.
    template <class Event>
    constexpr bool emit(const Event& e) noexcept(Sink::nothrow) {
        if constexpr (Sink::enabled) {
            if (failed() || sink_->on(e)) {
                return !failed();
            }
            stopped_ = true;
            fail("the visitor stopped the walk");
            return false;
        }
        return true;
    }

    [[nodiscard]] constexpr bool more() const noexcept { return i_ < p_.size(); }

    // The code point `ahead` code points after i_, or none past the end.
    [[nodiscard]] constexpr char32_t peek(std::size_t ahead = 0) const noexcept {
        std::size_t at = i_;
        for (std::size_t k = 0; k < ahead && at < p_.size(); ++k) {
            code_point_at(p_, at, &at);
        }
        if (at >= p_.size()) {
            return none;
        }
        return code_point_at(p_, at).value_or(none);
    }

    constexpr char32_t take() noexcept {
        const char32_t c = peek();
        if (more()) {
            code_point_at(p_, i_, &i_);
        }
        return c;
    }

    constexpr bool eat(char32_t c) noexcept {
        if (peek() != c) {
            return false;
        }
        take();
        return true;
    }

    // The whole pattern.

    // Counts the groups that capture: a backreference may name one after it.
    constexpr void count_groups() noexcept {
        for (std::size_t at = 0; at < p_.size();) {
            const std::size_t token = at;
            if (next_token(p_, at) == regex_token::open && opens_capture(p_, token)) {
                ++groups_;
            }
        }
    }

    // Whether some group of the pattern is named as the name at byte `name` is.
    [[nodiscard]] constexpr bool has_group_named(std::size_t name) const noexcept {
        for (std::size_t at = 0; at < p_.size();) {
            const std::size_t token = at;
            if (next_token(p_, at) == regex_token::open && opens_named_group(p_, token) &&
                same_name(p_, token + 3, name)) {
                return true;
            }
        }
        return false;
    }

    // The number of the first group named as the name at byte `name` is, through the table of
    // facts; 0 when none is.
    [[nodiscard]] constexpr std::size_t first_group_named(std::size_t name) const noexcept {
        for (std::size_t number = 1; number <= facts_.size(); ++number) {
            const regex_group_facts& g = facts_[number - 1];
            if (g.named && same_name(p_, g.open + 3, name)) {
                return number;
            }
        }
        return 0;
    }

    // The disjunctions that hold the `(` at byte `target`, outermost first, into `places`; how
    // many there are.
    [[nodiscard]] constexpr std::size_t places_of(
        std::size_t target, std::array<regex_place, nesting_limit + 1>& places) const noexcept {
        std::size_t count = 1;
        places[0] = {};
        for (std::size_t at = 0; at < target;) {
            const std::size_t token = at;
            switch (next_token(p_, at)) {
                case regex_token::open:
                    places[count++] = {.disjunction = token, .alternative = 0};
                    break;
                case regex_token::close: --count; break;
                case regex_token::bar: ++places[count - 1].alternative; break;
                case regex_token::other: break;
            }
        }
        return count;
    }

    // ECMA-262 2025 (22.2.1.1): two groups may share a name only when no match can hold both,
    // that is when some disjunction holds them in different alternatives. Checking each named
    // group, at `open`, against the last one before it of the same name checks every pair.
    // Whether an earlier group has the name: then the group's name is a duplicate.
    constexpr bool check_duplicate_name(std::size_t open) noexcept {
        std::size_t last = std::string_view::npos;
        for (std::size_t at = 0; at < open;) {
            const std::size_t token = at;
            if (next_token(p_, at) == regex_token::open && opens_named_group(p_, token) &&
                same_name(p_, token + 3, open + 3)) {
                last = token;
            }
        }
        if (last == std::string_view::npos) {
            return false;
        }
        std::array<regex_place, nesting_limit + 1> earlier{};
        std::array<regex_place, nesting_limit + 1> later{};
        const std::size_t levels = std::min(places_of(last, earlier), places_of(open, later));
        for (std::size_t level = 0; level < levels; ++level) {
            if (earlier[level].disjunction != later[level].disjunction) {
                break;
            }
            if (earlier[level].alternative != later[level].alternative) {
                return true;
            }
        }
        fail("a duplicate group name");
        return true;
    }

    // Names and escapes.

    // RegExpIdentifierName, then `>`; at i_.
    constexpr bool group_name() noexcept {
        std::size_t at = i_;
        for (bool first = true;; first = false) {
            if (at < p_.size() && p_[at] == '>') {
                if (first) {
                    fail("an empty group name");
                    return false;
                }
                i_ = at + 1;
                return true;
            }
            const std::optional<char32_t> c = name_code_point(p_, at);
            if (!c) {
                fail("an unterminated group name, or a malformed escape in one");
                return false;
            }
            if (first ? !is_name_start(*c) : !is_name_part(*c)) {
                fail("a group name's character that no identifier holds there");
                return false;
            }
        }
    }

    // `\p{...}` or `\P{...}`, after the p or the P: the property, resolved by the one lookup.
    constexpr std::optional<ecma262::property> property() noexcept(Sink::nothrow) {
        if (!eat('{')) {
            fail("a \\p without {");
            return std::nullopt;
        }
        const std::size_t first = i_;
        while (more() && peek() != '}') {
            take();
        }
        if (!eat('}')) {
            fail("an unterminated \\p{");
            return std::nullopt;
        }
        const std::string_view body = slice(p_, first, i_ - 1 - first);
        const std::optional<ecma262::property> found =
            body.size() <= longest_property ? ecma262::lookup_property(body) : std::nullopt;
        if (!found) {
            fail("an unknown property or value in \\p{...}");
        }
        return found;
    }

    // `\u` and its escape, after the u, as a code point; `form` says how it was written.
    constexpr std::optional<char32_t> unicode(ecma262::escape_form& form) noexcept(Sink::nothrow) {
        const std::size_t first = i_;
        const bool brace = first < p_.size() && p_[first] == '{';
        const std::optional<char32_t> c = unicode_escape(p_, i_);
        if (!c) {
            fail("a malformed \\u escape");
            return c;
        }
        if (brace) {
            form = ecma262::escape_form::unicode_brace;
        } else {
            form = i_ - first > 4 ? ecma262::escape_form::surrogate_pair
                                  : ecma262::escape_form::unicode;
        }
        return c;
    }

    // Disjunctions.

    // NOLINTNEXTLINE(misc-no-recursion)
    constexpr disjunction_info disjunction(flags f) noexcept(Sink::nothrow) {
        const ecma262::width first = alternative(f);
        disjunction_info info{
            .w = first,
            .alternatives = 1,
            .equal_widths = first.min == first.max,
        };
        while (!failed() && peek() == '|') {
            const std::size_t at = i_;
            take();
            ++info.alternatives;
            if (!emit(ecma262::event::alternative{
                    .at = place(at, i_, f),
                    .index = info.alternatives - 1,
                })) {
                return info;
            }
            const ecma262::width next = alternative(f);
            info.w.min = std::min(info.w.min, next.min);
            info.w.max = std::max(info.w.max, next.max);
            info.equal_widths = info.equal_widths && next.min == next.max && next.min == first.min;
        }
        return info;
    }

    // NOLINTNEXTLINE(misc-no-recursion)
    constexpr ecma262::width alternative(flags f) noexcept(Sink::nothrow) {
        ecma262::width w;
        while (!failed() && more() && peek() != '|' && peek() != ')') {
            const ecma262::width t = term(f);
            w.min = width_add(w.min, t.min);
            w.max = width_add(w.max, t.max);
        }
        return w;
    }

    // One more level of groups; false, failed, past the bound.
    constexpr bool enter() noexcept {
        if (++depth_ > max_nesting_) {
            fail(requested_ > nesting_limit && depth_ > nesting_limit
                     ? "groups nested deeper than lexical's ceiling of 64"
                     : "groups nested deeper than the bound",
                 regex_verdict::beyond_bounds);
            return false;
        }
        return true;
    }

    // NOLINTNEXTLINE(misc-no-recursion)
    constexpr ecma262::width term(flags f) noexcept(Sink::nothrow) {
        if (assertion(f)) {
            no_quantifier();
            return {};
        }
        const std::size_t first = i_;
        const std::size_t groups_before = next_group_;
        const std::optional<ecma262::width> w = atom(f);
        if (!w) {
            return {};
        }
        return quantifier(f, first, *w, groups_before);
    }

    // An assertion at i_: `^`, `$`, `\b`, `\B` or a lookaround; false when none is there.
    // NOLINTNEXTLINE(misc-no-recursion)
    constexpr bool assertion(flags f) noexcept(Sink::nothrow) {
        const std::size_t first = i_;
        const char32_t c = peek();
        if (c == '^' || c == '$') {
            take();
            emit(ecma262::event::assertion{
                .at = place(first, i_, f),
                .kind = c == '^' ? ecma262::assertion_kind::start : ecma262::assertion_kind::end,
            });
            return true;
        }
        if (c == '\\' && (peek(1) == 'b' || peek(1) == 'B')) {
            const bool boundary = peek(1) == 'b';
            i_ += 2;
            emit(ecma262::event::assertion{
                .at = place(first, i_, f),
                .kind = boundary ? ecma262::assertion_kind::word_boundary
                                 : ecma262::assertion_kind::not_word_boundary,
            });
            return true;
        }
        if (c != '(' || peek(1) != '?') {
            return false;
        }
        const bool ahead = peek(2) == '=' || peek(2) == '!';
        const bool behind = peek(2) == '<' && (peek(3) == '=' || peek(3) == '!');
        if (!ahead && !behind) {
            return false;
        }
        const bool negative = peek(behind ? 3 : 2) == '!';
        i_ += behind ? 4 : 3;
        if (!emit(ecma262::event::lookaround_begin{
                .at = place(first, i_, f),
                .behind = behind,
                .negative = negative,
            })) {
            return true;
        }
        lookbehinds_ += behind ? 1 : 0;
        const std::optional<disjunction_info> info = group_body(f);
        lookbehinds_ -= behind ? 1 : 0;
        if (info) {
            emit(ecma262::event::lookaround_end{
                .at = place(i_ - 1, i_, f),
                .behind = behind,
                .negative = negative,
                .w = info->w,
                .alternatives = info->alternatives,
                .equal_widths = info->equal_widths,
            });
        }
        return true;
    }

    [[nodiscard]] constexpr bool is_quantifier_start() const noexcept {
        return quantifier_at(p_, i_);
    }

    constexpr void no_quantifier() noexcept {
        if (failed()) {
            return;
        }
        if (is_quantifier_start()) {
            fail("a quantifier after an assertion");
        } else if (peek() == '{') {
            fail("a lone {");
        }
    }

    // The quantifier after an atom, if any, and the width it gives the term.
    constexpr ecma262::width quantifier(flags f, std::size_t atom_first, ecma262::width atom_width,
                                        std::size_t groups_before) noexcept(Sink::nothrow) {
        const std::size_t first = i_;
        const char32_t c = peek();
        std::size_t least = 0;
        std::size_t most = 0;
        bool bounded = true;
        brace_counts counts{};
        if (c == '{') {
            const std::optional<brace_counts> parsed = braces(p_, i_);
            if (!parsed) {
                fail("a lone {");
                return atom_width;
            }
            counts = *parsed;
            bounded = !counts.max.empty();
            if (bounded && decimal_greater(counts.min, counts.max)) {
                fail("a {} quantifier's numbers out of order");
                return atom_width;
            }
            least = decimal_width(counts.min);
            most = decimal_width(counts.max);
        } else if (c == '*' || c == '+' || c == '?') {
            take();
            least = c == '+' ? 1 : 0;
            most = c == '?' ? 1 : 0;
            bounded = c == '?';
        } else {
            return atom_width;
        }
        const bool lazy = eat('?');
        if (is_quantifier_start()) {
            fail("a quantifier with nothing to repeat");
            return atom_width;
        }
        const std::size_t max = bounded ? most : ecma262::width::unbounded;
        constexpr std::size_t largest_finite = ecma262::width::unbounded - 1;
        emit(ecma262::event::quantifier{
            .at = place(first, i_, f),
            .min = std::min(least, largest_finite),
            .max = bounded ? std::min(most, largest_finite) : ecma262::width::unbounded,
            .greedy = !lazy,
            .braces = c == '{',
            .atom_first = atom_first,
            .atom_width = atom_width,
            .first_group = groups_before + 1,
            .end_group = next_group_ + 1,
            .raw_min = counts.min,
            .raw_max = counts.max,
        });
        return {.min = width_mul(atom_width.min, least), .max = width_mul(atom_width.max, max)};
    }

    // Atoms.

    // NOLINTNEXTLINE(misc-no-recursion)
    constexpr std::optional<ecma262::width> atom(flags f) noexcept(Sink::nothrow) {
        const std::size_t first = i_;
        const char32_t c = peek();
        switch (c) {
            case '(': return group(f);
            case '[':
                if (!character_class(f)) {
                    return std::nullopt;
                }
                return ecma262::width{.min = 1, .max = 1};
            case '\\': take(); return atom_escape(f, first);
            case '*':
            case '+':
            case '?': fail("a quantifier with nothing to repeat"); return std::nullopt;
            case '{':
            case '}':
            case ']': fail("a lone {, } or ]"); return std::nullopt;
            case '.':
                take();
                emit(ecma262::event::dot{.at = place(first, i_, f)});
                return ecma262::width{.min = 1, .max = 1};
            default:
                take();
                emit(ecma262::event::literal{.at = place(first, i_, f), .code_point = c});
                return ecma262::width{.min = 1, .max = 1};
        }
    }

    // A group's disjunction and its `)`, its opening read.
    // NOLINTNEXTLINE(misc-no-recursion)
    constexpr std::optional<disjunction_info> group_body(flags f) noexcept(Sink::nothrow) {
        if (!enter()) {
            return std::nullopt;
        }
        const disjunction_info info = disjunction(f);
        --depth_;
        if (failed()) {
            return std::nullopt;
        }
        if (!eat(')')) {
            fail("an unterminated group");
            return std::nullopt;
        }
        return info;
    }

    // NOLINTNEXTLINE(misc-no-recursion)
    constexpr std::optional<ecma262::width> group(flags f) noexcept(Sink::nothrow) {
        const std::size_t open = i_;
        take();
        ecma262::event::group_begin begin;
        flags inner = f;
        if (!eat('?')) {
            begin.kind = ecma262::group_kind::capturing;
            begin.number = ++next_group_;
        } else if (eat(':')) {
            begin.kind = ecma262::group_kind::non_capturing;
        } else if (!eat('<')) {
            regex_flags_seen seen;
            if (!modifiers(inner, seen, begin)) {
                return std::nullopt;
            }
            begin.kind = ecma262::group_kind::modifiers;
        } else {
            const std::size_t name = i_;
            if (!group_name()) {
                return std::nullopt;
            }
            begin.duplicate_name = check_duplicate_name(open);
            if (failed()) {
                return std::nullopt;
            }
            begin.kind = ecma262::group_kind::named;
            begin.number = ++next_group_;
            begin.raw_name = slice(p_, name, i_ - 1 - name);
        }
        begin.at = place(open, i_, f);
        if (!emit(begin)) {
            return std::nullopt;
        }
        const std::optional<disjunction_info> info = group_body(inner);
        if (!info) {
            return std::nullopt;
        }
        emit(ecma262::event::group_end{
            .at = place(i_ - 1, i_, f),
            .kind = begin.kind,
            .number = begin.number,
            .w = info->w,
        });
        return info->w;
    }

    /** The modifier of `f` that letter `k` of "ims" names. */
    static constexpr bool& modifier(flags& f, std::size_t k) noexcept {
        if (k == 0) {
            return f.i;
        }
        return k == 1 ? f.m : f.s;
    }

    /** The modifiers a group names: each of i, m and s at most once, on either side of `-`. */
    struct regex_flags_seen {
        std::array<bool, 3> flag{};
    };

    // ECMA-262 2025's modifiers before the `:`, `ims-ims`; false, failed, on a repeated or unknown
    // one, or none.
    constexpr bool modifiers(flags& f, regex_flags_seen& seen,
                             ecma262::event::group_begin& begin) noexcept(Sink::nothrow) {
        bool any = false;
        bool minus = false;
        while (more() && peek() != ':') {
            const char32_t m = take();
            if (m == '-' && !minus) {
                minus = true;
                continue;
            }
            constexpr std::u32string_view letters = U"ims";
            const std::size_t k = letters.find(m);
            if (k == std::u32string_view::npos || seen.flag[k]) {
                fail("an unknown or repeated modifier, or an unknown group");
                return false;
            }
            seen.flag[k] = true;
            any = true;
            flags& changed = minus ? begin.cleared : begin.set;
            modifier(f, k) = !minus;
            modifier(changed, k) = true;
        }
        if (!any || !eat(':')) {
            fail("an unknown group, or modifiers without a :");
            return false;
        }
        return true;
    }

    // A CharacterEscape other than \c, \0, \x and \u: a control escape or a syntax character,
    // `/`, and in a class `-`.
    [[nodiscard]] static constexpr bool simple_escape(char32_t e, bool in_class) noexcept {
        constexpr std::u32string_view simple = U"fnrtv^$\\.*+?()[]{}|/";
        return simple.find(e) != std::u32string_view::npos || (in_class && e == '-');
    }

    // The code point a control letter names.
    [[nodiscard]] static constexpr char32_t control_letter(char32_t e) noexcept {
        switch (e) {
            case 'f': return 0x0C;
            case 'n': return 0x0A;
            case 'r': return 0x0D;
            case 't': return 0x09;
            case 'v': return 0x0B;
            default: return e;
        }
    }

    // A CharacterEscape after its first letter `e`, as the code point it names.
    constexpr std::optional<char32_t> character_escape(
        char32_t e, bool in_class, ecma262::escape_form& form) noexcept(Sink::nothrow) {
        if (simple_escape(e, in_class)) {
            const bool letter = e == 'f' || e == 'n' || e == 'r' || e == 't' || e == 'v';
            form = letter ? ecma262::escape_form::control_letter : ecma262::escape_form::identity;
            return control_letter(e);
        }
        switch (e) {
            case 'c': {
                const char32_t letter = peek();
                if ((letter < 'a' || letter > 'z') && (letter < 'A' || letter > 'Z')) {
                    fail("a \\c without a letter");
                    return std::nullopt;
                }
                take();
                form = ecma262::escape_form::control;
                return static_cast<char32_t>(letter % 32);
            }
            case '0':
                if (peek() >= '0' && peek() <= '9') {
                    fail("an octal escape");
                    return std::nullopt;
                }
                form = ecma262::escape_form::null;
                return char32_t{0};
            case 'x': {
                const std::optional<char32_t> c = hex_digits(p_, i_, 2);
                if (!c) {
                    fail("a \\x without two hexadecimal digits");
                }
                form = ecma262::escape_form::hex;
                return c;
            }
            case 'u': return unicode(form);
            default: fail("an escape that u mode does not have"); return std::nullopt;
        }
    }

    /** What one class escape or class atom is. */
    struct class_atom_info {
        enum class what : std::uint8_t { code_point, escape, property } kind = what::code_point;
        char32_t code_point = 0;
        ecma262::escape_form form = ecma262::escape_form::none;
        ecma262::class_kind escape = ecma262::class_kind::digit;
        ecma262::property value{ecma262::property::kind::binary, 0};
        bool negated = false;
    };

    // Whether `e`, after a backslash, starts a class escape: `\d`, `\D`, `\w`, `\W`, `\s`, `\S`,
    // `\p{...}` or `\P{...}`, which it then reads into `info`; failed on an unknown property.
    constexpr bool class_escape(char32_t e, class_atom_info& info) noexcept(Sink::nothrow) {
        switch (e) {
            case 'd':
            case 'D': info.escape = ecma262::class_kind::digit; break;
            case 'w':
            case 'W': info.escape = ecma262::class_kind::word; break;
            case 's':
            case 'S': info.escape = ecma262::class_kind::space; break;
            case 'p':
            case 'P': {
                const std::optional<ecma262::property> found = property();
                if (!found) {
                    return false;
                }
                info.kind = class_atom_info::what::property;
                info.value = *found;
                info.negated = e == 'P';
                return true;
            }
            default: return false;
        }
        info.kind = class_atom_info::what::escape;
        info.negated = e == 'D' || e == 'W' || e == 'S';
        return true;
    }

    // Sends the event of a class escape or property read at [first, i_).
    constexpr void emit_class_atom(const class_atom_info& info, std::size_t first,
                                   flags f) noexcept(Sink::nothrow) {
        if (info.kind == class_atom_info::what::property) {
            emit(ecma262::event::property{
                .at = place(first, i_, f),
                .value = info.value,
                .negated = info.negated,
            });
        } else if (info.kind == class_atom_info::what::escape) {
            emit(ecma262::event::class_escape{
                .at = place(first, i_, f),
                .kind = info.escape,
                .negated = info.negated,
            });
        } else {
            emit(ecma262::event::literal{
                .at = place(first, i_, f),
                .code_point = info.code_point,
                .form = info.form,
            });
        }
    }

    // `\k<name>`, after the k; `first` is the backslash.
    constexpr std::optional<ecma262::width> named_backreference(std::size_t first,
                                                                flags f) noexcept(Sink::nothrow) {
        if (!eat('<')) {
            fail("a \\k without a group name");
            return std::nullopt;
        }
        const std::size_t name = i_;
        if (!group_name()) {
            return std::nullopt;
        }
        if (!has_group_named(name)) {
            fail("a \\k to a group that does not exist");
            return std::nullopt;
        }
        // Only a visitor that handles backreferences is sent them, and it has the facts: the
        // groups of the name are the chain from the first, found in the table, never by reading
        // the text again, so each backreference costs at most one comparison per named group.
        if constexpr (Sink::needs_facts) {
            ecma262::event::backreference e{
                .at = place(first, i_, f),
                .group = 0,
                .groups_of_name = 0,
                .raw_name = slice(p_, name, i_ - 1 - name),
            };
            e.forward = true;
            std::size_t number = first_group_named(name);
            e.group = number;
            for (; number != 0; number = facts_[number - 1].next_of_name) {
                ++e.groups_of_name;
                add_facts(e, number);
            }
            emit(e);
        }
        return ecma262::width{.min = 0, .max = ecma262::width::unbounded};
    }

    // Folds group `number`'s facts into a backreference's.
    constexpr void add_facts(ecma262::event::backreference& e, std::size_t number) const noexcept {
        if (number == 0 || number > facts_.size()) {
            return;
        }
        const regex_group_facts& g = facts_[number - 1];
        e.forward = e.forward && !(g.close < e.at.first);
        e.into_quantified = e.into_quantified || g.quantified;
    }

    // `\N`, its first digit `e` read; `first` is the backslash.
    constexpr std::optional<ecma262::width> decimal_backreference(char32_t e, std::size_t first,
                                                                  flags f) noexcept(Sink::nothrow) {
        std::size_t n = e - '0';
        while (peek() >= '0' && peek() <= '9') {
            n = std::min<std::size_t>((n * 10) + (take() - '0'), p_.size() + 1);
        }
        if (n > groups_) {
            fail("a backreference to a group that does not exist");
            return std::nullopt;
        }
        if constexpr (Sink::enabled) {
            ecma262::event::backreference ref;
            ref.at = place(first, i_, f);
            ref.group = n;
            ref.forward = true;
            add_facts(ref, n);
            emit(ref);
        }
        return ecma262::width{.min = 0, .max = ecma262::width::unbounded};
    }

    constexpr std::optional<ecma262::width> atom_escape(flags f,
                                                        std::size_t first) noexcept(Sink::nothrow) {
        if (!more()) {
            fail("a trailing backslash");
            return std::nullopt;
        }
        const char32_t e = take();
        class_atom_info info;
        if (class_escape(e, info)) {
            emit_class_atom(info, first, f);
            return ecma262::width{.min = 1, .max = 1};
        }
        if (failed()) {
            return std::nullopt;
        }
        if (e == 'k') {
            return named_backreference(first, f);
        }
        if (e >= '1' && e <= '9') {
            return decimal_backreference(e, first, f);
        }
        ecma262::escape_form form = ecma262::escape_form::none;
        const std::optional<char32_t> c = character_escape(e, false, form);
        if (!c) {
            return std::nullopt;
        }
        emit(ecma262::event::literal{.at = place(first, i_, f), .code_point = *c, .form = form});
        return ecma262::width{.min = 1, .max = 1};
    }

    // Classes.

    // One ClassAtom into `info`; false, failed, on an error.
    constexpr bool class_atom(class_atom_info& info) noexcept(Sink::nothrow) {
        const char32_t c = take();
        if (c != '\\') {
            info.code_point = c;
            return true;
        }
        if (!more()) {
            fail("a trailing backslash");
            return false;
        }
        const char32_t e = take();
        if (e == 'b') {
            info.code_point = 0x08;
            info.form = ecma262::escape_form::control_letter;
            return true;
        }
        if (class_escape(e, info)) {
            return true;
        }
        if (failed()) {
            return false;
        }
        if ((e >= '1' && e <= '9') || e == 'k' || e == 'B') {
            fail("a backreference, a \\k or a \\B in a class");
            return false;
        }
        const std::optional<char32_t> named = character_escape(e, true, info.form);
        info.code_point = named.value_or(0);
        return named.has_value();
    }

    // One item of a class, or a range of two; false, failed, on an error.
    constexpr bool class_item(flags f) noexcept(Sink::nothrow) {
        const std::size_t first = i_;
        class_atom_info from;
        if (!class_atom(from)) {
            return false;
        }
        if (peek() != '-' || peek(1) == ']' || peek(1) == none) {
            emit_class_atom(from, first, f);
            return !failed();
        }
        take();
        class_atom_info to;
        if (!class_atom(to)) {
            return false;
        }
        if (from.kind != class_atom_info::what::code_point ||
            to.kind != class_atom_info::what::code_point) {
            fail("a class escape in a range");
            return false;
        }
        if (from.code_point > to.code_point) {
            fail("a range out of order in a class");
            return false;
        }
        emit(ecma262::event::class_range{
            .at = place(first, i_, f),
            .first = from.code_point,
            .last = to.code_point,
            .first_form = from.form,
            .last_form = to.form,
        });
        return !failed();
    }

    constexpr bool character_class(flags f) noexcept(Sink::nothrow) {
        const std::size_t first = i_;
        take();
        const bool inverted = eat('^');
        if (!emit(ecma262::event::class_begin{.at = place(first, i_, f), .inverted = inverted})) {
            return false;
        }
        in_class_ = true;
        std::size_t items = 0;
        while (!eat(']')) {
            if (!more()) {
                fail("an unterminated class");
                in_class_ = false;
                return false;
            }
            if (!class_item(f)) {
                in_class_ = false;
                return false;
            }
            ++items;
        }
        in_class_ = false;
        return emit(ecma262::event::class_end{
            .at = place(i_ - 1, i_, f),
            .items = items,
            .inverted = inverted,
        });
    }
};

/** The validator: the reader that reports nothing. */
using regex_validator = basic_regex_reader<null_regex_sink>;

/**
 Whether `pattern` is ECMA-262's Pattern[+UnicodeMode], groups nested at most `max_nesting` deep,
 and why when it is not.
*/
constexpr regex_check check_regex(std::string_view pattern, std::size_t max_nesting) noexcept {
    for (std::size_t i = 0; i < pattern.size();) {
        const std::size_t at = i;
        char32_t cp = 0;
        if (!decode_utf8(pattern, i, cp)) {
            return {
                .verdict = regex_verdict::invalid,
                .why = "a pattern that is not well-formed UTF-8",
                .offset = at,
            };
        }
    }
    return regex_validator(pattern, max_nesting).run();
}

}  // namespace webcpp::lexical::detail

#endif  // WEBCPP_LEXICAL_DETAIL_REGEX_VALIDATOR_HPP
