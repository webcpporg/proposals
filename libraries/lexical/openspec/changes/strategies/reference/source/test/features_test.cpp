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

constexpr std::array<case_of, 48> cases{
    case_of{.feature = f::core, .with = "a", .without = "("},
    case_of{.feature = f::literal_astral, .with = "\xF0\x9F\x90\xB2", .without = "a"},
    case_of{.feature = f::escape_unicode_brace, .with = "\\u{61}", .without = "\\u0061"},
    case_of{.feature = f::escape_surrogate_pair, .with = "\\uD83D\\uDC32", .without = "\\u{1F432}"},
    case_of{.feature = f::escape_control, .with = "\\cJ", .without = "\\n"},
    case_of{.feature = f::dot, .with = "a.b", .without = "a\\.b"},
    case_of{.feature = f::class_digit, .with = "\\D", .without = "\\w"},
    case_of{.feature = f::class_word, .with = "\\w", .without = "\\s"},
    case_of{.feature = f::class_space, .with = "[\\S]", .without = "\\d"},
    case_of{.feature = f::class_escape_negated, .with = "\\W", .without = "\\w"},
    case_of{.feature = f::class_inverted, .with = "[^a]", .without = "[a]"},
    case_of{.feature = f::class_empty, .with = "[]", .without = "[^]"},
    case_of{.feature = f::class_inverted_empty, .with = "[^]", .without = "[]"},
    case_of{.feature = f::class_range_astral, .with = "[a-\\u{1F432}]", .without = "[a-z]"},
    case_of{.feature = f::class_holds_escape, .with = "[\\da]", .without = "\\da"},
    case_of{.feature = f::property_general_category, .with = "\\p{L}", .without = "\\p{Alpha}"},
    case_of{.feature = f::property_script, .with = "\\p{sc=Grek}", .without = "\\p{scx=Grek}"},
    case_of{
        .feature = f::property_script_extensions,
        .with = "\\p{scx=Grek}",
        .without = "\\p{sc=Grek}",
    },
    case_of{.feature = f::property_binary, .with = "\\p{ASCII}", .without = "\\p{Lu}"},
    case_of{.feature = f::property_negated, .with = "\\P{Lu}", .without = "\\p{Lu}"},
    case_of{.feature = f::anchor_start, .with = "^a", .without = "a$"},
    case_of{.feature = f::anchor_end, .with = "a$", .without = "^a"},
    case_of{.feature = f::word_boundary, .with = "\\Ba", .without = "a"},
    case_of{.feature = f::modifier_group, .with = "(?i:a)", .without = "(?:a)"},
    case_of{.feature = f::multiline, .with = "(?m:^a)", .without = "^a"},
    case_of{.feature = f::dot_all, .with = "(?s:.)", .without = "."},
    case_of{.feature = f::ignore_case, .with = "(?i:1)", .without = "(?-i:a)"},
    case_of{.feature = f::ignore_case_non_ascii, .with = "(?i:k)", .without = "(?i:a)"},
    case_of{.feature = f::ignore_case_class, .with = "(?i:\\w)", .without = "(?i:\\d)"},
    case_of{.feature = f::group_capturing, .with = "(a)", .without = "(?<n>a)"},
    case_of{.feature = f::group_named, .with = "(?<n>a)", .without = "(a)"},
    case_of{
        .feature = f::group_named_duplicate,
        .with = "(?<n>a)|(?<n>b)",
        .without = "(?<n>a)|(?<m>b)",
    },
    case_of{.feature = f::lookahead, .with = "(?=a)", .without = "(?<=a)"},
    case_of{.feature = f::lookaround_negative, .with = "(?<!a)", .without = "(?<=a)"},
    case_of{.feature = f::lookbehind_fixed, .with = "(?<=ab)c", .without = "(?<=ab?)c"},
    case_of{.feature = f::lookbehind_variable, .with = "(?<=ab?)c", .without = "(?<=ab*)c"},
    case_of{.feature = f::lookbehind_unbounded, .with = "(?<=\\$\\d*)x", .without = "(?<=\\$\\d)x"},
    case_of{
        .feature = f::lookbehind_unequal_alternatives,
        .with = "(?<=a|bc)d",
        .without = "(?<=ab|cd)e",
    },
    case_of{.feature = f::lookbehind_capture, .with = "(?<=(a))b", .without = "(a)(?<=a)b"},
    case_of{.feature = f::backreference, .with = "(a)\\1", .without = "(?<n>a)\\k<n>"},
    case_of{.feature = f::backreference_named, .with = "(?<n>a)\\k<n>", .without = "(a)\\1"},
    case_of{.feature = f::backreference_forward, .with = "\\1(a)", .without = "(a)\\1"},
    case_of{
        .feature = f::backreference_into_quantified,
        .with = "(?:(a)|b)+\\1",
        .without = "(a)+?b\\k<x>|(?<x>c)",
    },
    case_of{
        .feature = f::backreference_ignore_case,
        .with = "(a)(?i:\\1)",
        .without = "(?i:(a))\\1",
    },
    case_of{.feature = f::quantifier_lazy, .with = "a+?", .without = "a+"},
    case_of{.feature = f::quantifier_counted, .with = "a{2}", .without = "a*"},
    case_of{.feature = f::quantifier_large, .with = "a{1001}", .without = "a{1000}"},
    case_of{.feature = f::quantified_nullable, .with = "(?:a?)*", .without = "(?:a)*"},
};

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

void each_feature_has_its_name() {
    BOOST_TEST_EQ(e::feature_name(f::core), "core");
    BOOST_TEST_EQ(e::feature_name(f::lookbehind_variable), "lookbehind_variable");
    BOOST_TEST_EQ(e::feature_name(f::quantified_nullable), "quantified_nullable");
    BOOST_TEST(e::feature_name(static_cast<f>(e::feature_count)).empty());
    for (std::size_t n = 0; n < e::feature_count; ++n) {
        const std::string_view name = e::feature_name(static_cast<f>(n));
        BOOST_TEST(!name.empty());
        for (std::size_t m = 0; m < n; ++m) {
            BOOST_TEST_NE(name, e::feature_name(static_cast<f>(m)));
        }
    }
}

void ranges_report_both_endpoint_escapes() {
    const e::features core = e::features{}.set(f::core);
    const e::features unicode_brace = core.joined(e::features{}.set(f::escape_unicode_brace));
    const e::features control = core.joined(e::features{}.set(f::escape_control));
    const e::features astral = unicode_brace.joined(
        e::features{}.set(f::class_range_astral).set(f::escape_surrogate_pair));
    BOOST_TEST(reported("[a-z]").found == core);
    BOOST_TEST(reported(R"([\u{61}-z])").found == unicode_brace);
    BOOST_TEST(reported(R"([a-\u{7a}])").found == unicode_brace);
    BOOST_TEST(reported(R"([\0-\x1A])").found == control);
    BOOST_TEST(reported(R"([\x00-\cZ])").found == control);
    BOOST_TEST(reported(R"([\uD83D\uDC32-\u{1F433}])").found == astral);
    BOOST_TEST(reported(R"([\u{1F432}-\uD83D\uDC33])").found == astral);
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
    BOOST_TEST(b.subset_of(a) && !a.subset_of(b) && a.intersects(b) &&
               !e::features().intersects(a));
    BOOST_TEST(e::features().empty() && !a.empty());
    BOOST_TEST(b.joined(e::features().set(f::quantified_nullable)) == a);
    BOOST_TEST(reported("(").found.empty());
}

}  // namespace

int main() {
    each_feature_from_its_construct();
    each_feature_has_its_name();
    ranges_report_both_endpoint_escapes();
    the_spec_s_lookbehind();
    the_set();
    return boost::report_errors();
}
