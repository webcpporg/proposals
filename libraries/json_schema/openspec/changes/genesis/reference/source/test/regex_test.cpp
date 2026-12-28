// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The Boost backend over lexical's walk: ECMA-262's semantics in u mode, unanchored, on UTF-8;
// what its emitter writes; its refusals, as values and in order (invalid before unsupported); a
// runaway search a limit; the traits against lexical's classes; the emitter's text in the
// schema's allocator and the search in the validation's, a short text inline, and a validation's
// allocator that is not polymorphic; the limits a caller raises, which hold under a wrapper too;
// and the dangers it accepts, which hold for the meta-schemas too.

#include <webcpp/json_schema/detail/compiler/compile.hpp>
#include <webcpp/json_schema/regex/boost_regex.hpp>
#include <webcpp/json_schema/regex/wrappers.hpp>
#include <webcpp/json_schema/validator/validator.hpp>

#include <webcpp/lexical/regex/classes.hpp>
#include <webcpp/lexical/regex/property.hpp>

#include "counting_resource.hpp"
#include "recording_resource.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;
namespace e = webcpp::lexical::ecma262;
using alloc = std::pmr::polymorphic_allocator<std::byte>;

static_assert(js::regex_policy<js::boost_regex, alloc, alloc>);
static_assert(
    js::regex_policy<js::boost_regex, alloc, webcpp::test::recording_allocator<std::byte>>);
// The heap's cap ends a search as a limit only through an exception (Boost's error_stack).
#ifdef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
static_assert(!js::boost_regex::limits.heap);
#else
static_assert(js::boost_regex::limits.all());
#endif
static_assert(js::boost_regex::threading.proven);
static_assert(js::boost_regex::threading.strategy == js::regex_threading::shared);

namespace {

js::match_result search(std::string_view pattern, std::string_view text, std::size_t budget = 0) {
    std::pmr::monotonic_buffer_resource schema;
    auto re = js::boost_regex::compile(pattern, alloc(&schema), budget);
    if (!BOOST_TEST(re.has_value())) {
        std::cerr << "refused: " << pattern << '\n';
        return js::match_result::limit;
    }
    std::pmr::monotonic_buffer_resource validation;
    return js::boost_regex::search(*re, text, alloc(&validation));
}

/** What the emitter writes of `pattern`, as ASCII, or its refusal's message. */
std::string written(std::string_view pattern) {
    std::pmr::monotonic_buffer_resource schema;
    std::vector<e::group_facts> scratch(e::capturing_groups(pattern));
    js::boost_regex::emitter<alloc> emitter{pattern, alloc(&schema)};
    const e::walk_result walked = e::walk(pattern, emitter, scratch);
    if (walked.verdict != e::verdict::valid) {
        return "invalid";
    }
    if (emitter.refusal()) {
        return emitter.refusal().message();
    }
    std::string out;
    for (const char32_t c : emitter.text()) {
        out.push_back(static_cast<char>(c));
    }
    return out;
}

const js::validator_for<js::draft2020_12> validator;

/** The code a compile of `{"pattern": <pattern>}` refuses it with, or 0. */
int refusal(std::string_view pattern) {
    boost::json::object schema;
    schema["pattern"] = pattern;
    const auto document = validator.load(schema);
    if (!BOOST_TEST(document.has_value())) {
        return -1;
    }
    // The table is the conformance test's: the backend's own refusals are tested here, whatever
    // it verified.
    js::compile_options options;
    options.accept_dangerous_regex = js::regex_danger::unverified | js::regex_danger::unbounded;
    const auto compiled = js::detail::compile_plan(*document, {}, options);
    return compiled ? 0 : compiled.error().code.value();
}

void ecmascript_semantics() {
    BOOST_TEST(search("^[a-z]+$", "abc") == js::match_result::found);
    BOOST_TEST(search("^[a-z]+$", "ab1") == js::match_result::not_found);
    BOOST_TEST(search("b", "abc") == js::match_result::found);  // unanchored
    BOOST_TEST(search("^abc$", "abc\n") == js::match_result::not_found);
    BOOST_TEST(search("^.$", "\xF0\x9F\x90\xB2") == js::match_result::found);
    BOOST_TEST(search("^\\p{Letter}+$", "\xC3\x89\x63ole") == js::match_result::found);
    BOOST_TEST(search("(?<=a+)b", "aab") == js::match_result::found);    // leftmost quantifier
    BOOST_TEST(search("(?:ab){1,2}", "ab") == js::match_result::found);  // an old engine's miss
    // A backreference to a group that has not taken part matches the empty string.
    BOOST_TEST(search("^(?:(a)|b)\\1c$", "bc") == js::match_result::found);
    BOOST_TEST(search("^\\k<n>(?<n>a)$", "a") == js::match_result::found);
    // u and i: the Kelvin sign folds to k, and \w under i takes it in.
    BOOST_TEST(search("^(?i:k)$", "\xE2\x84\xAA") == js::match_result::found);
    BOOST_TEST(search("^(?i:\\w)$", "\xE2\x84\xAA") == js::match_result::found);
    BOOST_TEST(search("^\\w$", "\xE2\x84\xAA") == js::match_result::not_found);
    BOOST_TEST(search("^(?i:\\W)$", "\xC5\xBF") == js::match_result::not_found);  // U+017F
    BOOST_TEST(search("^(?i:\\P{Lu})$", "A") == js::match_result::found);
    // m and s through modifiers, and the line terminators of ECMA-262.
    BOOST_TEST(search("(?m:^b$)", "a\nb\nc") == js::match_result::found);
    BOOST_TEST(search("^b$", "a\nb\nc") == js::match_result::not_found);
    BOOST_TEST(search("^a.b$", "a\u2028b") == js::match_result::not_found);
    BOOST_TEST(search("(?s:^a.b$)", "a\u2028b") == js::match_result::found);
    // Classes: an inverted one, an empty one, and two negated escapes, each apart.
    BOOST_TEST(search("^[^a-z\\d]$", "Q") == js::match_result::found);
    BOOST_TEST(search("^[^a-z\\d]$", "5") == js::match_result::not_found);
    BOOST_TEST(search("[]", "anything") == js::match_result::not_found);
    BOOST_TEST(search("^[^]$", "\xF0\x9F\x90\xB2") == js::match_result::found);
    BOOST_TEST(search("^[\\D\\S]$", "1") == js::match_result::found);  // 1 is not a space
    BOOST_TEST(search("^[\\D\\S]$", " ") == js::match_result::found);  // nor a digit
}

void what_the_emitter_writes() {
    BOOST_TEST_EQ(written("a"), "\\x{61}");
    BOOST_TEST_EQ(written("^a.$"), "\\A\\x{61}[^\\x{A}\\x{D}\\x{2028}\\x{2029}]\\z");
    BOOST_TEST_EQ(written("[^a-z\\d]"), "[^\\x{61}-\\x{7A}[:#2:]]");
    BOOST_TEST_EQ(written("(?<=a|bc)d"), "(?:(?<=\\x{61})|(?<=\\x{62}\\x{63}))\\x{64}");
    BOOST_TEST_EQ(written("(?<!a|bc)d"), "(?:(?<!\\x{61})(?<!\\x{62}\\x{63}))\\x{64}");
    BOOST_TEST_EQ(written("(?<=a+b)c"), "(?:(?<=\\x{61}\\x{62}))\\x{63}");
    BOOST_TEST_EQ(written("(?<=a*b)c"), "(?:(?<=\\x{62}))\\x{63}");
    BOOST_TEST_EQ(written("(?<=a{3,}b)c"), "(?:(?<=\\x{61}{3}\\x{62}))\\x{63}");
    BOOST_TEST_EQ(written("(a)\\1"), "(\\x{61})(?(1)\\g{1})");
    BOOST_TEST_EQ(written("(?i:k)"), "(?i:\\x{6B})");
    BOOST_TEST_EQ(written("(?-i:k)"), "(?:\\x{6B})");
    BOOST_TEST_EQ(written("(?i:(?-i:k))"), "(?i:(?-i:\\x{6B}))");
    BOOST_TEST(search("^(?i:a(?-i:b))$", "Ab") == js::match_result::found);
    BOOST_TEST(search("^(?i:a(?-i:b))$", "AB") == js::match_result::not_found);
    BOOST_TEST_EQ(written("\\w(?i:\\W)"), "[[:#0:]](?i:[[:#0x:]])");
    BOOST_TEST_EQ(written("a{2,3}?b{2}c{1,}"), "\\x{61}{2,3}?\\x{62}{2}\\x{63}{1,}");
    BOOST_TEST_EQ(written("a*?b+c?"), "\\x{61}*?\\x{62}+\\x{63}?");
    BOOST_TEST_EQ(written("[]"), "[^\\x{0}-\\x{10FFFF}]");
    // Its width is one: a lookbehind of alternatives of one width holds it.
    BOOST_TEST(search("(?<!x(?:ab|[]b))c", "c") == js::match_result::found);
    BOOST_TEST_EQ(written("[^]"), "[\\x{0}-\\x{10FFFF}]");
    BOOST_TEST_EQ(written("(?<n>x)\\k<n>"), "(\\x{78})(?(1)\\g{1})");
    // Without a backreference, no group captures: Boost then keeps no capture per iteration.
    BOOST_TEST_EQ(written("^(a|bc)*$"), "\\A(?:\\x{61}|\\x{62}\\x{63})*\\z");
    BOOST_TEST_EQ(written("(a)\\\\1"), "(?:\\x{61})\\x{5C}\\x{31}");
    const auto lu_property = e::lookup_property("Lu");
    if (!BOOST_TEST(lu_property.has_value())) {
        return;
    }
    const unsigned lu = js::detail::regex::class_bits::of(*lu_property);
    BOOST_TEST_EQ(written("\\p{Lu}\\P{Lu}"),
                  "[[:#" + std::to_string(lu) + ":]][[:^#" + std::to_string(lu) + ":]]");
}

// What the corvus-dotnet corpus found: each of these was refused by Boost or answered wrong.
void the_corpus_s_classes_and_lookarounds() {
    using enum js::match_result;
    // A class of one negated escape, inverted, is not the empty set [^].
    BOOST_TEST(search("^[^\\P{L}]$", "\xF0\x90\x90\x80") == found);  // U+10400
    BOOST_TEST(search("^[^\\P{L}]$", "1") == not_found);
    BOOST_TEST(search("^[^\\P{L}][\\p{L}]$", "ab") == found);
    BOOST_TEST(search("(?m:^[^\\W]$)", "a") == found);
    // An empty lookaround: Boost refuses (?=).
    BOOST_TEST_EQ(written("(?=)a"), "(?=(?:))\\x{61}");
    BOOST_TEST(search("(?=)a", "a") == found);
    BOOST_TEST(search("(?<!|x)a", "a") == not_found);  // the empty alternative always holds
    BOOST_TEST(search("(?<=|x)a", "a") == found);
    // A counted group inside a lookbehind is written out: Boost measures copies, not a count.
    BOOST_TEST_EQ(written("(?<=(?:ab){2})c"),
                  "(?:(?<=(?:\\x{61}\\x{62})(?:\\x{61}\\x{62})))\\x{63}");
    BOOST_TEST(search("(?<=(?:ab){2})c", "ababc") == found);
    BOOST_TEST(search("(?<=(?:ab){2})c", "abc") == not_found);
    BOOST_TEST(search("(?<=x(?:y){1})a", "xya") == found);
    // Only the first copy captures, so the groups after keep their numbers.
    BOOST_TEST_EQ(written("(?<=(?:(a)b){2})(x)\\2"),
                  "(?:(?<=(?:(\\x{61})\\x{62})(?:(?:\\x{61})\\x{62})))(\\x{78})(?(2)\\g{2})");
    BOOST_TEST(search("(?<=(?:(a)b){2})(x)\\2", "ababxx") == found);
    BOOST_TEST(search("(?<=(?:(a)b){2})(x)\\2", "abxx") == not_found);
    BOOST_TEST_EQ(
        written("(?<=(?:ab){5000})c"),
        "a counted group inside a lookbehind too long to write out, or counted 0 around a "
        "capture");
    // An atom that matches only the empty string, repeated: once, or nothing from 0.
    BOOST_TEST_EQ(written("a(?:\\b)*"), "\\x{61}");
    BOOST_TEST_EQ(written("a(?:\\b){2,}"), "\\x{61}(?:\\b)");
    BOOST_TEST(search("(?<=x(?:)*)a", "xa") == found);
    BOOST_TEST(search("(?<=(?:){3})a", "a") == found);
}

void the_corpus_s_backreferences_and_ranges() {
    using enum js::match_result;
    // A backreference no group of which has closed before it matches the empty string.
    BOOST_TEST_EQ(written("(x|\\1)x"), "(\\x{78}|(?:))\\x{78}");
    BOOST_TEST(search("^(x|\\1)x$", "x") == found);
    BOOST_TEST(search("^(a?\\1)a$", "a") == found);
    BOOST_TEST(search("^(?:\\1(a))+$", "aa") == found);  // reset at each iteration
    // A group every iteration takes holds the same capture in Boost as in ECMA-262.
    BOOST_TEST(search("^(?:(a)b)+\\1$", "ababa") == found);
    BOOST_TEST(search("^(?:(a)b)+\\1$", "abab") == not_found);
    BOOST_TEST(search("^(a)*\\1$", "") == found);  // no iteration: \\1 is empty
    BOOST_TEST(search("^(a)*\\1$", "aa") == found);
    BOOST_TEST(search("^(?:(?:(a))+x)*\\1$", "axaaxa") == found);
    // One an iteration may leave out is refused: in an alternative, under a least count of 0, or
    // under an inner quantifier inside an outer one.
    const std::string left_out =
        "a backreference to a group that an iteration of a quantified atom may leave out";
    BOOST_TEST_EQ(written("^(?:(a)?b)+\\1$"), left_out);
    BOOST_TEST_EQ(written("^(?:(?:(a))*x)+\\1$"), left_out);
    BOOST_TEST_EQ(written("^(?:(?!(a))b)+\\1$"), left_out);
    BOOST_TEST_EQ(written("^(?:(a)b|c)+\\1$"), left_out);
    // An iteration that matches the empty string: ECMA-262 refuses it with its captures.
    BOOST_TEST_EQ(written("^(.|\\1\\1){0,}?\\1\\1a$"), left_out);
    BOOST_TEST_EQ(written("^(?:(?=(a)))?\\1b$"), left_out);
    // Inside a lookaround: Boost keeps what it captured when it backtracks out of it.
    BOOST_TEST_EQ(written("^(?:(?=([ab]))[ab](?:c|ca)\\1)*$"), left_out);
    BOOST_TEST_EQ(written("a(?=([^a]){0,2}b)\\1"), left_out);
    BOOST_TEST_EQ(
        written("(?<=(a){0})\\1"),
        "a counted group inside a lookbehind too long to write out, or counted 0 around a "
        "capture");
    // \\10 is group 10, not \\1 then 0.
    BOOST_TEST(search("^((((((((((a))))))))))\\10$", "aa") == found);
    BOOST_TEST(search("^((((((((((a))))))))))\\10$", "aa0") == not_found);
    // A range under i: a member folds as the character does, whatever the ends fold to.
    BOOST_TEST_EQ(written("(?i:[A-C])"), "(?i:[\\x{61}-\\x{63}])");
    BOOST_TEST(search("(?i:^[\\u0370-\\u03ff]$)", "\xCE\xB1") == found);  // alpha, inside
    BOOST_TEST(search("(?i:^[\\u0370-\\u03ff]$)", "\xC2\xB5") == found);  // micro, folds in
    BOOST_TEST(search("(?i:^[^\\u0370-\\u03ff]$)", "\xCE\xB1") == not_found);
    BOOST_TEST(search("(?i:^[A-Z]$)", "\xC5\xBF") == found);  // long s folds to s
    BOOST_TEST(search("(?i:^[A-Z]$)", "1") == not_found);
    // U+1FBE folds to iota: its decomposition is iota, so Changes_When_Casefolded leaves it out.
    BOOST_TEST(search("(?i:^[\\u1fbe]$)", "\xCE\xB9") == found);
    BOOST_TEST(search("(?i:^[\\u0000-\\u{10FFFF}]$)", "\xE2\x84\xAA") == found);
}

void refusals_are_values_in_order() {
    BOOST_TEST_EQ(refusal("("), static_cast<int>(js::errc::invalid_regex));
    BOOST_TEST_EQ(refusal("(?i)a"), static_cast<int>(js::errc::invalid_regex));
    // Invalid in ECMA-262 and beyond Boost too: invalid, whatever the backend.
    BOOST_TEST_EQ(refusal("(?<=xa+)b\\2"), static_cast<int>(js::errc::invalid_regex));
    BOOST_TEST_EQ(refusal("(?<=\\$\\d*)x"), static_cast<int>(js::errc::unsupported_regex));
    BOOST_TEST_EQ(refusal("^(?:(a)|b)+\\1$"), static_cast<int>(js::errc::unsupported_regex));
    BOOST_TEST_EQ(refusal("(?<=(a))\\1"), 0);
    BOOST_TEST_EQ(refusal("(?<=\\1(a))b"), static_cast<int>(js::errc::unsupported_regex));
    BOOST_TEST_EQ(refusal("(?<=(?:a|bc)d)e"), static_cast<int>(js::errc::unsupported_regex));
    BOOST_TEST_EQ(refusal("(?<a>x)|(?<a>y)"), static_cast<int>(js::errc::unsupported_regex));
    BOOST_TEST_EQ(refusal("^[a-z]+$"), 0);
    BOOST_TEST_EQ(written("(?<=\\$\\d*)x"),
                  "a lookbehind of variable width that is not its leftmost quantifier");
    BOOST_TEST_EQ(
        written("^(?:(a)|b)+\\1$"),
        "a backreference to a group that an iteration of a quantified atom may leave out");
    BOOST_TEST_EQ(written("(?<=(?:a|bc)d)e"),
                  "a group of alternatives of different widths inside a lookbehind");
    // The leftmost atom reduced away takes its refusal with it.
    BOOST_TEST_EQ(written("(?<=(?:a+)*b)c"), "(?:(?<=\\x{62}))\\x{63}");
}

void quantifier_bounds_are_checked_before_compiling() {
    const js::errc unsupported = js::errc::unsupported_regex;
    constexpr std::string_view too_large = "a finite quantifier bound exceeds Boost.Regex's range";
    for (const std::string_view pattern : {
             "a{922337203685477581}",
             "a{922337203685477581,}",
             "a{1,18446744073709551616}",
             "(?<=a{2147483648})b",
         }) {
        BOOST_TEST_EQ(written(pattern), too_large);
        const auto compiled = js::boost_regex::compile(pattern, alloc{}, 0);
        if (BOOST_TEST(!compiled.has_value())) {
            BOOST_TEST_EQ(compiled.error().message(), too_large);
        }
    }

    if constexpr (sizeof(std::size_t) == 4) {
        BOOST_TEST_EQ(written("a{4294967296}"), too_large);
        BOOST_TEST_EQ(written("a{1,4294967295}"), too_large);
        BOOST_TEST(js::boost_regex::compile("a{1,4294967294}", alloc{}, 0).has_value());
    } else {
        BOOST_TEST_EQ(written("a{4294967296}"), "\\x{61}{4294967296}");
        BOOST_TEST(js::boost_regex::compile("a{1,922337203685477580}", alloc{}, 0).has_value());
    }

    BOOST_TEST_EQ(written("a{0001,}"), "\\x{61}{1,}");
    BOOST_TEST(search("^a{0001,0002}$", "aa") == js::match_result::found);
    BOOST_TEST(search("^a{0001,0002}$", "aaa") == js::match_result::not_found);

    const auto document =
        validator.load(boost::json::parse(R"({"pattern": "a{1,18446744073709551616}"})"));
    if (BOOST_TEST(document.has_value())) {
        const auto compiled = js::detail::compile_plan(*document, {}, js::compile_options{});
        if (BOOST_TEST(!compiled.has_value())) {
            BOOST_TEST(compiled.error().code == unsupported);
            BOOST_TEST_EQ(compiled.error().what,
                          "a{1,18446744073709551616} "
                          "(a finite quantifier bound exceeds Boost.Regex's range)");
        }
    }
    BOOST_TEST_EQ(refusal("a{18446744073709551617,18446744073709551616}"),
                  static_cast<int>(js::errc::invalid_regex));
}

void the_heap_s_cap_is_a_limit_with_exceptions() {
#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
    // A repeat of alternatives that may backtrack keeps a state per code point: past about 43 KB
    // of text Boost's cap of 4 MiB comes before the budget, and its error_stack is a limit.
    BOOST_TEST(search("^(?:a|ab)*$", std::string(100'000, 'a')) == js::match_result::limit);
#endif
    // Groups capture only for a backreference, so a repeated group keeps no state per code point.
    BOOST_TEST(search("^(a|bc)*$", std::string(1'000'000, 'a')) == js::match_result::found);
}

void a_runaway_search_is_a_limit() {
    BOOST_TEST(search("(a*)*b", std::string(40, 'a')) == js::match_result::limit);
    BOOST_TEST(search("(x+x+)+y", std::string(30, 'x')) == js::match_result::limit);
    BOOST_TEST(search("^(a|bc)*$", std::string(100'000, 'a')) != js::match_result::not_found);
    // The budget given is the one spent: a small one stops a long linear match.
    BOOST_TEST(search("^[a-z]+$", std::string(10'000, 'a'), 1'000) == js::match_result::limit);
    BOOST_TEST(search("^[a-z]+$", std::string(10'000, 'a')) == js::match_result::found);
}

void the_traits_are_lexical_s_classes() {
    using traits = js::ecma262_traits;
    using bits = js::detail::regex::class_bits;
    std::size_t differ = 0;

    struct named {
        std::u32string_view name;
        unsigned bit;
    };

    const std::array names{
        named{.name = U"#0", .bit = 0},
        named{.name = U"#1", .bit = 1},
        named{.name = U"#2", .bit = 2},
        named{.name = U"lower", .bit = bits::lower},
        named{.name = U"upper", .bit = bits::upper},
        named{.name = U"alpha", .bit = bits::alpha},
    };
    for (const auto& [name, b] : names) {
        const auto mask = traits::lookup_classname(name.data(), name.data() + name.size());
        const auto expected = js::detail::regex::class_of_bit(b);
        if (!expected) {
            BOOST_ERROR("a class bit names no class");
            continue;
        }
        for (char32_t cp = 0; cp < 0x3000; ++cp) {
            if (traits::isctype(cp, mask) != e::contains(*expected, cp)) {
                ++differ;
            }
        }
    }
    BOOST_TEST_EQ(differ, 0U);
    constexpr std::u32string_view unused_category = U"#54";
    BOOST_TEST(traits::lookup_classname(unused_category.data(),
                                        unused_category.data() + unused_category.size()) ==
               traits::char_class_type{});
    BOOST_TEST(traits::translate_nocase(U'\u212A') == U'k');
    BOOST_TEST(traits::translate_nocase(U'K') == U'k');
    BOOST_TEST_EQ(traits::getloc(), 0);
}

void storage_goes_where_it_is_told() {
    webcpp::test::counting_resource schema;
    webcpp::test::counting_resource validation;
    webcpp::test::counting_resource elsewhere;
    std::pmr::memory_resource* const previous = std::pmr::set_default_resource(&elsewhere);
    auto re = js::boost_regex::compile("^[a-z]+$", alloc(&schema), 0);
    if (!BOOST_TEST(re.has_value())) {
        std::pmr::set_default_resource(previous);
        return;
    }
    BOOST_TEST(schema.allocations > 0);  // the emitter's text
    const std::string long_text(100000, 'a');
    BOOST_TEST(js::boost_regex::search(*re, long_text, alloc(&validation)) ==
               js::match_result::found);
    BOOST_TEST_EQ(validation.live, 0U);
    const std::size_t before = validation.allocations;
    BOOST_TEST(js::boost_regex::search(*re, "abc", alloc(&validation)) == js::match_result::found);
    BOOST_TEST_EQ(validation.allocations, before);  // a short text stays inline
    std::pmr::set_default_resource(previous);
    BOOST_TEST_EQ(elsewhere.allocations, 0U);
}

// The validation's allocator need not be polymorphic: what a search takes past the inline buffer
// reaches any allocator, and is all given back, at the size and alignment it was taken with.
void any_validation_allocator_holds_the_search() {
    std::pmr::monotonic_buffer_resource schema;
    const auto re = js::boost_regex::compile("^(a)+$", alloc(&schema), 0);
    if (!BOOST_TEST(re.has_value())) {
        return;
    }
    webcpp::test::recording_resource validation;
    const webcpp::test::recording_allocator<std::byte> allocator(&validation);
    BOOST_TEST(js::boost_regex::search(*re, std::string(1000, 'a'), allocator) ==
               js::match_result::found);
    BOOST_TEST_EQ(validation.live_blocks(), 0U);
    BOOST_TEST_EQ(validation.mismatched, 0U);
    BOOST_TEST_EQ(validation.misaligned, 0U);
    const std::size_t before = validation.allocations;
    BOOST_TEST(js::boost_regex::search(*re, "ab1", allocator) == js::match_result::not_found);
    BOOST_TEST_EQ(validation.allocations, before);
}

#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
/** A resource of the program's that fails in its own way. */
class failing_resource final : public std::pmr::memory_resource {
    void* do_allocate(std::size_t /*bytes*/, std::size_t /*alignment*/) override {
        throw std::runtime_error("the program's");
    }

    void do_deallocate(void* /*p*/, std::size_t /*bytes*/, std::size_t /*alignment*/) override {}

    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};
#endif

// Only Boost's own caps are a limit: what the program's allocator raises is the program's.
void what_an_allocator_raises_goes_through() {
#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
    std::string groups;  // more results than fit inline
    for (int i = 0; i < 20; ++i) {
        groups += "(a)";
    }
    const auto re = js::boost_regex::compile(groups + "\\1", alloc{}, 0);
    failing_resource memory;
    BOOST_TEST_THROWS((void)js::boost_regex::search(*re, std::string(21, 'a'), alloc(&memory)),
                      std::runtime_error);
#endif
}

/** `a` inside `depth` groups. */
std::string nested(std::size_t depth) {
    std::string pattern;
    for (std::size_t i = 0; i < depth; ++i) {
        pattern += "(?:";
    }
    return pattern + "a" + std::string(depth, ')');
}

template <class Policy>
struct traits_of : js::default_traits {
    using regex_policy = Policy;
};

/** Why `Policy` refuses `pattern` within `limits`, its code first; empty when it compiles. */
template <class Policy>
std::string refusal_within(js::regex_limits limits, const std::string& pattern) {
    static const js::basic_validator<traits_of<Policy>, js::draft2020_12> with_policy;
    boost::json::object schema;
    schema["pattern"] = pattern;
    const auto document = with_policy.load(schema);
    if (!BOOST_TEST(document.has_value())) {
        return "not loaded";
    }
    js::basic_compile_options<traits_of<Policy>> options;
    options.regex_limits = limits;
    options.accept_dangerous_regex = js::regex_danger::unbounded | js::regex_danger::unsynchronised;
    const auto compiled = js::detail::compile_plan(*document, {}, options);
    if (compiled) {
        return {};
    }
    const std::string what(compiled.error().what);
    return std::to_string(compiled.error().code.value()) + " " + what.substr(what.rfind('('));
}

// lexical's walk judges the length and the nesting once, with the options' limits: a policy that
// is given the text, as every wrapper gives it, never judges them again with limits of its own.
template <class Policy>
void the_limits_are_the_options() {
    constexpr js::regex_limits raised{.max_length = 100'000, .max_nesting = 64};
    const std::string long_one = "^" + std::string(70'000, 'a') + "$";
    BOOST_TEST_EQ(refusal_within<Policy>(raised, long_one), "");
    BOOST_TEST_EQ(refusal_within<Policy>(raised, nested(33)), "");
    BOOST_TEST_EQ(refusal_within<Policy>(raised, nested(64)), "");
    // The default limits, and the ceiling, still refuse, in the words of the limits.
    BOOST_TEST_EQ(refusal_within<Policy>({}, long_one),
                  "21 (longer than regex_limits.max_length, 65536 bytes)");
    BOOST_TEST_EQ(refusal_within<Policy>({}, nested(33)),
                  "21 (nested past regex_limits.max_nesting, 32)");
    BOOST_TEST_EQ(refusal_within<Policy>(raised, nested(65)),
                  "21 (nested past regex_limits.max_nesting, 64)");
}

// A wrapper that compiles the text again for a search takes what the schema's compile took.
void a_copy_made_by_a_search_takes_the_pattern() {
    const std::string text(70'000, 'a');
    for (const std::string& pattern : {"^" + text + "$", "^" + nested(64)}) {
        using pool = js::pool<js::boost_regex, 1>;
        const auto pooled = pool::compile(pattern, alloc{}, 0);
        if (BOOST_TEST(pooled.has_value())) {
            const auto busy = pooled->take();  // so the search compiles its own
            BOOST_TEST(busy.has_value());
            BOOST_TEST(pool::search(*pooled, text, alloc{}) == js::match_result::found);
            BOOST_TEST(pool::search(*pooled, "b", alloc{}) == js::match_result::not_found);
        }
        using per_thread = js::per_thread_copy<js::boost_regex>;
        const auto copied = per_thread::compile(pattern, alloc{}, 0);
        if (BOOST_TEST(copied.has_value())) {
            BOOST_TEST(per_thread::search(*copied, text, alloc{}) == js::match_result::found);
            BOOST_TEST(per_thread::search(*copied, "b", alloc{}) == js::match_result::not_found);
        }
    }
}

/** The steps of a compile of `pattern`. */
std::uint64_t compile_steps(std::string_view pattern) {
    std::uint64_t taken = 0;
    BOOST_TEST(js::boost_regex::compile(pattern, alloc{}, 0, taken).has_value());
    return taken;
}

// What a compile takes is said by what it does, not by the pattern's length alone, and a search
// that compiles a copy adds it.
void a_compile_says_its_steps() {
    const std::string plain(1'000, 'a');
    const std::uint64_t of_plain = compile_steps(plain);
    BOOST_TEST_GE(of_plain, 16'000U);
    BOOST_TEST_LE(of_plain, 100'000U);
    std::string folding = "(?i:";
    while (folding.size() < plain.size()) {
        folding += "[!-\u{10FFFF}]";  // every folding there is, for each of them
    }
    folding += ")";
    BOOST_TEST_GE(compile_steps(folding), 50 * of_plain);

    // A lock in between changes nothing.
    using per_thread = js::per_thread_copy<js::serialised<js::boost_regex>, 1>;
    const auto re = per_thread::compile(plain, alloc{}, 0);
    if (BOOST_TEST(re.has_value())) {
        std::uint64_t first = 0;
        std::uint64_t second = 0;
        BOOST_TEST(per_thread::search(*re, "b", alloc{}, first) == js::match_result::not_found);
        BOOST_TEST(per_thread::search(*re, "b", alloc{}, second) == js::match_result::not_found);
        BOOST_TEST_EQ(first, second + of_plain);
    }
}

/** Whether 100 strings are valid against `patterns` patterns that match each, within a budget. */
template <class Policy>
bool within_the_budget(std::size_t patterns) {
    static const js::basic_validator<traits_of<Policy>, js::draft2020_12> with_policy;
    boost::json::array all;
    for (std::size_t i = 0; i < patterns; ++i) {
        all.push_back({{"pattern", "b|" + std::to_string(i) + std::string(1'000, 'a')}});
    }
    js::basic_compile_options<traits_of<Policy>> options;
    options.accept_dangerous_regex = js::regex_danger::unbounded | js::regex_danger::unsynchronised;
    const auto schema = with_policy.compile(
        boost::json::value{{"items", boost::json::object{{"allOf", std::move(all)}}}}, options);
    if (!BOOST_TEST(schema.has_value())) {
        return false;
    }
    const boost::json::value texts(boost::json::array(100, boost::json::value("b")));
    return schema->is_valid(texts, {.work_budget = 200'000});
}

// A thread that keeps fewer copies than a schema has patterns compiles one for each search: the
// budget of the validation ends it, where the searches alone are far within.
void copies_count_in_the_budget_of_a_validation() {
    BOOST_TEST(within_the_budget<js::boost_regex>(3));
    BOOST_TEST((within_the_budget<js::per_thread_copy<js::boost_regex, 3>>(3)));
    BOOST_TEST(!(within_the_budget<js::per_thread_copy<js::boost_regex, 2>>(3)));
}

/** The dangers every pattern has with `Policy`, whatever it holds. */
template <class Policy>
constexpr js::regex_danger own_dangers =
    (Policy::limits.all() ? js::regex_danger::none : js::regex_danger::unbounded) |
    (Policy::threading.proven ? js::regex_danger::none : js::regex_danger::unsynchronised);

/** What the compile of `schema` says: "compiled", or its code, and where up to the `#`. */
template <class Policy>
std::string compile_answer(std::string_view schema, js::regex_danger accepted,
                           js::basic_registry<traits_of<Policy>>* registry = nullptr,
                           std::optional<js::dialect> dialect = std::nullopt) {
    static const js::basic_validator<traits_of<Policy>, js::draft2020_12, js::draft4,
                                     js::openapi3_0>
        every;
    js::basic_compile_options<traits_of<Policy>> options;
    options.registry = registry;
    options.default_dialect = dialect;
    options.accept_dangerous_regex = accepted;
    const auto compiled = every.compile(boost::json::parse(schema), options);
    if (compiled) {
        return "compiled";
    }
    const js::diagnostic refused = compiled.error();
    const std::string_view where = refused.where;
    return std::to_string(refused.code.value()) + " " +
           std::string(where.substr(0, where.find('#')));
}

// The meta-schema a schema is checked against has patterns of its own, which the same backend
// searches: the dangers a program accepts are accepted there, and no others.
template <class Policy>
void the_meta_schemas_take_the_accepted_dangers() {
    constexpr js::regex_danger own = own_dangers<Policy>;
    const std::string good = R"({"type": "string"})";
    BOOST_TEST_EQ(compile_answer<Policy>(good, own), "compiled");
    BOOST_TEST_EQ(compile_answer<Policy>(R"({"type": 3})", own), "3 /type");  // it was checked
    for (const js::dialect d : {js::dialect::draft4, js::dialect::openapi3_0}) {
        BOOST_TEST_EQ(compile_answer<Policy>(good, own, nullptr, d), "compiled");
    }
    const std::string refused = own == js::regex_danger::none
                                    ? "compiled"
                                    : "22 https://json-schema.org/draft/2020-12/meta/core";
    BOOST_TEST_EQ(compile_answer<Policy>(good, js::regex_danger::none), refused);

    // A registry keeps the meta-schema, never what another compile accepted.
    js::basic_registry<traits_of<Policy>> registry;
    BOOST_TEST_EQ(compile_answer<Policy>(good, js::regex_danger::none, &registry), refused);
    BOOST_TEST_EQ(compile_answer<Policy>(good, own, &registry), "compiled");
    BOOST_TEST_EQ(compile_answer<Policy>(good, js::regex_danger::none, &registry), refused);
    BOOST_TEST_EQ(compile_answer<Policy>(good, js::regex_danger::unverified, &registry), refused);
    BOOST_TEST_EQ(compile_answer<Policy>(good, own | js::regex_danger::unverified, &registry),
                  "compiled");
}

}  // namespace

int main() {
    ecmascript_semantics();
    what_the_emitter_writes();
    the_corpus_s_classes_and_lookarounds();
    the_corpus_s_backreferences_and_ranges();
    refusals_are_values_in_order();
    quantifier_bounds_are_checked_before_compiling();
    a_runaway_search_is_a_limit();
    the_heap_s_cap_is_a_limit_with_exceptions();
    the_traits_are_lexical_s_classes();
    storage_goes_where_it_is_told();
    any_validation_allocator_holds_the_search();
    what_an_allocator_raises_goes_through();
    the_limits_are_the_options<js::boost_regex>();
    the_limits_are_the_options<js::serialised<js::boost_regex>>();
    the_limits_are_the_options<js::pool<js::boost_regex, 2>>();
    the_limits_are_the_options<js::per_thread_copy<js::boost_regex>>();
    a_copy_made_by_a_search_takes_the_pattern();
    a_compile_says_its_steps();
    copies_count_in_the_budget_of_a_validation();
    the_meta_schemas_take_the_accepted_dangers<js::boost_regex>();
    the_meta_schemas_take_the_accepted_dangers<js::pool<js::boost_regex, 2>>();
    the_meta_schemas_take_the_accepted_dangers<js::per_thread_copy<js::boost_regex>>();
    return boost::report_errors();
}
