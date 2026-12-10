// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The walk of an ECMA-262 pattern: lexical's validator reads the pattern and, when it is valid,
 reads it again reporting each construct to a visitor. The visitor has one named member per event
 it handles (`on_literal`, `on_quantifier`, ...) and declares them in `handles`. Nothing is
 allocated, and the visitor never sees an invalid pattern.

 @see "Regular expressions for engines", in the guide.
*/
#ifndef WEBCPP_LEXICAL_REGEX_WALK_HPP
#define WEBCPP_LEXICAL_REGEX_WALK_HPP

#include <webcpp/lexical/config.hpp>

#include <webcpp/lexical/detail/regex_validator.hpp>
#include <webcpp/lexical/regex/events.hpp>

#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>

namespace webcpp::lexical::ecma262 {

/**
 The bounds of a walk.

 A `max_nesting` above `nesting_ceiling` is clamped to it, and `walk_result::nesting_applied`
 says so.
*/
struct limits {
    /** The most a walk reads: the validator keeps two arrays of this many places. */
    static constexpr std::size_t nesting_ceiling = 64;
    /** The longest pattern read, in bytes; a longer one is `too_long`, never read. */
    std::size_t max_length = 65536;
    /** The deepest groups and lookarounds may nest; deeper is `beyond_bounds`. */
    std::size_t max_nesting = 32;
};

/** What a walk answers of a pattern. */
enum class verdict : std::uint8_t {
    /** An ECMA-262 Pattern[+UnicodeMode]. */
    valid,
    /** A SyntaxError in JavaScript, or ill-formed UTF-8. */
    invalid,
    /** Longer than `max_length`: not read. */
    too_long,
    /** Nested deeper than the nesting applied, or a scratch table too small: not judged. */
    beyond_bounds,
};

/** A visitor member's answer that lets the walk go on, or stops its events. */
enum class walk_control : std::uint8_t {
    /** Go on. */
    proceed,
    /** Send no more events; the verdict is unchanged. */
    stop,
};

/** What a walk answers. */
struct walk_result {
    /** The verdict, which the visitor never changes. */
    ecma262::verdict verdict = verdict::valid;
    /** Why the pattern is not valid, a literal naming the first fault; empty when it is. */
    std::string_view why;
    /** The byte where the fault was found. */
    std::size_t offset = 0;
    /** Whether the visitor stopped its events. */
    bool stopped = false;
    /** The error a visitor's member returned to stop, if any. */
    boost::system::error_code visitor_error;
    /** The pattern's capturing groups. */
    std::size_t groups = 0;
    /** The nesting the walk judged at: `max_nesting`, clamped to `limits::nesting_ceiling`. */
    std::size_t nesting_applied = 0;
};

namespace detail {

/** How a visitor's member is named and called, per event. */
template <class Event>
struct on_event;

template <>
struct on_event<event::pattern_begin> {
    static constexpr event_kind kind = event_kind::pattern_begin;
    template <class V>
    static constexpr bool exists = requires { &V::on_pattern_begin; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::pattern_begin& e) { v.on_pattern_begin(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::pattern_begin& e) noexcept(
        noexcept(v.on_pattern_begin(e))) {
        return v.on_pattern_begin(e);
    }
};

template <>
struct on_event<event::pattern_end> {
    static constexpr event_kind kind = event_kind::pattern_end;
    template <class V>
    static constexpr bool exists = requires { &V::on_pattern_end; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::pattern_end& e) { v.on_pattern_end(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::pattern_end& e) noexcept(
        noexcept(v.on_pattern_end(e))) {
        return v.on_pattern_end(e);
    }
};

template <>
struct on_event<event::alternative> {
    static constexpr event_kind kind = event_kind::alternative;
    template <class V>
    static constexpr bool exists = requires { &V::on_alternative; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::alternative& e) { v.on_alternative(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::alternative& e) noexcept(
        noexcept(v.on_alternative(e))) {
        return v.on_alternative(e);
    }
};

template <>
struct on_event<event::literal> {
    static constexpr event_kind kind = event_kind::literal;
    template <class V>
    static constexpr bool exists = requires { &V::on_literal; };
    template <class V>
    static constexpr bool callable = requires(V& v, const event::literal& e) { v.on_literal(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::literal& e) noexcept(
        noexcept(v.on_literal(e))) {
        return v.on_literal(e);
    }
};

template <>
struct on_event<event::dot> {
    static constexpr event_kind kind = event_kind::dot;
    template <class V>
    static constexpr bool exists = requires { &V::on_dot; };
    template <class V>
    static constexpr bool callable = requires(V& v, const event::dot& e) { v.on_dot(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v,
                                         const event::dot& e) noexcept(noexcept(v.on_dot(e))) {
        return v.on_dot(e);
    }
};

template <>
struct on_event<event::assertion> {
    static constexpr event_kind kind = event_kind::assertion;
    template <class V>
    static constexpr bool exists = requires { &V::on_assertion; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::assertion& e) { v.on_assertion(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::assertion& e) noexcept(
        noexcept(v.on_assertion(e))) {
        return v.on_assertion(e);
    }
};

template <>
struct on_event<event::class_escape> {
    static constexpr event_kind kind = event_kind::class_escape;
    template <class V>
    static constexpr bool exists = requires { &V::on_class_escape; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::class_escape& e) { v.on_class_escape(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::class_escape& e) noexcept(
        noexcept(v.on_class_escape(e))) {
        return v.on_class_escape(e);
    }
};

template <>
struct on_event<event::property> {
    static constexpr event_kind kind = event_kind::property;
    template <class V>
    static constexpr bool exists = requires { &V::on_property; };
    template <class V>
    static constexpr bool callable = requires(V& v, const event::property& e) { v.on_property(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::property& e) noexcept(
        noexcept(v.on_property(e))) {
        return v.on_property(e);
    }
};

template <>
struct on_event<event::class_begin> {
    static constexpr event_kind kind = event_kind::class_begin;
    template <class V>
    static constexpr bool exists = requires { &V::on_class_begin; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::class_begin& e) { v.on_class_begin(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::class_begin& e) noexcept(
        noexcept(v.on_class_begin(e))) {
        return v.on_class_begin(e);
    }
};

template <>
struct on_event<event::class_range> {
    static constexpr event_kind kind = event_kind::class_range;
    template <class V>
    static constexpr bool exists = requires { &V::on_class_range; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::class_range& e) { v.on_class_range(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::class_range& e) noexcept(
        noexcept(v.on_class_range(e))) {
        return v.on_class_range(e);
    }
};

template <>
struct on_event<event::class_end> {
    static constexpr event_kind kind = event_kind::class_end;
    template <class V>
    static constexpr bool exists = requires { &V::on_class_end; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::class_end& e) { v.on_class_end(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::class_end& e) noexcept(
        noexcept(v.on_class_end(e))) {
        return v.on_class_end(e);
    }
};

template <>
struct on_event<event::group_begin> {
    static constexpr event_kind kind = event_kind::group_begin;
    template <class V>
    static constexpr bool exists = requires { &V::on_group_begin; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::group_begin& e) { v.on_group_begin(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::group_begin& e) noexcept(
        noexcept(v.on_group_begin(e))) {
        return v.on_group_begin(e);
    }
};

template <>
struct on_event<event::group_end> {
    static constexpr event_kind kind = event_kind::group_end;
    template <class V>
    static constexpr bool exists = requires { &V::on_group_end; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::group_end& e) { v.on_group_end(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::group_end& e) noexcept(
        noexcept(v.on_group_end(e))) {
        return v.on_group_end(e);
    }
};

template <>
struct on_event<event::lookaround_begin> {
    static constexpr event_kind kind = event_kind::lookaround_begin;
    template <class V>
    static constexpr bool exists = requires { &V::on_lookaround_begin; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::lookaround_begin& e) { v.on_lookaround_begin(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::lookaround_begin& e) noexcept(
        noexcept(v.on_lookaround_begin(e))) {
        return v.on_lookaround_begin(e);
    }
};

template <>
struct on_event<event::lookaround_end> {
    static constexpr event_kind kind = event_kind::lookaround_end;
    template <class V>
    static constexpr bool exists = requires { &V::on_lookaround_end; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::lookaround_end& e) { v.on_lookaround_end(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::lookaround_end& e) noexcept(
        noexcept(v.on_lookaround_end(e))) {
        return v.on_lookaround_end(e);
    }
};

template <>
struct on_event<event::backreference> {
    static constexpr event_kind kind = event_kind::backreference;
    template <class V>
    static constexpr bool exists = requires { &V::on_backreference; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::backreference& e) { v.on_backreference(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::backreference& e) noexcept(
        noexcept(v.on_backreference(e))) {
        return v.on_backreference(e);
    }
};

template <>
struct on_event<event::quantifier> {
    static constexpr event_kind kind = event_kind::quantifier;
    template <class V>
    static constexpr bool exists = requires { &V::on_quantifier; };
    template <class V>
    static constexpr bool callable =
        requires(V& v, const event::quantifier& e) { v.on_quantifier(e); };

    template <class V>
    static constexpr decltype(auto) call(V& v, const event::quantifier& e) noexcept(
        noexcept(v.on_quantifier(e))) {
        return v.on_quantifier(e);
    }
};

/** Whether `R` is a type a visitor's member may return. */
template <class R>
concept visitor_answer = std::same_as<R, void> || std::same_as<R, walk_control> ||
                         std::same_as<R, boost::system::result<void>>;

/** A visitor's way with one event: declared, with its member of the right signature, or neither. */
template <class V, class Event>
concept handled_event =
    (V::handles.has(on_event<Event>::kind) && on_event<Event>::template callable<V> &&
     visitor_answer<decltype(on_event<Event>::call(std::declval<V&>(),
                                                   std::declval<const Event&>()))>) ||
    (!V::handles.has(on_event<Event>::kind) && !on_event<Event>::template exists<V>);

/** Whether the visitor's member for an event, if it handles it, cannot throw. */
template <class V, class Event>
inline constexpr bool nothrow_event = [] {
    if constexpr (V::handles.has(on_event<Event>::kind)) {
        return noexcept(on_event<Event>::call(std::declval<V&>(), std::declval<const Event&>()));
    } else {
        return true;
    }
}();

}  // namespace detail

/**
 A visitor of the walk: a class that declares `static constexpr event_set handles` and has, for
 each event it handles, a member `on_<event>` taking the event's struct by `const&` and returning
 `void`, `walk_control` or `boost::system::result<void>`; it has no `on_` member for an event it
 does not declare. A misspelled member or a wrong parameter type does not satisfy it.
*/
template <class V>
concept visitor =
    requires {
        { V::handles } -> std::convertible_to<event_set>;
    } && detail::handled_event<V, event::pattern_begin> &&
    detail::handled_event<V, event::pattern_end> && detail::handled_event<V, event::alternative> &&
    detail::handled_event<V, event::literal> && detail::handled_event<V, event::dot> &&
    detail::handled_event<V, event::assertion> && detail::handled_event<V, event::class_escape> &&
    detail::handled_event<V, event::property> && detail::handled_event<V, event::class_begin> &&
    detail::handled_event<V, event::class_range> && detail::handled_event<V, event::class_end> &&
    detail::handled_event<V, event::group_begin> && detail::handled_event<V, event::group_end> &&
    detail::handled_event<V, event::lookaround_begin> &&
    detail::handled_event<V, event::lookaround_end> &&
    detail::handled_event<V, event::backreference> && detail::handled_event<V, event::quantifier>;

/** Whether every member a visitor has cannot throw: then `walk` with it is `noexcept`. */
template <class V>
inline constexpr bool nothrow_visitor =
    detail::nothrow_event<V, event::pattern_begin> &&
    detail::nothrow_event<V, event::pattern_end> && detail::nothrow_event<V, event::alternative> &&
    detail::nothrow_event<V, event::literal> && detail::nothrow_event<V, event::dot> &&
    detail::nothrow_event<V, event::assertion> && detail::nothrow_event<V, event::class_escape> &&
    detail::nothrow_event<V, event::property> && detail::nothrow_event<V, event::class_begin> &&
    detail::nothrow_event<V, event::class_range> && detail::nothrow_event<V, event::class_end> &&
    detail::nothrow_event<V, event::group_begin> && detail::nothrow_event<V, event::group_end> &&
    detail::nothrow_event<V, event::lookaround_begin> &&
    detail::nothrow_event<V, event::lookaround_end> &&
    detail::nothrow_event<V, event::backreference> && detail::nothrow_event<V, event::quantifier>;

namespace detail {

/** The sink the reader's second pass sends a visitor's events to. */
template <class V>
struct visitor_sink {
    static constexpr bool enabled = true;
    static constexpr bool needs_facts = V::handles.has(event_kind::backreference);
    static constexpr bool nothrow = nothrow_visitor<V>;

    V* visitor;
    boost::system::error_code* error;

    template <class Event>
    constexpr bool on(const Event& e) noexcept(nothrow) {
        using way = on_event<Event>;
        if constexpr (!V::handles.has(way::kind)) {
            return true;
        } else {
            using answer = decltype(way::call(*visitor, e));
            if constexpr (std::is_void_v<answer>) {
                way::call(*visitor, e);
                return true;
            } else if constexpr (std::same_as<answer, walk_control>) {
                return way::call(*visitor, e) == walk_control::proceed;
            } else {
                const boost::system::result<void> r = way::call(*visitor, e);
                if (r) {
                    return true;
                }
                *error = r.error();
                return false;
            }
        }
    }
};

/** The walk's verdict from the reader's. */
constexpr walk_result result_of(const lexical::detail::regex_check& check,
                                std::size_t applied) noexcept {
    walk_result r;
    switch (check.verdict) {
        case lexical::detail::regex_verdict::valid: r.verdict = verdict::valid; break;
        case lexical::detail::regex_verdict::invalid: r.verdict = verdict::invalid; break;
        case lexical::detail::regex_verdict::beyond_bounds:
            r.verdict = verdict::beyond_bounds;
            break;
    }
    r.why = check.why;
    r.offset = check.offset;
    r.groups = check.groups;
    r.nesting_applied = applied;
    return r;
}

}  // namespace detail

/**
 The capturing groups of a pattern, by one scan that judges nothing: the size of the scratch table
 a walk whose visitor handles backreferences needs.

 The scan skips malformed UTF-8 bytes. Use `walk` to validate the pattern.
*/
[[nodiscard]] constexpr std::size_t capturing_groups(std::string_view pattern) noexcept {
    std::size_t groups = 0;
    for (std::size_t at = 0; at < pattern.size();) {
        const std::size_t token = at;
        if (lexical::detail::next_token(pattern, at) == lexical::detail::regex_token::open &&
            lexical::detail::opens_capture(pattern, token)) {
            ++groups;
        }
    }
    return groups;
}

/**
 The code points of a group's name as written, its `\\u` escapes decoded: a view that reads the
 name as it is iterated, allocating nothing.

 The name is one a walk gave (`event::group_begin::raw_name`, `event::backreference::raw_name`),
 so it is well formed; the view of another string stops at its first malformed escape.
*/
class name_view {
public:
    /** Reads one code point per step. */
    class iterator {
    public:
        using value_type = char32_t;
        using difference_type = std::ptrdiff_t;

        constexpr iterator() noexcept = default;

        [[nodiscard]] constexpr char32_t operator*() const noexcept { return value_; }

        constexpr iterator& operator++() noexcept {
            read();
            return *this;
        }

        constexpr iterator operator++(int) noexcept {
            iterator before = *this;
            read();
            return before;
        }

        [[nodiscard]] friend constexpr bool operator==(const iterator& a,
                                                       const iterator& b) noexcept {
            return a.done_ == b.done_ && (a.done_ || a.at_ == b.at_);
        }

        [[nodiscard]] friend constexpr bool operator==(const iterator& i,
                                                       std::default_sentinel_t /*end*/) noexcept {
            return i.done_;
        }

    private:
        friend class name_view;

        constexpr explicit iterator(std::string_view raw) noexcept : raw_(raw) { read(); }

        constexpr void read() noexcept {
            at_ = next_;
            const std::optional<char32_t> c = lexical::detail::name_code_point(raw_, next_);
            done_ = !c;
            value_ = c.value_or(U'\0');
        }

        std::string_view raw_;
        std::size_t at_ = 0;
        std::size_t next_ = 0;
        char32_t value_ = 0;
        bool done_ = true;
    };

    constexpr name_view() noexcept = default;

    /** @param raw A name as written, without its `<` and `>`. */
    constexpr explicit name_view(std::string_view raw) noexcept : raw_(raw) {}

    [[nodiscard]] constexpr iterator begin() const noexcept { return iterator(raw_); }

    [[nodiscard]] static constexpr std::default_sentinel_t end() noexcept { return {}; }

    /** The name as written. */
    [[nodiscard]] constexpr std::string_view raw() const noexcept { return raw_; }

private:
    std::string_view raw_;
};

/**
 The code points of a group's name as written (`raw_name` of an event), `\\u` escapes decoded:
 `(?<\\u{61}b>` and `(?<ab>` name one group.

 @param raw_name A name as written, without its `<` and `>`.
*/
[[nodiscard]] constexpr name_view decode_name(std::string_view raw_name) noexcept {
    return name_view(raw_name);
}

/**
 The first pass alone: whether `pattern` is an ECMA-262 Pattern[+UnicodeMode], with the reason,
 the place and the group count; `is_regex` is this with the default limits.

 @param pattern Any byte string.
 @param bounds The length and the nesting judged.
*/
[[nodiscard]] constexpr walk_result walk(std::string_view pattern, limits bounds = {}) noexcept {
    const std::size_t applied = std::min(bounds.max_nesting, limits::nesting_ceiling);
    if (pattern.size() > bounds.max_length) {
        walk_result r;
        r.verdict = verdict::too_long;
        r.why = "a pattern longer than the bound, not read";
        r.nesting_applied = applied;
        return r;
    }
    return detail::result_of(lexical::detail::check_regex(pattern, bounds.max_nesting), applied);
}

/**
 Both passes: the validator, then, for a valid pattern, the same reading reporting each construct
 to `v`.

 The visitor never sees an invalid pattern, and its answers never change the verdict. When it
 handles backreferences, `scratch` must hold one entry per capturing group
 (`capturing_groups(pattern)`); a smaller one makes the verdict `beyond_bounds`, and is never read
 or written past its end. Nothing is allocated.

 @param pattern Any byte string.
 @param v The visitor.
 @param scratch The table of the groups' facts; may be empty when `v` does not handle
 backreferences.
 @param bounds The length and the nesting judged.
*/
template <visitor V>
[[nodiscard]] constexpr walk_result walk(std::string_view pattern, V& v,
                                         std::span<group_facts> scratch,
                                         limits bounds = {}) noexcept(nothrow_visitor<V>) {
    walk_result r = walk(pattern, bounds);
    if (r.verdict != verdict::valid) {
        return r;
    }
    using sink = detail::visitor_sink<V>;
    if (sink::needs_facts && scratch.size() < r.groups) {
        r.verdict = verdict::beyond_bounds;
        r.why = "the scratch table is smaller than the pattern's groups";
        return r;
    }
    const std::span<group_facts> facts =
        sink::needs_facts ? scratch.first(r.groups) : std::span<group_facts>{};
    if constexpr (sink::needs_facts) {
        std::ranges::fill(facts, group_facts{});
        lexical::detail::basic_regex_reader<sink>::fill_facts(pattern, facts);
    }
    sink s{.visitor = &v, .error = &r.visitor_error};
    lexical::detail::basic_regex_reader<sink> reader(pattern, bounds.max_nesting, s, facts);
    reader.run();
    r.stopped = reader.stopped();
    return r;
}

}  // namespace webcpp::lexical::ecma262

#endif  // WEBCPP_LEXICAL_REGEX_WALK_HPP
