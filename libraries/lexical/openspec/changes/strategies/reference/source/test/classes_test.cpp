// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// ECMA-262's character classes over lexical's tables: contains and ranges agree on every class
// and, for the escapes and a few properties, on every code point; \s is ECMA-262's WhiteSpace and
// LineTerminator; u mode's case folding, its orbits, and the two negations under i; surrogates and
// values past U+10FFFF in no class; and no answer changes with the global or the C locale.

// walk.hpp first: its namespace ecma262::detail must not hide lexical::detail from classes.hpp.
#include <webcpp/lexical/regex/walk.hpp>

#include <webcpp/lexical/regex/classes.hpp>
#include <webcpp/lexical/regex/property.hpp>

#include <webcpp/lexical/detail/regex_tables.hpp>

#include <boost/core/lightweight_test.hpp>

#include <clocale>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <locale>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace e = webcpp::lexical::ecma262;
namespace tables = webcpp::lexical::detail::regex_tables;

namespace {

constexpr char32_t last_code_point = 0x10FFFF;

static_assert(!std::is_constructible_v<e::property, e::property::kind, std::uint16_t>);
static_assert(std::is_trivially_copyable_v<e::property>);
static_assert(!e::property::from_index(e::property::kind::binary, tables::binary_values.size()));
static_assert(!e::property::from_index(e::property::kind::general_category, 65536));
static_assert(!e::property::from_index(static_cast<e::property::kind>(255), 0));

bool surrogate(char32_t cp) {
    return cp >= 0xD800 && cp <= 0xDFFF;
}

/** The class a name of `\\p{...}` names. */
e::char_class named(std::string_view body) {
    const std::optional<e::property> p = e::lookup_property(body);
    if (!BOOST_TEST(p.has_value())) {
        return e::char_class::digit();
    }
    BOOST_TEST(e::property::from_index(p->which(), p->index()) == p);
    return e::char_class::of(*p);
}

/**
 The ranges of `c` are sorted, disjoint and merged but across the surrogates, hold no surrogate,
 and agree with contains at each of their ends and just past them; how many code points they hold.
*/
std::size_t ranges_agree(e::char_class c, std::string_view name) {
    std::size_t held = 0;
    std::optional<char32_t> previous_last;
    bool ok = true;
    for (const e::code_point_range r : e::ranges(c)) {
        ok = ok && r.first <= r.last && r.last <= last_code_point;
        ok = ok && (r.first > 0xDFFF || r.last < 0xD800);
        if (previous_last) {
            // Merged: a gap between two ranges, but the surrogates'.
            ok = ok && r.first > *previous_last + 1;
        }
        ok = ok && e::contains(c, r.first) && e::contains(c, r.last);
        if (r.first != 0 && !surrogate(r.first - 1)) {
            ok = ok && !e::contains(c, r.first - 1);
        }
        if (r.last != last_code_point && !surrogate(r.last + 1)) {
            ok = ok && !e::contains(c, r.last + 1);
        }
        held += r.last - r.first + 1;
        previous_last = r.last;
    }
    if (!BOOST_TEST(ok)) {
        std::cerr << "ranges and contains disagree on " << name << '\n';
    }
    return held;
}

/** Every code point: contains agrees with the ranges, which hold exactly the members. */
void sweep(e::char_class c, std::string_view name) {
    std::vector<bool> in(last_code_point + 1, false);
    for (const e::code_point_range r : e::ranges(c)) {
        for (char32_t cp = r.first; cp <= r.last; ++cp) {
            in[cp] = true;
        }
    }
    std::size_t differ = 0;
    for (char32_t cp = 0; cp <= last_code_point; ++cp) {
        differ += e::contains(c, cp) != in[cp] ? 1 : 0;
    }
    if (!BOOST_TEST_EQ(differ, 0U)) {
        std::cerr << "sweep of " << name << '\n';
    }
}

void every_property_s_ranges_agree_with_contains() {
    std::size_t classes = 0;
    const auto each = [&](std::string_view prefix, std::span<const std::string_view> names) {
        for (const std::string_view n : names) {
            const std::string body = std::string(prefix) + std::string(n);
            const std::size_t held = ranges_agree(named(body), body);
            // Every value holds a code point, but the surrogates', which no class holds.
            if (n != "Cs" && n != "Surrogate") {
                BOOST_TEST_NE(held, 0U);
            } else {
                BOOST_TEST_EQ(held, 0U);
            }
            ++classes;
        }
    };
    each("gc=", tables::general_category_names);
    each("", tables::binary_names);
    each("sc=", tables::script_names);
    each("scx=", tables::script_names);
    BOOST_TEST_GT(classes, 600U);
    for (const e::char_class c : {
             e::char_class::digit(),
             e::char_class::word(),
             e::char_class::word(true),
             e::char_class::space(),
         }) {
        ranges_agree(c, "an escape");
    }
}

void the_escapes_and_some_properties_on_every_code_point() {
    sweep(e::char_class::digit(), "\\d");
    sweep(e::char_class::word(), "\\w");
    sweep(e::char_class::word(true), "\\w under u and i");
    sweep(e::char_class::space(), "\\s");
    sweep(named("Any"), "Any");
    sweep(named("Assigned"), "Assigned");
    sweep(named("L"), "gc=L");
    sweep(named("Cn"), "gc=Cn");
    sweep(named("sc=Latn"), "sc=Latn");
    sweep(named("scx=Grek"), "scx=Grek");
    sweep(named("Alphabetic"), "Alphabetic");
    // Any: every code point but the surrogates.
    std::vector<e::code_point_range> any;
    for (const e::code_point_range r : e::ranges(named("Any"))) {
        any.push_back(r);
    }
    BOOST_TEST(any.size() == 2 && any[0] == (e::code_point_range{.first = 0, .last = 0xD7FF}) &&
               any[1] == (e::code_point_range{.first = 0xE000, .last = last_code_point}));
}

void the_escapes_are_ecma_262_s() {
    const e::char_class zs = named("Zs");
    std::size_t differ = 0;
    for (char32_t cp = 0; cp <= last_code_point; ++cp) {
        const bool line_terminator = cp == 0x0A || cp == 0x0D || cp == 0x2028 || cp == 0x2029;
        const bool white_space =
            cp == 0x09 || cp == 0x0B || cp == 0x0C || cp == 0xFEFF || e::contains(zs, cp);
        differ +=
            e::contains(e::char_class::space(), cp) != (line_terminator || white_space) ? 1 : 0;
        const bool ascii_word = (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
                                (cp >= '0' && cp <= '9') || cp == '_';
        differ += e::contains(e::char_class::word(), cp) != ascii_word ? 1 : 0;
        differ += e::contains(e::char_class::word(true), cp) !=
                          (ascii_word || cp == 0x17F || cp == 0x212A)
                      ? 1
                      : 0;
        differ += e::contains(e::char_class::digit(), cp) != (cp >= '0' && cp <= '9') ? 1 : 0;
    }
    BOOST_TEST_EQ(differ, 0U);
    BOOST_TEST(!e::contains(e::char_class::digit(), U'٣'));  // ARABIC-INDIC THREE: not \d
    BOOST_TEST(e::contains(named("Nd"), U'٣'));
}

void case_folding_is_u_mode_s() {
    BOOST_TEST(e::canonicalize(U'K') == U'k');
    BOOST_TEST(e::canonicalize(U'K') == U'k');  // KELVIN SIGN
    BOOST_TEST(e::canonicalize(U'ſ') == U's');  // LONG S
    BOOST_TEST(e::canonicalize(U'ẞ') == U'ß');  // CAPITAL SHARP S: S, not F's "ss"
    BOOST_TEST(e::canonicalize(U'ß') == U'ß');
    BOOST_TEST(e::canonicalize(U'Σ') == U'σ');
    BOOST_TEST(e::canonicalize(U'ς') == U'σ');  // FINAL SIGMA
    BOOST_TEST(e::canonicalize(U'1') == U'1');

    const e::fold_orbit k = e::case_orbit(U'K');
    BOOST_TEST_EQ(k.size(), 3U);
    BOOST_TEST(k.has(U'k') && k.has(U'K') && k.has(U'K'));
    BOOST_TEST(*k.begin() == U'k');
    const e::fold_orbit sigma = e::case_orbit(U'ς');
    BOOST_TEST(sigma.size() == 3 && sigma.has(U'σ') && sigma.has(U'Σ'));
    BOOST_TEST_EQ(e::case_orbit(U'1').size(), 1U);
    // Every code point's orbit holds it, and every member of an orbit has that orbit's folding.
    std::size_t wrong = 0;
    for (char32_t cp = 0; cp <= last_code_point; ++cp) {
        const e::fold_orbit o = e::case_orbit(cp);
        wrong += o.has(cp) ? 0 : 1;
        for (const char32_t x : o) {
            wrong += e::canonicalize(x) == e::canonicalize(cp) ? 0 : 1;
        }
    }
    BOOST_TEST_EQ(wrong, 0U);
}

void the_negations_under_i() {
    // \W under u and i: the complement of \w with U+017F and U+212A, then matched ignoring case;
    // k matches it not, since every code point of its orbit is a word character.
    BOOST_TEST(!e::contains_ignoring_case(e::char_class::word(true), true, U'k'));
    BOOST_TEST(!e::contains_ignoring_case(e::char_class::word(true), true, U'K'));
    BOOST_TEST(e::contains_ignoring_case(e::char_class::word(true), true, U'-'));
    // With \w's plain set, K's sign would be outside it: why u and i take the wider one.
    BOOST_TEST(e::contains_ignoring_case(e::char_class::word(false), true, U'k'));
    // \P{Lu} under i: a has A in its orbit, but a itself is outside Lu.
    BOOST_TEST(e::contains_ignoring_case(named("Lu"), true, U'a'));
    BOOST_TEST(e::contains_ignoring_case(named("Lu"), true, U'A'));
    BOOST_TEST(e::contains_ignoring_case(named("Lu"), true, U'1'));
    // \p{Lu} under i: a matches through A.
    BOOST_TEST(e::contains_ignoring_case(named("Lu"), false, U'a'));
    BOOST_TEST(!e::contains_ignoring_case(named("Lu"), false, U'1'));
}

void surrogates_and_beyond_are_in_no_class() {
    for (const char32_t cp : {
             char32_t{0xD800},
             char32_t{0xDBFF},
             char32_t{0xDC00},
             char32_t{0xDFFF},
             char32_t{0x110000},
             char32_t{0xFFFFFFFF},
         }) {
        BOOST_TEST(!e::contains(named("Any"), cp));
        BOOST_TEST(!e::contains(named("Cs"), cp));
        BOOST_TEST(!e::contains(named("Assigned"), cp));
        BOOST_TEST(!e::contains(e::char_class::space(), cp));
        BOOST_TEST(e::canonicalize(cp) == cp);
        BOOST_TEST_EQ(e::case_orbit(cp).size(), 1U);
    }
}

/** A digest of many answers, which a locale must not change. */
std::uint64_t answers() {
    std::uint64_t h = 1469598103934665603U;
    const auto mix = [&](std::uint64_t v) { h = (h ^ v) * 1099511628211U; };
    for (char32_t cp = 0; cp < 0x3000; ++cp) {
        mix(e::contains(e::char_class::word(), cp) ? 1 : 0);
        mix(e::contains(e::char_class::space(), cp) ? 1 : 0);
        mix(e::contains(named("L"), cp) ? 1 : 0);
        mix(e::canonicalize(cp));
        mix(e::contains_ignoring_case(named("Lu"), true, cp) ? 1 : 0);
    }
    return h;
}

void no_locale_changes_an_answer() {
    const std::uint64_t classic = answers();
    // The C locale and the global C++ locale, each set to another one where the system has it.
    for (const char* name : {"C.UTF-8", "en_US.UTF-8", "tr_TR.UTF-8", "de_DE.ISO8859-1"}) {
        if (std::setlocale(LC_ALL, name) != nullptr) {
            BOOST_TEST_EQ(answers(), classic);
        }
#ifndef BOOST_NO_EXCEPTIONS
        try {
            std::locale::global(std::locale(name));
            BOOST_TEST_EQ(answers(), classic);
        } catch (const std::exception&) {
            std::cout << "no locale " << name << ", not tried\n";
        }
#endif
    }
    (void)std::setlocale(LC_ALL, "C");
    std::locale::global(std::locale::classic());
    BOOST_TEST_EQ(answers(), classic);
}

}  // namespace

int main() {
    every_property_s_ranges_agree_with_contains();
    the_escapes_and_some_properties_on_every_code_point();
    the_escapes_are_ecma_262_s();
    case_folding_is_u_mode_s();
    the_negations_under_i();
    surrogates_and_beyond_are_in_no_class();
    no_locale_changes_an_answer();
    BOOST_TEST_EQ(e::unicode_version, "17.0.0");
    return boost::report_errors();
}
