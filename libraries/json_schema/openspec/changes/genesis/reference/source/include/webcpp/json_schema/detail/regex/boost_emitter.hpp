// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The Boost backend's emitter: a visitor of lexical's walk that writes a valid ECMA-262 pattern in
 Boost.Regex's Perl syntax over code points, with ECMA-262's semantics, and the reasons it refuses
 what Boost would run otherwise. The reading is lexical's; the writing is this file's.
*/
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_EMITTER_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_EMITTER_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/regex/ecma262_traits.hpp>

#include <webcpp/lexical/regex/classes.hpp>
#include <webcpp/lexical/regex/events.hpp>
#include <webcpp/lexical/regex/property.hpp>
#include <webcpp/lexical/regex/walk.hpp>

#include <boost/system/error_category.hpp>
#include <boost/system/error_code.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace webcpp::json_schema::detail::regex {

/** Why the Boost backend refuses a valid pattern: what Boost runs otherwise than ECMA-262. */
enum class boost_refusal : int {
    /** A quantifier of variable width inside a lookbehind, but its leftmost one. */
    lookbehind_variable = 1,
    /** A group of alternatives of different widths inside a lookbehind. */
    lookbehind_alternatives = 2,
    /** A backreference inside a lookbehind. */
    lookbehind_backreference = 3,
    /** A backreference to a group that an iteration of a quantified atom around it may leave
        out: ECMA-262 resets the group at each iteration, Boost keeps its last capture. */
    backreference_into_quantified = 4,
    /** Two groups of one name. */
    duplicate_group_names = 5,
    /** Boost's own compile refused the pattern written. */
    boost_refused = 6,
    /** A counted group inside a lookbehind, which Boost cannot measure and the emitter writes
        out copy by copy: past `max_lookbehind_copy`, or counted 0 with a capture inside, whose
        number would go with it. */
    lookbehind_repeated_group = 7,
    /** A finite quantifier bound beyond what Boost's parser can represent. */
    quantifier_bound = 8,
};

/** The most code points a counted group inside a lookbehind is written out to. */
inline constexpr std::size_t max_lookbehind_copy = 4096;

/** The category of each @ref boost_refusal, whose message says the reason. */
class boost_refusal_category final : public boost::system::error_category {
public:
    /** The category, of its own fixed identity. */
    constexpr boost_refusal_category() noexcept
        : boost::system::error_category(0x6a7362726567781ULL) {}

    /** Its name, `webcpp.json_schema.boost_regex`. */
    [[nodiscard]] const char* name() const noexcept override {
        return "webcpp.json_schema.boost_regex";
    }

    /** The reason the refusal `value` gives. */
    [[nodiscard]] std::string message(int value) const override { return text(value); }

    /** The reason the refusal `value` gives, a static text: nothing allocated. */
    const char* message(int value, char* /*buffer*/, std::size_t /*size*/) const noexcept override {
        return text(value);
    }

private:
    static const char* text(int value) noexcept {
        switch (static_cast<boost_refusal>(value)) {
            case boost_refusal::lookbehind_variable:
                return "a lookbehind of variable width that is not its leftmost quantifier";
            case boost_refusal::lookbehind_alternatives:
                return "a group of alternatives of different widths inside a lookbehind";
            case boost_refusal::lookbehind_backreference:
                return "a backreference inside a lookbehind";
            case boost_refusal::backreference_into_quantified:
                return "a backreference to a group that an iteration of a quantified atom may "
                       "leave out";
            case boost_refusal::duplicate_group_names: return "two groups of one name";
            case boost_refusal::boost_refused: return "Boost.Regex refuses the pattern written";
            case boost_refusal::lookbehind_repeated_group:
                return "a counted group inside a lookbehind too long to write out, or "
                       "counted 0 around a capture";
            case boost_refusal::quantifier_bound:
                return "a finite quantifier bound exceeds Boost.Regex's range";
        }
        return "an unknown refusal of the Boost backend";
    }
};

/** The one category of the Boost backend's refusals. */
inline const boost::system::error_category& boost_refusals() noexcept {
    static constexpr boost_refusal_category category;
    return category;
}

/** The error code of a refusal. */
inline boost::system::error_code make_error_code(boost_refusal r) noexcept {
    return {static_cast<int>(r), boost_refusals()};
}

/**
 Writes a valid pattern in Boost's Perl syntax, event by event, into the schema's allocator.

 Each code point is `\\x{...}`; a class escape or a property is a class of @ref ecma262_traits,
 `[:#<bit>:]`, with a closure flag under i; `^` is `\\A` and `$` is `\\z`, and their line forms
 under m; `.` leaves out the line terminators, but under s; a backreference is `(?(N)\\g{N})`,
 which matches the empty string where its group has not taken part, as ECMA-262 does, and one no
 group of which has closed before it is the empty string; `\\b` under i is
 spelled out, since Boost's word boundary does not fold case. A lookbehind's top-level
 alternatives become lookbehinds of their own, and its leftmost quantified atom, holding no
 capture, is reduced to its least count: a lookbehind is anchored at its right end only, so
 `(?<=a+b)` holds where `(?<=ab)` does. A refusal is kept, never returned to the walk, so that
 another visitor of the same walk sees every event.

 @tparam Allocator The schema's allocator.
*/
template <class Allocator>
class boost_emitter {
public:
    /** Every event. */
    static constexpr lexical::ecma262::event_set handles = lexical::ecma262::event_set::all();

    /** The text written, over code points. */
    using text_type = std::basic_string<
        char32_t, std::char_traits<char32_t>,
        typename std::allocator_traits<Allocator>::template rebind_alloc<char32_t>>;

    /**
     An emitter of `pattern`, writing into `allocator`.

     @param pattern The pattern the walk will read: an emitter of a pattern without a
     backreference writes every group as one that does not capture.
     @param allocator The schema's allocator.
    */
    boost_emitter(std::string_view pattern, const Allocator& allocator)
        : keep_captures_(may_refer_back(pattern)),
          out_(rebind<char32_t>(allocator)),
          ranges_(rebind<std::pair<char32_t, char32_t>>(allocator)),
          positive_(rebind<unsigned>(allocator)),
          negative_(rebind<unsigned>(allocator)),
          scopes_(rebind<scope>(allocator)),
          group_scope_(rebind<std::size_t>(allocator)),
          referred_(rebind<std::size_t>(allocator)) {
        if (keep_captures_) {
            scopes_.push_back(scope{});  // the pattern
        }
    }

    /** The text written. */
    [[nodiscard]] const text_type& text() const noexcept { return out_; }

    /** Why the pattern is refused; no error when it is not. */
    [[nodiscard]] boost::system::error_code refusal() const noexcept { return refusal_; }

    /**
     The steps, in those of a validation, of what was written, which Boost reads; of the code points
     whose foldings were looked up for the ranges under `i`, since a range of a few bytes may ask
     for ten thousand and write one range; and, once the pattern is closed, of the alternatives and
     the repeats, for each of which Boost makes a table of the 256 characters that may start it.

     Measured natively at -O2 over 30 shapes of pattern up to 64,000 bytes, with the walk's steps: a
     step is 1 to 200 ns.
    */
    [[nodiscard]] std::uint64_t work() const noexcept {
        constexpr std::uint64_t written_a_step = 2;
        constexpr std::uint64_t folded_a_step = 4;
        constexpr std::uint64_t steps_a_table = 32;
        return (out_.size() / written_a_step) + (folded_ / folded_a_step) +
               (tables_ * steps_a_table);
    }

    /**
     Folds nothing more once @ref work is past `steps`: what is written then is not the pattern, and
     who asked for the end refuses it.
    */
    void end_after(std::uint64_t steps) noexcept { last_step_ = steps; }

    /** Opens the pattern: nothing to write. */
    void on_pattern_begin(const lexical::ecma262::event::pattern_begin& /*e*/) noexcept {}

    /** Closes the pattern: refuses a variable lookbehind left open, and a backreference to a group
     * an iteration may leave out. */
    void on_pattern_end(const lexical::ecma262::event::pattern_end& /*e*/) noexcept {
        if (variable_out_ != none) {
            refuse(variable_reason_);
        }
        for (const std::size_t group : referred_) {
            if (!always_taken(group)) {
                refuse(boost_refusal::backreference_into_quantified);
            }
        }
        tables_ = tables_of(out_);
    }

    /** Writes a `|`, and notes the alternative in the scope it opens. */
    void on_alternative(const lexical::ecma262::event::alternative& e) {
        if (keep_captures_) {
            const std::size_t d = e.at.depth;
            scopes_[d == 0 ? 0 : opened_[std::min(d, opened_.size()) - 1].scope].alternatives =
                true;
        }
        if (open_ != 0 && open_ == e.at.depth && opened_[open_ - 1].behind) {
            construct& lookbehind = opened_[open_ - 1];
            fill_if_empty(lookbehind);
            write(lookbehind.negative ? U")(?<!" : U")|(?<=");
            lookbehind.body_at = out_.size();
            lookbehind.edge = true;
            lookbehind.edge_atom = none;
            return;
        }
        out_.push_back(U'|');
    }

    /** Writes a code point, escaped as Boost reads it, or its case orbit under `i`. */
    void on_literal(const lexical::ecma262::event::literal& e) {
        if (e.at.in_class) {
            ranges_.emplace_back(e.code_point, e.code_point);
            return;
        }
        atom(e.at);
        hex(e.code_point);
    }

    /** Writes `.` as ECMA-262 reads it: any code point but a line terminator, or any one under `s`.
     */
    void on_dot(const lexical::ecma262::event::dot& e) {
        atom(e.at);
        if (e.at.in_force.s) {
            write(U"[\\x{0}-\\x{10FFFF}]");
        } else {
            write(U"[^");
            write(line_terminators);
            write(U"]");
        }
    }

    /** Writes an anchor or a word boundary with ECMA-262's meaning. */
    void on_assertion(const lexical::ecma262::event::assertion& e) {
        assertion(e.at);
        using kind = lexical::ecma262::assertion_kind;
        const lexical::ecma262::modifiers f = e.at.in_force;
        switch (e.kind) {
            case kind::start:
                if (f.m) {
                    write(U"(?:\\A|(?<=[");
                    write(line_terminators);
                    write(U"]))");
                } else {
                    write(U"\\A");
                }
                return;
            case kind::end:
                if (f.m) {
                    write(U"(?=[");
                    write(line_terminators);
                    write(U"]|\\z)");
                } else {
                    write(U"\\z");
                }
                return;
            case kind::word_boundary:
            case kind::not_word_boundary: word_boundary(e.kind == kind::word_boundary, f.i); return;
        }
    }

    /** Writes a digit, space or word class escape, or its negation, through the traits' classes. */
    void on_class_escape(const lexical::ecma262::event::class_escape& e) {
        unsigned bit = class_bits::digit;
        switch (e.kind) {
            case lexical::ecma262::class_kind::digit: bit = class_bits::digit; break;
            case lexical::ecma262::class_kind::word: bit = class_bits::word; break;
            case lexical::ecma262::class_kind::space: bit = class_bits::space; break;
        }
        class_item(e.at, bit, e.negated);
    }

    /** Writes a Unicode property escape, or its negation, through the traits' classes. */
    void on_property(const lexical::ecma262::event::property& e) {
        class_item(e.at, class_bits::of(e.value), e.negated);
    }

    /** Opens a class. */
    void on_class_begin(const lexical::ecma262::event::class_begin& e) {
        atom(e.at);
        ranges_.clear();
        positive_.clear();
        negative_.clear();
    }

    /** Writes a range of a class, folded under `i`. */
    void on_class_range(const lexical::ecma262::event::class_range& e) {
        ranges_.emplace_back(e.first, e.last);
    }

    /** Closes a class, written as Boost reads it, `[]` and `[^]` included. */
    void on_class_end(const lexical::ecma262::event::class_end& e) {
        write_class(e.inverted, e.at.in_force.i);
    }

    /** Opens a group: a capture only where a backreference needs it. */
    void on_group_begin(const lexical::ecma262::event::group_begin& e) {
        atom(e.at);
        if (e.duplicate_name) {
            refuse(boost_refusal::duplicate_group_names);
        }
        push(construct{.scope = open_scope(e.at.first, false, e.number)});
        using kind = lexical::ecma262::group_kind;
        switch (e.kind) {
            case kind::capturing:
            case kind::named:
                // Boost saves a capture at each iteration of a repeated group, a backtracking
                // stack that grows with the text past any cap; only a backreference reads a
                // capture, so without one no group captures.
                write(keep_captures_ ? U"(" : U"(?:");
                return;
            case kind::non_capturing: write(U"(?:"); return;
            case kind::modifiers: {
                // Boost folds case itself, so i is written where it changes; m and s change how
                // the emitter writes ^, $ and the dot, and need no syntax of Boost's.
                const bool outer = e.at.in_force.i;
                const bool inner = e.set.i || (outer && !e.cleared.i);
                if (inner == outer) {
                    write(U"(?:");
                } else {
                    write(inner ? U"(?i:" : U"(?-i:");
                }
                return;
            }
        }
    }

    /** Closes a group, and its scope. */
    void on_group_end(const lexical::ecma262::event::group_end& e) {
        if (keep_captures_ && e.at.depth < closed_.size() && open_ != 0) {
            closed_[e.at.depth] = opened_[std::min(open_, opened_.size()) - 1].scope;
            scopes_[closed_[e.at.depth]].nullable = e.w.min == 0;
        }
        pop();
        out_.push_back(U')');
        if (e.at.in_lookbehind && e.w.min != e.w.max) {
            variable(boost_refusal::lookbehind_alternatives, last_atom_[e.at.depth]);
        }
    }

    /** Opens a lookahead or a lookbehind. */
    void on_lookaround_begin(const lexical::ecma262::event::lookaround_begin& e) {
        assertion(e.at);
        if (!e.behind) {
            write(e.negative ? U"(?!" : U"(?=");
        } else {
            write(e.negative ? U"(?:(?<!" : U"(?:(?<=");
        }
        push(construct{
            .behind = e.behind,
            .negative = e.negative,
            .edge = e.behind,
            .body_at = out_.size(),
            .scope = open_scope(e.at.first, true, 0),
        });
    }

    /** Closes a lookaround, written so that it is never empty. */
    void on_lookaround_end(const lexical::ecma262::event::lookaround_end& e) {
        if (open_ != 0 && open_ <= opened_.size()) {
            fill_if_empty(opened_[open_ - 1]);
        }
        pop();
        write(e.behind ? U"))" : U")");
    }

    /** Writes a backreference that matches the empty string where its group took no part. */
    void on_backreference(const lexical::ecma262::event::backreference& e) {
        atom(e.at);
        if (e.at.in_lookbehind) {
            refuse(boost_refusal::lookbehind_backreference);
        }
        if (e.forward) {
            // No group it names has closed: ECMA-262 matches the empty string, and a group around
            // it in a quantified atom is reset at each iteration, so it never holds a capture
            // here. Boost's (?(N)\N) inside group N fails instead.
            write(U"(?:)");
            return;
        }
        if (e.into_quantified) {
            // Judged at the pattern's end, once every quantifier around the group is known.
            referred_.push_back(e.group);
        }
        if (e.groups_of_name > 1) {
            refuse(boost_refusal::duplicate_group_names);
        }
        // \g{N}: Boost reads \10 as \1 then 0.
        write(U"(?(");
        number(e.group);
        write(U")\\g{");
        number(e.group);
        write(U"})");
    }

    /** Writes a quantifier, or refuses one Boost cannot run as ECMA-262 does. */
    void on_quantifier(const lexical::ecma262::event::quantifier& e) {
        if (quantifier_bound_exceeds_limit(e.raw_min) ||
            quantifier_bound_exceeds_limit(e.raw_max)) {
            refuse(boost_refusal::quantifier_bound);
            return;
        }
        const std::size_t atom_out = last_atom_[e.at.depth];
        note_quantified(e);
        if (reduce_leftmost(e, atom_out)) {
            return;
        }
        const bool capture_inside = keep_captures_ && e.first_group != e.end_group;
        if (e.atom_width.max == 0 && !capture_inside) {
            // An atom that matches only the empty string: ECMA-262 fails an empty iteration past
            // the least count, so it is the atom once, or nothing for a least count of 0.
            if (e.min == 0) {
                drop(atom_out);
            }
            return;
        }
        if (e.at.in_lookbehind && e.min == e.max) {
            repeat_in_lookbehind(atom_out, e.min);
            return;
        }
        write_count(e);
        if (e.at.in_lookbehind && e.min != e.max) {
            variable(boost_refusal::lookbehind_variable, atom_out);
        }
    }

private:
    using bits = class_bits;
    static constexpr std::size_t none = static_cast<std::size_t>(-1);
    static constexpr std::u32string_view line_terminators = U"\\x{A}\\x{D}\\x{2028}\\x{2029}";

    /** Whether an explicit decimal bound is too large for Boost.Regex 1.92. */
    static constexpr bool quantifier_bound_exceeds_limit(std::string_view digits) noexcept {
        // global_toi stops above INTMAX_MAX / 10, and parse_repeat_range treats an upper bound
        // at SIZE_MAX as unbounded on 32-bit targets.
        constexpr auto limit =
            std::min<std::uintmax_t>(std::numeric_limits<std::intmax_t>::max() / 10,
                                     std::numeric_limits<std::size_t>::max() - 1);
        std::uintmax_t count = 0;
        for (const char c : digits) {
            const auto digit = static_cast<std::uintmax_t>(c - '0');
            if (count > (limit - digit) / 10) {
                return true;
            }
            count = (count * 10) + digit;
        }
        return false;
    }

    /** A group or a lookaround open around the events. */
    struct construct {
        bool behind = false;
        bool negative = false;
        /** For a lookbehind: whether the next term of the alternative is its leftmost. */
        bool edge = false;
        /** For a lookbehind: the first byte of the leftmost atom, until its quantifier. */
        std::size_t edge_atom = none;
        /** For a lookaround: where the text of its body, or of its current alternative, starts. */
        std::size_t body_at = none;
        /** Its scope, when the emitter keeps captures. */
        std::size_t scope = 0;
    };

    /**
     A group or a lookaround of a pattern that keeps captures, and the pattern itself at 0: what
     the judgment of a backreference into a quantified atom reads.
    */
    struct scope {
        /** The scope around it; `none` for the pattern. */
        std::size_t parent = none;
        /** Its first byte in the pattern. */
        std::size_t first = 0;
        /** Whether its body holds several alternatives. */
        bool alternatives = false;
        /** Whether a quantifier repeats it. */
        bool quantified = false;
        /** Whether that quantifier's least count is 0. */
        bool optional_count = false;
        /** Whether it may match the empty string: ECMA-262 refuses an empty iteration past the
            least count, with its captures, where Boost keeps it. */
        bool nullable = false;
        /** Whether it is a lookaround, whose captures Boost keeps when it backtracks. */
        bool lookaround = false;
    };

    template <class T>
    using vector_of =
        std::vector<T, typename std::allocator_traits<Allocator>::template rebind_alloc<T>>;

    /** `allocator` rebound to `T`, explicitly: an allocator need not convert implicitly. */
    template <class T>
    static auto rebind(const Allocator& allocator) {
        return typename std::allocator_traits<Allocator>::template rebind_alloc<T>(allocator);
    }

    void write(std::u32string_view s) { out_.append(s.data(), s.size()); }

    void number(std::size_t n) {
        std::array<char32_t, 24> digits{};
        std::size_t count = 0;
        do {
            digits[count++] = static_cast<char32_t>(U'0' + (n % 10));
            n /= 10;
        } while (n != 0);
        while (count > 0) {
            out_.push_back(digits[--count]);
        }
    }

    void hex(char32_t c) { hex_into(out_, c); }

    template <class Out>
    static void hex_into(Out& out, char32_t c) {
        constexpr std::u32string_view digits = U"0123456789ABCDEF";
        std::array<char32_t, 8> reversed{};
        std::size_t count = 0;
        do {
            reversed[count++] = digits[c & 0xFU];
            c >>= 4U;
        } while (c != 0);
        out.append(U"\\x{");
        while (count > 0) {
            out.push_back(reversed[--count]);
        }
        out.push_back(U'}');
    }

    void push(construct c) {
        if (open_ < opened_.size()) {
            opened_[open_] = c;
        }
        ++open_;
    }

    void pop() noexcept {
        if (open_ != 0) {
            --open_;
        }
    }

    /** An atom starts at `at`: where its text starts, and, at a lookbehind's left edge, which. */
    void atom(const lexical::ecma262::place& at) noexcept {
        if (at.depth < last_atom_.size()) {
            last_atom_[at.depth] = out_.size();
        }
        if (open_ != 0 && open_ == at.depth && opened_[open_ - 1].edge) {
            opened_[open_ - 1].edge = false;
            opened_[open_ - 1].edge_atom = at.first;
        }
    }

    /** An assertion is a term too: after it, no atom is a lookbehind's leftmost. */
    void assertion(const lexical::ecma262::place& at) noexcept {
        if (open_ != 0 && open_ == at.depth && opened_[open_ - 1].edge) {
            opened_[open_ - 1].edge = false;
        }
    }

    /** Records, for the judgment of backreferences, that a quantifier repeats the group that
        closed last at its depth, when it is that group. */
    void note_quantified(const lexical::ecma262::event::quantifier& e) noexcept {
        const std::size_t depth = e.at.depth;
        if (!keep_captures_ || depth >= closed_.size() || closed_[depth] == 0) {
            return;
        }
        scope& repeated = scopes_[closed_[depth]];
        if (repeated.first == e.atom_first) {
            repeated.quantified = true;
            repeated.optional_count = e.min == 0;
        }
    }

    /** The leftmost quantified atom of a lookbehind's alternative, holding no capture, reduced to
        its least count; whether the quantifier was that one. */
    bool reduce_leftmost(const lexical::ecma262::event::quantifier& e, std::size_t atom_out) {
        if (open_ == 0 || open_ != e.at.depth || open_ > opened_.size()) {
            return false;
        }
        construct& lookbehind = opened_[open_ - 1];
        if (!lookbehind.behind || lookbehind.edge_atom != e.atom_first ||
            e.first_group != e.end_group) {
            return false;
        }
        lookbehind.edge_atom = none;
        if (e.min == 0) {
            drop(atom_out);
            lookbehind.edge = true;
        } else {
            repeat_in_lookbehind(atom_out, e.min);
        }
        return true;
    }

    /** The count, in Boost's shortest spelling, and `?` for a lazy one. */
    void write_count(const lexical::ecma262::event::quantifier& e) {
        if (e.braces || e.min > 1 || (e.max != 1 && e.max != lexical::ecma262::width::unbounded)) {
            out_.push_back(U'{');
            number(e.min);
            if (e.max == lexical::ecma262::width::unbounded) {
                out_.push_back(U',');
            } else if (e.max != e.min) {
                out_.push_back(U',');
                number(e.max);
            }
            out_.push_back(U'}');
        } else if (e.min == 0 && e.max == 1) {
            out_.push_back(U'?');
        } else if (e.min == 0) {
            out_.push_back(U'*');
        } else {
            out_.push_back(U'+');
        }
        if (!e.greedy) {
            out_.push_back(U'?');
        }
    }

    /** Whether the text written from `atom_out` opens a capturing group: a `(` not before `?`. */
    [[nodiscard]] bool holds_capture(std::size_t atom_out) const noexcept {
        for (std::size_t i = atom_out; i < out_.size(); ++i) {
            if (out_[i] == U'(' && (i + 1 == out_.size() || out_[i + 1] != U'?')) {
                return true;
            }
        }
        return false;
    }

    /** Drops the atom written from `atom_out`, and a variable width recorded inside it. */
    void drop(std::size_t atom_out) {
        out_.resize(atom_out);
        if (variable_out_ != none && variable_out_ >= atom_out) {
            variable_out_ = none;
        }
    }

    /**
     The atom written from `atom_out`, `n` times, inside a lookbehind: Boost measures a counted
     character or class, and copies of a group, but not a counted group. Only the first copy
     captures: a lookbehind matches from right to left, so its last iteration, whose captures
     ECMA-262 keeps, is the leftmost.
    */
    void repeat_in_lookbehind(std::size_t atom_out, std::size_t n) {
        if (n == 0) {
            // Dropped, a capturing group would take its number with it.
            if (holds_capture(atom_out)) {
                refuse(boost_refusal::lookbehind_repeated_group);
                return;
            }
            drop(atom_out);
            return;
        }
        if (n == 1 || atom_out >= out_.size()) {
            return;
        }
        if (out_[atom_out] != U'(') {
            // Boost calculates the lookbehind distance in an int.
            if (n > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                refuse(boost_refusal::quantifier_bound);
                return;
            }
            out_.push_back(U'{');
            number(n);
            out_.push_back(U'}');
            return;
        }
        const std::size_t size = out_.size() - atom_out;
        if (size > max_lookbehind_copy / n) {
            refuse(boost_refusal::lookbehind_repeated_group);
            return;
        }
        // The copy, each capturing `(` as `(?:`; a backreference, the one `(?(N)` written, is
        // refused inside a lookbehind, so every `(` not before `?` opens a capture.
        text_type copy(out_.get_allocator());
        for (std::size_t i = atom_out; i < atom_out + size; ++i) {
            const bool opens_capture =
                out_[i] == U'(' && (i + 1 == out_.size() || out_[i + 1] != U'?');
            if (opens_capture) {
                copy.append(U"(?:");
            } else {
                copy.push_back(out_[i]);
            }
        }
        for (std::size_t i = 1; i < n; ++i) {
            out_.append(copy);
        }
    }

    /** An empty lookaround is `(?:)` inside: Boost refuses `(?=)`. */
    void fill_if_empty(const construct& c) {
        if (c.body_at == out_.size()) {
            write(U"(?:)");
        }
    }

    /** A new scope inside the innermost open one, and group `number`'s when not 0. */
    std::size_t open_scope(std::size_t first, bool lookaround, std::size_t number) {
        if (!keep_captures_) {
            return 0;
        }
        const std::size_t parent =
            open_ == 0 ? 0 : opened_[std::min(open_, opened_.size()) - 1].scope;
        scopes_.push_back(scope{.parent = parent, .first = first, .lookaround = lookaround});
        if (number != 0) {
            if (group_scope_.size() <= number) {
                group_scope_.resize(number + 1, 0);
            }
            group_scope_[number] = scopes_.size() - 1;
        }
        return scopes_.size() - 1;
    }

    /**
     Whether every iteration of every quantified atom around group `number` takes the group, so
     that the capture Boost keeps is the one ECMA-262 has: from the group outward, no quantifier
     may come after an alternative or a least count of 0 that may leave the group out, and no
     quantified atom may match the empty string, an iteration ECMA-262 refuses and Boost keeps.
     The group's own alternatives and its own quantifier's iterations take it. A group inside a
     lookaround never is: Boost keeps what a lookaround captured when it backtracks inside it or
     out of it, where ECMA-262 restores the capture before.
    */
    [[nodiscard]] bool always_taken(std::size_t number) const noexcept {
        if (number >= group_scope_.size()) {
            return false;
        }
        bool may_leave_out = false;
        bool own = true;
        for (std::size_t at = group_scope_[number]; at != none; at = scopes_[at].parent) {
            const scope& s = scopes_[at];
            if (s.lookaround) {
                return false;
            }
            if (!own && s.alternatives) {
                may_leave_out = true;
            }
            if (s.quantified && (may_leave_out || s.nullable)) {
                return false;
            }
            if (s.quantified && s.optional_count) {
                may_leave_out = true;
            }
            own = false;
        }
        return true;
    }

    void refuse(boost_refusal r) noexcept {
        if (!refusal_) {
            refusal_ = make_error_code(r);
        }
    }

    /** A variable width inside a lookbehind, written from `at`: refused at the end unless the
        leftmost atom that holds it is reduced away. */
    void variable(boost_refusal r, std::size_t at) noexcept {
        if (variable_out_ == none || at < variable_out_) {
            variable_out_ = at;
            variable_reason_ = r;
        }
    }

    /** `[:#<bit>:]`, `[:^#<bit>:]`, or under i with its closure flag. */
    template <class Out>
    static void class_token(Out& out, unsigned bit, bool negated, bool icase) {
        out.append(negated && !icase ? U"[:^#" : U"[:#");
        std::array<char32_t, 8> digits{};
        std::size_t count = 0;
        unsigned n = bit;
        do {
            digits[count++] = static_cast<char32_t>(U'0' + (n % 10));
            n /= 10;
        } while (n != 0);
        while (count > 0) {
            out.push_back(digits[--count]);
        }
        // \W, \D and \S complement ECMA-262's case-closed classes: no code point of the orbit in
        // the class (x); \P{...} complements the property, then matches by case folding: some
        // code point of the orbit outside it (n).
        if (icase) {
            if (!negated) {
                out.push_back(U'i');
            } else {
                out.push_back(bit <= bits::digit ? U'x' : U'n');
            }
        }
        out.append(U":]");
    }

    void class_item(const lexical::ecma262::place& at, unsigned bit, bool negated) {
        if (at.in_class) {
            (negated ? negative_ : positive_).push_back(bit);
            return;
        }
        atom(at);
        out_.push_back(U'[');
        class_token(out_, bit, negated, at.in_force.i);
        out_.push_back(U']');
    }

    void word_boundary(bool boundary, bool icase) {
        if (!icase) {
            write(boundary ? U"\\b" : U"\\B");
            return;
        }
        // Under i, ECMA-262's word characters gain U+017F and U+212A; Boost's \b reads its own
        // word class without folding, so the boundary is spelled out.
        text_type w(out_.get_allocator());
        w.push_back(U'[');
        class_token(w, bits::word, false, true);
        w.push_back(U']');
        const std::u32string_view word(w.data(), w.size());
        const auto look = [&](std::u32string_view open) {
            write(open);
            write(word);
            out_.push_back(U')');
        };
        write(U"(?:");
        look(U"(?<=");
        look(boundary ? U"(?!" : U"(?=");
        out_.push_back(U'|');
        look(U"(?<!");
        look(boundary ? U"(?=" : U"(?!");
        out_.push_back(U')');
    }

    /**
     A class: its ranges and positive escapes make one Boost set; a negated escape stays apart when
     it is not alone, since Boost asks of the negated classes of a set "in none of them" where
     ECMA-262 wants "outside one of them", and under i each closure keeps its own flag.
    */
    void write_class(bool inverted, bool icase) {
        if (icase) {
            fold_ranges();
        }
        const auto [body, join] = class_set(icase);
        const std::size_t parts = (body.empty() ? 0 : 1) + (join ? 0 : negative_.size());
        if (parts == 0) {
            // `[]` is one character that matches nothing: its width is one, as a lookbehind
            // that measures it needs.
            write(inverted ? U"[\\x{0}-\\x{10FFFF}]" : U"[^\\x{0}-\\x{10FFFF}]");
            return;
        }
        // One Boost set, inverted; a lone negated escape is not one (`[^\P{L}]` would be `[^]`).
        if (inverted && parts == 1 && !body.empty() && (negative_.empty() || !icase)) {
            write(U"[^");
            out_.append(body);
            out_.push_back(U']');
            return;
        }
        if (inverted) {
            write(U"(?:(?!");
        }
        if (parts > 1) {
            write(U"(?:");
        }
        write_alternatives(body, join, icase);
        if (parts > 1) {
            out_.push_back(U')');
        }
        if (inverted) {
            write(U")[\\x{0}-\\x{10FFFF}])");
        }
    }

    /** A class's one Boost set, and whether its one negated escape joined it. */
    struct class_set_text {
        text_type body;
        bool join = false;
    };

    /** The ranges and the positive escapes as one Boost set, with the negated escape when it is
        alone and the set is not empty, and under i only beside no positive escape. */
    [[nodiscard]] class_set_text class_set(bool icase) const {
        class_set_text set{.body = text_type(out_.get_allocator())};
        for (const auto& [first, last] : ranges_) {
            hex_into(set.body, first);
            if (last != first) {
                set.body.push_back(U'-');
                hex_into(set.body, last);
            }
        }
        for (const unsigned b : positive_) {
            class_token(set.body, b, false, icase);
        }
        set.join = negative_.size() == 1 && !set.body.empty() && (!icase || positive_.empty());
        if (set.join) {
            class_token(set.body, negative_[0], true, icase);
        }
        return set;
    }

    /** The set, then each negated escape it did not take, as alternatives. */
    void write_alternatives(const text_type& body, bool join, bool icase) {
        bool first = true;
        if (!body.empty()) {
            out_.push_back(U'[');
            out_.append(body);
            out_.push_back(U']');
            first = false;
        }
        if (join) {
            return;
        }
        for (const unsigned b : negative_) {
            if (!first) {
                out_.push_back(U'|');
            }
            out_.push_back(U'[');
            class_token(out_, b, true, icase);
            out_.push_back(U']');
            first = false;
        }
    }

    /**
     Under i, the class's ranges as the foldings of their members, sorted and merged: Boost folds
     a range's ends and compares the folded character with them, where ECMA-262 asks whether a
     member folds as the character does. A range becomes the span of the code points in it that
     fold to themselves, and the folding of each one that does not; a code point that folds to
     another is never compared, so a span may hold some.

     Merged before too, so that a class looks up each folding once, however often it names a member.
    */
    void fold_ranges() {
        if (work() > last_step_) {
            return;
        }
        merge(ranges_);
        vector_of<std::pair<char32_t, char32_t>> folded(ranges_.get_allocator());
        for (const auto& [first, last] : ranges_) {
            fold_range(first, last, folded);
        }
        merge(folded);
        ranges_ = std::move(folded);
    }

    /**
     The alternatives and the repeats of `text`, which the emitter wrote: a literal is always
     written `\x{...}`, so that each of `|*+?{` is an operator but the `?` of `(?` and the `{` of a
     code point.
    */
    static std::uint64_t tables_of(const text_type& text) noexcept {
        std::uint64_t tables = 0;
        char32_t before = 0;
        for (const char32_t c : text) {
            const bool counts = c == U'|' || c == U'*' || c == U'+' ||
                                (c == U'?' && before != U'(') || (c == U'{' && before != U'x');
            tables += counts ? 1 : 0;
            before = c;
        }
        return tables;
    }

    /** Sorts `ranges`, and makes one of those that meet. */
    static void merge(vector_of<std::pair<char32_t, char32_t>>& ranges) {
        std::ranges::sort(ranges);
        std::size_t kept = 0;
        for (const auto& [first, last] : ranges) {
            if (kept != 0 && first <= ranges[kept - 1].second + 1) {
                ranges[kept - 1].second = std::max(ranges[kept - 1].second, last);
            } else {
                ranges[kept++] = {first, last};
            }
        }
        ranges.erase(ranges.begin() + static_cast<std::ptrdiff_t>(kept), ranges.end());
    }

    /** The foldings of the members of `first` to `last`, appended to `folded`. */
    void fold_range(char32_t first, char32_t last,
                    vector_of<std::pair<char32_t, char32_t>>& folded) {
        namespace re = lexical::ecma262;
        // Changes_When_Casefolded leaves out U+1FBE, U+1FD3 and others, whose decomposition
        // folds to itself; a code point that folds to another changes under NFKC_Casefold.
        // A constant expression: were the property unknown, value() would not compile.
        // NOLINTBEGIN(bugprone-unchecked-optional-access)
        static constexpr re::property changes =
            re::lookup_property("Changes_When_NFKC_Casefolded").value();
        // NOLINTEND(bugprone-unchecked-optional-access)
        char32_t low = first;
        while (low <= last && re::canonicalize(low) != low) {
            ++low;
        }
        if (low <= last) {
            char32_t high = last;
            while (re::canonicalize(high) != high) {
                --high;
            }
            folded.emplace_back(low, high);
        }
        // Those that fold to another are among the ones that change when case folded.
        for (const re::code_point_range r : re::ranges(re::char_class::of(changes))) {
            ++folded_;
            if (r.first > last) {
                break;
            }
            if (r.last < first) {
                continue;
            }
            for (char32_t cp = std::max(r.first, first); cp <= std::min(r.last, last); ++cp) {
                ++folded_;
                if (const char32_t to = re::canonicalize(cp); to != cp) {
                    folded.emplace_back(to, to);
                }
            }
        }
    }

    /**
     Whether the pattern may hold a backreference: a backslash before a digit from 1 to 9 or
     before `k`, wherever it stands; a pattern without either holds none.
    */
    static constexpr bool may_refer_back(std::string_view pattern) noexcept {
        for (std::size_t i = 0; i + 1 < pattern.size(); ++i) {
            if (pattern[i] != '\\') {
                continue;
            }
            const char next = pattern[i + 1];
            if (next == 'k' || (next >= '1' && next <= '9')) {
                return true;
            }
            ++i;  // the escaped character, a backslash included
        }
        return false;
    }

    bool keep_captures_;
    text_type out_;
    vector_of<std::pair<char32_t, char32_t>> ranges_;
    vector_of<unsigned> positive_;
    vector_of<unsigned> negative_;
    std::array<construct, lexical::ecma262::limits::nesting_ceiling + 1> opened_{};
    std::size_t open_ = 0;
    std::array<std::size_t, lexical::ecma262::limits::nesting_ceiling + 2> last_atom_{};
    std::size_t variable_out_ = none;
    boost_refusal variable_reason_ = boost_refusal::lookbehind_variable;
    vector_of<scope> scopes_;
    vector_of<std::size_t> group_scope_;
    vector_of<std::size_t> referred_;
    /** The scope of the group that closed last at each depth, which a quantifier may repeat. */
    std::array<std::size_t, lexical::ecma262::limits::nesting_ceiling + 2> closed_{};
    boost::system::error_code refusal_;
    std::uint64_t folded_ = 0;
    std::uint64_t tables_ = 0;
    std::uint64_t last_step_ = std::numeric_limits<std::uint64_t>::max();
};

}  // namespace webcpp::json_schema::detail::regex

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_EMITTER_HPP
