// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The walk of an ECMA-262 pattern: its verdict is is_regex's, its visitor sees only valid
// patterns, its events and their facts, the scratch table, the clamp of the nesting and its
// report, the three answers a member may give, and the one lookup of properties.

#include <webcpp/lexical/regex.hpp>
#include <webcpp/lexical/regex/walk.hpp>

#include <webcpp/lexical/detail/regex_unicode.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/errc.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>

namespace lexical = webcpp::lexical;
namespace e = webcpp::lexical::ecma262;
namespace tables = webcpp::lexical::detail::regex_tables;

namespace {

/** A width as text: `min,max`, `inf` for no bound. */
std::string text_of(e::width w) {
    return std::to_string(w.min) + "," +
           (w.max == e::width::unbounded ? std::string("inf") : std::to_string(w.max));
}

/** A visitor that writes every event as a word, in order. */
struct recorder {
    static constexpr e::event_set handles = e::event_set::all();
    std::string out;

    void word(const std::string& w) { out += out.empty() ? w : " " + w; }

    void on_pattern_begin(const e::event::pattern_begin& x) {
        word("begin" + std::to_string(x.capturing_groups));
    }

    void on_pattern_end(const e::event::pattern_end& x) { word("end(" + text_of(x.w) + ")"); }

    void on_alternative(const e::event::alternative& x) { word("|" + std::to_string(x.index)); }

    void on_literal(const e::event::literal& x) {
        word("lit" + std::to_string(static_cast<unsigned>(x.code_point)) +
             (x.at.in_class ? "c" : ""));
    }

    void on_dot(const e::event::dot& /*x*/) { word("dot"); }

    void on_assertion(const e::event::assertion& x) {
        constexpr std::array<const char*, 4> names{"^", "$", "\\b", "\\B"};
        word(names[static_cast<std::size_t>(x.kind)]);
    }

    void on_class_escape(const e::event::class_escape& x) {
        constexpr std::array<const char*, 3> names{"d", "w", "s"};
        word(std::string(x.negated ? "!" : "") + names[static_cast<std::size_t>(x.kind)]);
    }

    void on_property(const e::event::property& x) {
        word(std::string(x.negated ? "!p" : "p") + "(" + std::string(x.value.short_name()) + ")");
    }

    void on_class_begin(const e::event::class_begin& x) { word(x.inverted ? "[^" : "["); }

    void on_class_range(const e::event::class_range& x) {
        word("range" + std::to_string(static_cast<unsigned>(x.first)) + "-" +
             std::to_string(static_cast<unsigned>(x.last)));
    }

    void on_class_end(const e::event::class_end& x) { word("]" + std::to_string(x.items)); }

    void on_group_begin(const e::event::group_begin& x) {
        word("(" + std::to_string(x.number) + (x.raw_name.empty() ? "" : std::string(x.raw_name)));
    }

    void on_group_end(const e::event::group_end& x) {
        word(")" + std::to_string(x.number) + "(" + text_of(x.w) + ")");
    }

    void on_lookaround_begin(const e::event::lookaround_begin& x) {
        word(std::string(x.behind ? "(?<" : "(?") + (x.negative ? "!" : "="));
    }

    void on_lookaround_end(const e::event::lookaround_end& x) {
        word("?)(" + text_of(x.w) + ")" + std::to_string(x.alternatives) +
             (x.equal_widths ? "eq" : "ne"));
    }

    void on_backreference(const e::event::backreference& x) {
        word("ref" + std::to_string(x.group) + "/" + std::to_string(x.groups_of_name) +
             (x.forward ? "f" : "") + (x.into_quantified ? "q" : ""));
    }

    void on_quantifier(const e::event::quantifier& x) {
        word("q" + std::to_string(x.min) + "," +
             (x.max == e::width::unbounded ? std::string("inf") : std::to_string(x.max)) +
             (x.greedy ? "" : "?") + "@" + std::to_string(x.atom_first) + "g" +
             std::to_string(x.first_group) + "-" + std::to_string(x.end_group));
    }
};

/** A pattern and the words its walk records. */
struct recorded_case {
    std::string_view pattern;
    std::string_view words;
};

/** The words a pattern's walk records, or `invalid`. */
std::string recorded(std::string_view pattern) {
    recorder r;
    std::array<e::group_facts, 16> facts{};
    const e::walk_result result = e::walk(pattern, r, facts);
    if (result.verdict != e::verdict::valid) {
        return "invalid";
    }
    return r.out;
}

void events_in_source_order() {
    const std::array<recorded_case, 9> cases{
        recorded_case{
            .pattern = "(ab)+c",
            .words = "begin1 (1 lit97 lit98 )1(2,2) q1,inf@0g1-2 lit99 end(3,inf)",
        },
        recorded_case{.pattern = "a|bc", .words = "begin0 lit97 |1 lit98 lit99 end(1,2)"},
        recorded_case{.pattern = "^.$", .words = "begin0 ^ dot $ end(1,1)"},
        recorded_case{
            .pattern = R"([^a-z\d\P{Lu}])",
            .words = "begin0 [^ range97-122 d !p(Lu) ]3 end(1,1)",
        },
        recorded_case{.pattern = "[]", .words = "begin0 [ ]0 end(1,1)"},
        recorded_case{
            .pattern = "(?<=a|bc)d",
            .words = "begin0 (?<= lit97 |1 lit98 lit99 ?)(1,2)2ne lit100 end(1,1)",
        },
        recorded_case{
            .pattern = R"((?<n>x)\k<n>*?)",
            .words = "begin1 (1n lit120 )1(1,1) ref1/1 q0,inf?@7g2-2 end(1,inf)",
        },
        recorded_case{
            .pattern = R"(\u{1F432}\uD83D\uDC32\x41\cJ\0\.)",
            .words = "begin0 lit128050 lit128050 lit65 lit10 lit0 lit46 end(6,6)",
        },
        recorded_case{
            .pattern = R"(\p{digit}\p{sc=Grek}\p{scx=Latn}\p{Alpha})",
            .words = "begin0 p(Nd) p(Grek) p(Latn) p(Alpha) end(4,4)",
        },
    };
    for (const auto& [pattern, words] : cases) {
        if (!BOOST_TEST_EQ(recorded(pattern), std::string(words))) {
            std::cerr << "walk: \"" << pattern << "\"\n";
        }
    }
}

/** A visitor that keeps the one backreference it sees. */
struct reference_keeper {
    static constexpr e::event_set handles = e::event_kind::backreference;
    std::optional<e::event::backreference> seen;

    void on_backreference(const e::event::backreference& x) noexcept { seen = x; }
};

void facts_of_backreferences() {
    std::array<e::group_facts, 4> facts{};
    reference_keeper into;
    BOOST_TEST(e::walk("^(?:(a)|b)+\\1$", into, facts).verdict == e::verdict::valid);
    BOOST_TEST(into.seen.has_value() && into.seen->group == 1 && into.seen->into_quantified &&
               !into.seen->forward);

    reference_keeper forward;
    BOOST_TEST(e::walk("\\k<n>(?:(?<n>a)|(?<n>b))", forward, facts).verdict == e::verdict::valid);
    BOOST_TEST(forward.seen.has_value() && forward.seen->forward && forward.seen->group == 1 &&
               forward.seen->groups_of_name == 2 && forward.seen->raw_name == "n");

    reference_keeper after;
    BOOST_TEST(e::walk("(a)\\1", after, facts).verdict == e::verdict::valid);
    BOOST_TEST(after.seen.has_value() && !after.seen->forward && !after.seen->into_quantified);

    // A scratch table smaller than the groups: beyond_bounds, and nothing past it is touched.
    std::array<e::group_facts, 2> two{};
    two[1].close = 777;
    reference_keeper small;
    const e::walk_result r = e::walk("(a)(b)\\1", small, std::span(two).first(1));
    BOOST_TEST(r.verdict == e::verdict::beyond_bounds);
    BOOST_TEST(r.why.find("scratch") != std::string_view::npos);
    BOOST_TEST_EQ(two[1].close, 777U);
    BOOST_TEST(!small.seen.has_value());
}

void lookbehind_backreferences_report_source_order() {
    std::array<e::group_facts, 1> facts{};

    reference_keeper before_close;
    BOOST_TEST(e::walk(R"((?<=\1(a))b)", before_close, facts).verdict == e::verdict::valid);
    BOOST_TEST(before_close.seen.has_value() && before_close.seen->at.in_lookbehind &&
               before_close.seen->forward && before_close.seen->group == 1);

    reference_keeper after_close;
    BOOST_TEST(e::walk(R"((?<=(a)\1)b)", after_close, facts).verdict == e::verdict::valid);
    BOOST_TEST(after_close.seen.has_value() && after_close.seen->at.in_lookbehind &&
               !after_close.seen->forward && after_close.seen->group == 1);
}

/** A visitor that sees every event and counts them. */
struct counter {
    static constexpr e::event_set handles = e::event_set::all();
    std::size_t events = 0;

    template <class Event>
    void count(const Event& /*x*/) noexcept {
        ++events;
    }

    void on_pattern_begin(const e::event::pattern_begin& x) noexcept { count(x); }

    void on_pattern_end(const e::event::pattern_end& x) noexcept { count(x); }

    void on_alternative(const e::event::alternative& x) noexcept { count(x); }

    void on_literal(const e::event::literal& x) noexcept { count(x); }

    void on_dot(const e::event::dot& x) noexcept { count(x); }

    void on_assertion(const e::event::assertion& x) noexcept { count(x); }

    void on_class_escape(const e::event::class_escape& x) noexcept { count(x); }

    void on_property(const e::event::property& x) noexcept { count(x); }

    void on_class_begin(const e::event::class_begin& x) noexcept { count(x); }

    void on_class_range(const e::event::class_range& x) noexcept { count(x); }

    void on_class_end(const e::event::class_end& x) noexcept { count(x); }

    void on_group_begin(const e::event::group_begin& x) noexcept { count(x); }

    void on_group_end(const e::event::group_end& x) noexcept { count(x); }

    void on_lookaround_begin(const e::event::lookaround_begin& x) noexcept { count(x); }

    void on_lookaround_end(const e::event::lookaround_end& x) noexcept { count(x); }

    void on_backreference(const e::event::backreference& x) noexcept { count(x); }

    void on_quantifier(const e::event::quantifier& x) noexcept { count(x); }
};

void invalid_patterns_reach_no_visitor() {
    counter c;
    std::array<e::group_facts, 4> facts{};
    const e::walk_result r = e::walk("(?<=xa+)b\\2", c, facts);
    BOOST_TEST(r.verdict == e::verdict::invalid);
    BOOST_TEST_EQ(r.offset, 11U);
    BOOST_TEST_EQ(c.events, 0U);
    for (const std::string_view pattern : {"(", "a{3,1}", "\\a", "(?i)abc", "[b-a]", "\xFF"}) {
        counter none;
        BOOST_TEST(e::walk(pattern, none, facts).verdict == e::verdict::invalid);
        BOOST_TEST_EQ(none.events, 0U);
        BOOST_TEST_EQ(lexical::is_regex(pattern), false);
    }
}

void the_nesting_and_its_clamp() {
    const std::string seventy = std::string(70, '(') + "a" + std::string(70, ')');
    const e::walk_result clamped = e::walk(seventy, {.max_nesting = 100});
    BOOST_TEST(clamped.verdict == e::verdict::beyond_bounds);
    BOOST_TEST_EQ(clamped.nesting_applied, 64U);
    BOOST_TEST(clamped.why.find("ceiling of 64") != std::string_view::npos);

    const e::walk_result own = e::walk(seventy);
    BOOST_TEST(own.verdict == e::verdict::beyond_bounds);
    BOOST_TEST_EQ(own.nesting_applied, 32U);
    BOOST_TEST(own.why == "groups nested deeper than the bound");

    const e::walk_result fine = e::walk("(a)", {.max_nesting = 100});
    BOOST_TEST(fine.verdict == e::verdict::valid);
    BOOST_TEST_EQ(fine.nesting_applied, 64U);

    // A pattern past the length is never read: its last byte, ill-formed, is not judged.
    std::string long_one(lexical::max_regex_length, 'a');
    long_one += '\xFF';
    BOOST_TEST(e::walk(long_one).verdict == e::verdict::too_long);
}

/** A visitor that stops at its first literal. */
struct stopper {
    static constexpr e::event_set handles = e::event_kind::literal;
    std::size_t literals = 0;

    e::walk_control on_literal(const e::event::literal& /*x*/) noexcept {
        ++literals;
        return e::walk_control::stop;
    }
};

/** A visitor that refuses a lookbehind with an error code. */
struct refuser {
    static constexpr e::event_set handles = e::event_kind::lookaround_end;

    // A visitor's members are called on the visitor, as the walk does.
    // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
    boost::system::result<void> on_lookaround_end(const e::event::lookaround_end& x) noexcept {
        if (x.behind) {
            return boost::system::errc::make_error_code(boost::system::errc::not_supported);
        }
        return {};
    }
};

void what_a_member_answers() {
    std::array<e::group_facts, 1> facts{};
    stopper s;
    const e::walk_result stopped = e::walk("abc", s, facts);
    BOOST_TEST(stopped.verdict == e::verdict::valid);
    BOOST_TEST(stopped.stopped);
    BOOST_TEST_EQ(s.literals, 1U);

    refuser r;
    const e::walk_result refused = e::walk("(?=a)(?<=b)c", r, facts);
    BOOST_TEST(refused.verdict == e::verdict::valid);
    BOOST_TEST(refused.stopped);
    BOOST_TEST(refused.visitor_error == boost::system::errc::not_supported);
    const e::walk_result passed = e::walk("(?=a)c", r, facts);
    BOOST_TEST(!passed.stopped && !passed.visitor_error);
}

// The visitor concept: a typo, a member not declared, a wrong parameter type are refused.
struct none {
    static constexpr e::event_set handles{};
};

struct misspelled {
    static constexpr e::event_set handles = e::event_kind::literal;

    void on_litteral(const e::event::literal& /*x*/) {}
};

struct undeclared {
    static constexpr e::event_set handles{};

    void on_quantifier(const e::event::quantifier& /*x*/) {}
};

struct wrong_type {
    static constexpr e::event_set handles = e::event_kind::quantifier;

    void on_quantifier(const e::event::literal& /*x*/) {}
};

struct wrong_answer {
    static constexpr e::event_set handles = e::event_kind::literal;

    // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
    int on_literal(const e::event::literal& /*x*/) { return 0; }
};

static_assert(e::visitor<none>);
static_assert(e::visitor<recorder>);
static_assert(e::visitor<stopper>);
static_assert(e::visitor<refuser>);
static_assert(!e::visitor<misspelled>);
static_assert(!e::visitor<undeclared>);
static_assert(!e::visitor<wrong_type>);
static_assert(!e::visitor<wrong_answer>);
static_assert(e::nothrow_visitor<counter>);
static_assert(!e::nothrow_visitor<recorder>);

// The empty visitor is is_regex, even at compile time.
constexpr bool walked_valid(std::string_view pattern) {
    none n;
    return e::walk(pattern, n, {}).verdict == e::verdict::valid;
}

static_assert(walked_valid("(?<n>a)\\k<n>"));
static_assert(!walked_valid("a{3,1}"));

void properties_resolve_once() {
    const std::optional<e::property> digit = e::lookup_property("digit");
    BOOST_TEST(digit.has_value() && digit->which() == e::property::kind::general_category &&
               digit->short_name() == "Nd" && digit->long_name() == "Decimal_Number");
    constexpr std::optional<e::property> greek = e::lookup_property("sc", "Grek");
    static_assert(greek.has_value());
    BOOST_TEST(greek.has_value() && greek->which() == e::property::kind::script &&
               greek->short_name() == "Grek" && greek->long_name() == "Greek");
    BOOST_TEST(e::lookup_property("sc=Grek") == greek);
    BOOST_TEST(e::lookup_property("Script=Greek") == greek);
    BOOST_TEST(e::lookup_property("Script", "Greek") == greek);
    BOOST_TEST(e::lookup_property("gc", "digit") == digit);
    BOOST_TEST(e::lookup_property("General_Category", "Decimal_Number") == digit);
    const auto extensions = e::lookup_property("scx", "Grek");
    BOOST_TEST(extensions.has_value() &&
               extensions->which() == e::property::kind::script_extensions);
    BOOST_TEST(e::lookup_property("Script_Extensions", "Greek") == extensions);
    BOOST_TEST(e::lookup_property("Lu") == e::lookup_property("Uppercase_Letter"));
    BOOST_TEST(!e::lookup_property("letter").has_value());
    BOOST_TEST(!e::lookup_property("sc=Lu").has_value());
    BOOST_TEST(!e::lookup_property("Script=").has_value());
    BOOST_TEST(!e::lookup_property("script", "Greek").has_value());
    BOOST_TEST(!e::lookup_property("sc", "").has_value());
    BOOST_TEST(!e::lookup_property("sc", "Lu").has_value());
    BOOST_TEST(!e::lookup_property("ASCII", "Yes").has_value());
    BOOST_TEST(!e::lookup_property("sc=Grek=").has_value());
}

// The lookup and is_regex agree on every generated name, and on each with a letter's case changed.
void property_names_agree_with_is_regex() {
    std::size_t tried = 0;
    const auto agree = [&tried](std::string_view body) {
        ++tried;
        const std::string pattern = "\\p{" + std::string(body) + "}";
        const auto found = e::lookup_property(body);
        if (!BOOST_TEST_EQ(lexical::is_regex(pattern), found.has_value())) {
            std::cerr << "property: \"" << body << "\"\n";
        }
        const std::size_t equals = body.find('=');
        if (equals != std::string_view::npos) {
            BOOST_TEST(e::lookup_property(body.substr(0, equals), body.substr(equals + 1)) ==
                       found);
        }
    };
    const auto both = [&agree](std::string_view prefix, std::string_view name) {
        std::string body = std::string(prefix) + std::string(name);
        agree(body);
        const std::size_t at = prefix.size();
        body[at] = static_cast<char>(static_cast<unsigned char>(body[at]) ^ 0x20U);
        agree(body);
    };
    for (const std::string_view name : tables::general_category_names) {
        both("", name);
        both("gc=", name);
    }
    for (const std::string_view name : tables::binary_names) {
        both("", name);
    }
    for (const std::string_view name : tables::script_names) {
        both("sc=", name);
        both("Script_Extensions=", name);
    }
    BOOST_TEST_EQ(tried, 1894U);  // 80 and 99 names, each twice or four times, and 344 scripts
}

/** The code points a name view reads, as a string of char32_t. */
std::u32string decoded(std::string_view raw) {
    std::u32string out;
    for (const char32_t c : e::decode_name(raw)) {
        out.push_back(c);
    }
    return out;
}

/** A visitor that keeps the raw names of the named groups, in order. */
struct name_keeper {
    static constexpr e::event_set handles = e::event_kind::group_begin;
    std::array<std::string_view, 4> names{};
    std::size_t count = 0;

    void on_group_begin(const e::event::group_begin& g) noexcept {
        if (g.kind == e::group_kind::named && count < names.size()) {
            names[count++] = g.raw_name;
        }
    }
};

void names_decode_their_escapes() {
    BOOST_TEST(decoded("ab") == U"ab");
    BOOST_TEST(decoded("\\u0061b") == U"ab");
    BOOST_TEST(decoded("\\u{61}\\u{1F432}") == U"a\U0001F432");
    BOOST_TEST(decoded("\\uD83D\\uDC32x") == U"\U0001F432x");
    BOOST_TEST(decoded("\xC3\xA9t\xC3\xA9") == U"\u00E9t\u00E9");
    BOOST_TEST(decoded("").empty());
    // A malformed escape ends the view: only a walk's names are promised.
    BOOST_TEST(decoded("a\\x") == U"a");
    // The view is a range, and what a walk gives it decodes to one name.
    static_assert(std::ranges::input_range<e::name_view>);
    static_assert(*e::decode_name("\\u{62}").begin() == U'b');
    name_keeper k;
    const e::walk_result r =
        e::walk(R"((?<\u{61}b>x)|(?<ab>y)\k<a\u0062>)", k, std::span<e::group_facts>{});
    BOOST_TEST(r.verdict == e::verdict::valid);
    BOOST_TEST_EQ(k.count, 2U);
    BOOST_TEST(decoded(k.names[0]) == decoded(k.names[1]));
    BOOST_TEST(e::decode_name(k.names[0]).raw() == "\\u{61}b");
}

void capturing_groups_counts_without_judging() {
    BOOST_TEST_EQ(e::capturing_groups("(a)(?:b)(?<n>c)(?=d)"), 2U);
    BOOST_TEST_EQ(e::capturing_groups("[(]\\("), 0U);
    BOOST_TEST_EQ(e::capturing_groups("\xFF(a)"), 1U);
    BOOST_TEST_EQ(e::capturing_groups("\\\xFF(a)"), 1U);
    BOOST_TEST_EQ(e::capturing_groups("(a)\xE2\x82"), 1U);
}

/** Records the range and counts the literals separately. */
struct range_keeper {
    static constexpr e::event_set handles = e::event_kind::class_range | e::event_kind::literal;
    e::event::class_range found{};
    std::size_t ranges = 0;
    std::size_t literals = 0;

    void on_class_range(const e::event::class_range& range) noexcept {
        found = range;
        ++ranges;
    }

    void on_literal(const e::event::literal& /*literal*/) noexcept { ++literals; }
};

void ranges_keep_their_endpoint_forms() {
    range_keeper k;
    const auto walked = e::walk(R"([\u{61}-\x7a])", k, {});
    BOOST_TEST(walked.verdict == e::verdict::valid);
    BOOST_TEST_EQ(k.ranges, 1U);
    BOOST_TEST_EQ(k.literals, 0U);
    BOOST_TEST(k.found.first == U'a' && k.found.last == U'z');
    BOOST_TEST(k.found.first_form == e::escape_form::unicode_brace);
    BOOST_TEST(k.found.last_form == e::escape_form::hex);
}

/** A visitor that keeps the quantifier of a pattern with one repetition. */
struct quantifier_keeper {
    static constexpr e::event_set handles = e::event_kind::quantifier;
    e::event::quantifier found{};

    constexpr void on_quantifier(const e::event::quantifier& q) noexcept { found = q; }
};

void counted_quantifiers_keep_their_decimal_bounds() {
    quantifier_keeper k;
    const auto exact = e::walk("a{4294967296}", k, {});
    BOOST_TEST(exact.verdict == e::verdict::valid);
    BOOST_TEST_EQ(k.found.raw_min, "4294967296");
    BOOST_TEST_EQ(k.found.raw_max, "4294967296");
    BOOST_TEST_NE(k.found.max, e::width::unbounded);
    BOOST_TEST_EQ(k.found.min, k.found.max);

    const auto huge = e::walk("a{18446744073709551616,18446744073709551617}?", k, {});
    BOOST_TEST(huge.verdict == e::verdict::valid);
    BOOST_TEST_EQ(k.found.raw_min, "18446744073709551616");
    BOOST_TEST_EQ(k.found.raw_max, "18446744073709551617");
    BOOST_TEST_EQ(k.found.min, e::width::unbounded - 1);
    BOOST_TEST_EQ(k.found.max, e::width::unbounded - 1);
    BOOST_TEST(!k.found.greedy);

    const auto open = e::walk("a{0002,}", k, {});
    BOOST_TEST(open.verdict == e::verdict::valid);
    BOOST_TEST_EQ(k.found.raw_min, "0002");
    BOOST_TEST(k.found.raw_max.empty());
    BOOST_TEST_EQ(k.found.min, 2U);
    BOOST_TEST_EQ(k.found.max, e::width::unbounded);

    const auto shorthand = e::walk("a?", k, {});
    BOOST_TEST(shorthand.verdict == e::verdict::valid);
    BOOST_TEST(k.found.raw_min.empty() && k.found.raw_max.empty());
    BOOST_TEST_EQ(k.found.max, 1U);

    BOOST_TEST(lexical::is_regex("a{0002,2}"));
    BOOST_TEST(lexical::is_regex("a{4294967295,4294967296}"));
    BOOST_TEST(!lexical::is_regex("a{18446744073709551617,18446744073709551616}"));
}

}  // namespace

int main() {
    events_in_source_order();
    facts_of_backreferences();
    lookbehind_backreferences_report_source_order();
    invalid_patterns_reach_no_visitor();
    the_nesting_and_its_clamp();
    what_a_member_answers();
    properties_resolve_once();
    property_names_agree_with_is_regex();
    names_decode_their_escapes();
    capturing_groups_counts_without_judging();
    ranges_keep_their_endpoint_forms();
    counted_quantifiers_keep_their_decimal_bounds();
    return boost::report_errors();
}
