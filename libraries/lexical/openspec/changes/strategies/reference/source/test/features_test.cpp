// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The features of a pattern: the numbers pinned, and for each feature a pattern that sets it and
// one that does not; core on every valid pattern, nothing on an invalid one.

#include <webcpp/lexical/regex/features.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <string_view>

namespace e = webcpp::lexical::ecma262;

namespace {

using f = e::feature;

// The numbers are a contract: a backend's committed table is read by them.
static_assert(static_cast<int>(f::core) == 0);
static_assert(static_cast<int>(f::property_general_category) == 15);
static_assert(static_cast<int>(f::lookbehind_unbounded) == 36);
static_assert(static_cast<int>(f::backreference_into_quantified) == 42);
static_assert(static_cast<int>(f::quantified_nullable) == 47);
static_assert(e::feature_count == 48);

/** A feature, a pattern that uses it and one that does not. */
struct case_of {
    f feature;
    std::string_view with;
    std::string_view without;
};

constexpr std::array<case_of, 48> cases{{
    {f::core, "a", "("},
    {f::literal_astral, "\xF0\x9F\x90\xB2", "a"},
    {f::escape_unicode_brace, "\\u{61}", "\\u0061"},
    {f::escape_surrogate_pair, "\\uD83D\\uDC32", "\\u{1F432}"},
    {f::escape_control, "\\cJ", "\\n"},
    {f::dot, "a.b", "a\\.b"},
    {f::class_digit, "\\D", "\\w"},
    {f::class_word, "\\w", "\\s"},
    {f::class_space, "[\\S]", "\\d"},
    {f::class_escape_negated, "\\W", "\\w"},
    {f::class_inverted, "[^a]", "[a]"},
    {f::class_empty, "[]", "[^]"},
    {f::class_inverted_empty, "[^]", "[]"},
    {f::class_range_astral, "[a-\\u{1F432}]", "[a-z]"},
    {f::class_holds_escape, "[\\da]", "\\da"},
    {f::property_general_category, "\\p{L}", "\\p{Alpha}"},
    {f::property_script, "\\p{sc=Grek}", "\\p{scx=Grek}"},
    {f::property_script_extensions, "\\p{scx=Grek}", "\\p{sc=Grek}"},
    {f::property_binary, "\\p{ASCII}", "\\p{Lu}"},
    {f::property_negated, "\\P{Lu}", "\\p{Lu}"},
    {f::anchor_start, "^a", "a$"},
    {f::anchor_end, "a$", "^a"},
    {f::word_boundary, "\\Ba", "a"},
    {f::modifier_group, "(?i:a)", "(?:a)"},
    {f::multiline, "(?m:^a)", "^a"},
    {f::dot_all, "(?s:.)", "."},
    {f::ignore_case, "(?i:1)", "(?-i:a)"},
    {f::ignore_case_non_ascii, "(?i:k)", "(?i:a)"},
    {f::ignore_case_class, "(?i:\\w)", "(?i:\\d)"},
    {f::group_capturing, "(a)", "(?<n>a)"},
    {f::group_named, "(?<n>a)", "(a)"},
    {f::group_named_duplicate, "(?<n>a)|(?<n>b)", "(?<n>a)|(?<m>b)"},
    {f::lookahead, "(?=a)", "(?<=a)"},
    {f::lookaround_negative, "(?<!a)", "(?<=a)"},
    {f::lookbehind_fixed, "(?<=ab)c", "(?<=ab?)c"},
    {f::lookbehind_variable, "(?<=ab?)c", "(?<=ab*)c"},
    {f::lookbehind_unbounded, "(?<=\\$\\d*)x", "(?<=\\$\\d)x"},
    {f::lookbehind_unequal_alternatives, "(?<=a|bc)d", "(?<=ab|cd)e"},
    {f::lookbehind_capture, "(?<=(a))b", "(a)(?<=a)b"},
    {f::backreference, "(a)\\1", "(?<n>a)\\k<n>"},
    {f::backreference_named, "(?<n>a)\\k<n>", "(a)\\1"},
    {f::backreference_forward, "\\1(a)", "(a)\\1"},
    {f::backreference_into_quantified, "(?:(a)|b)+\\1", "(a)+?b\\k<x>|(?<x>c)"},
    {f::backreference_ignore_case, "(a)(?i:\\1)", "(?i:(a))\\1"},
    {f::quantifier_lazy, "a+?", "a+"},
    {f::quantifier_counted, "a{2}", "a*"},
    {f::quantifier_large, "a{1001}", "a{1000}"},
    {f::quantified_nullable, "(?:a?)*", "(?:a)*"},
}};

e::report reported(std::string_view pattern) {
    std::array<e::group_facts, 8> facts{};
    return e::report_features(pattern, facts);
}

void each_feature_from_its_construct() {
    for (std::size_t n = 0; n < cases.size(); ++n) {
        const case_of& c = cases[n];
        BOOST_TEST_EQ(static_cast<std::size_t>(c.feature), n);
        const e::report with = reported(c.with);
        const e::report without = reported(c.without);
        if (!BOOST_TEST(with.found.has(c.feature)) || !BOOST_TEST(!without.found.has(c.feature))) {
            std::cerr << "feature " << n << ": \"" << c.with << "\", \"" << c.without << "\"\n";
        }
        if (c.feature != f::core) {
            BOOST_TEST(with.found.has(f::core) && without.found.has(f::core));
        }
    }
}

void the_spec_s_lookbehind() {
    const e::report r = reported("(?<=\\$\\d*)x");
    BOOST_TEST(r.found.has(f::lookbehind_unbounded) && r.found.has(f::class_digit) &&
               r.found.has(f::core) && !r.found.has(f::lookbehind_fixed));
}

void the_set() {
    e::features a;
    a.set(f::dot).set(f::quantified_nullable);
    e::features b;
    b.set(f::dot);
    BOOST_TEST(b.subset_of(a) && !a.subset_of(b) && a.intersects(b) && !e::features().intersects(a));
    BOOST_TEST(e::features().empty() && !a.empty());
    BOOST_TEST(b.joined(e::features().set(f::quantified_nullable)) == a);
    BOOST_TEST(reported("(").found.empty());
}

}  // namespace

int main() {
    each_feature_from_its_construct();
    the_spec_s_lookbehind();
    the_set();
    return boost::report_errors();
}
