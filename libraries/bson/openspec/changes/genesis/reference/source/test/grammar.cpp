// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Normative coverage of BSON 1.1: every element type, every framing rule and
// every malformation, each with its error and offset, through the parser,
// the cursor and the views alike.

#include "build.hpp"
#include "support.hpp"

#include <webcpp/bson.hpp>

#include <boost/core/lightweight_test.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace bson = webcpp::bson;
using namespace webcpp::test;
using bson::errc;

/** All three readers reject the input with the same error and offset. */
void expect_error(bytes const& input, errc why, std::size_t offset,
                  bson::parse_options const& options = {}) {
    auto const p = via_parser(input, options);
    auto const c = via_cursor(input, options);
    auto const v = via_view(input, options);
    BOOST_TEST(!p.ok && !c.ok && !v.ok);
    BOOST_TEST(p.code == why);
    BOOST_TEST(c.code == why);
    BOOST_TEST(v.code == why);
    BOOST_TEST_EQ(p.offset, offset);
    BOOST_TEST_EQ(c.offset, offset);
    BOOST_TEST_EQ(v.offset, offset);
}

/** All three readers accept the input with the same trace. */
void expect_trace(bytes const& input, std::string const& trace,
                  bson::parse_options const& options = {}) {
    auto const p = via_parser(input, options);
    auto const c = via_cursor(input, options);
    auto const v = via_view(input, options);
    BOOST_TEST(p.ok);
    BOOST_TEST(c.ok);
    BOOST_TEST(v.ok);
    BOOST_TEST_EQ(p.trace, trace);
    BOOST_TEST_EQ(c.trace, trace);
    BOOST_TEST_EQ(v.trace, trace);
}

// The mission fixture {"a": int32(42)} and its exact native events.
void fixture_a42() {
    auto const input = hex("0c 00 00 00 10 61 00 2a 00 00 00 00");
    BOOST_TEST(input == doc({elem(0x10, "a", i32(42))}));
    expect_trace(input, R"({ k"a" i42 } )");
    error_code ec;
    bson::cursor c(input, ec);
    require(BOOST_TEST(!ec));
    auto e = c.current();
    BOOST_TEST(e.kind == bson::event_kind::document_begin);
    BOOST_TEST(e.type == bson::element_type::document);
    BOOST_TEST_EQ(e.offset, 0u);
    BOOST_TEST_EQ(e.length, 12u);
    BOOST_TEST_EQ(e.depth, 0u);
    c.next(ec);
    e = c.current();
    BOOST_TEST(e.kind == bson::event_kind::key);
    BOOST_TEST(e.type == bson::element_type::int32);
    BOOST_TEST_EQ(e.element, 4u);
    BOOST_TEST_EQ(e.offset, 5u);
    BOOST_TEST_EQ(e.text(), "a");
    BOOST_TEST_EQ(e.length, 1u);
    BOOST_TEST_EQ(e.depth, 1u);
    c.next(ec);
    e = c.current();
    BOOST_TEST(e.kind == bson::event_kind::scalar);
    BOOST_TEST_EQ(e.offset, 7u);
    BOOST_TEST_EQ(e.length, 4u);
    BOOST_TEST_EQ(e.int32(), 42);
    BOOST_TEST(e.data.data() == input.data() + 7);
    c.next(ec);
    e = c.current();
    BOOST_TEST(e.kind == bson::event_kind::document_end);
    BOOST_TEST_EQ(e.offset, 0u);
    BOOST_TEST_EQ(e.length, 12u);
    BOOST_TEST_EQ(e.value, 1u);
    c.next(ec);
    BOOST_TEST(!ec);
    BOOST_TEST(c.done());
}

// The malformed variants of the fixture (spec note section 9), with distinct errors.
void fixture_malformations() {
    // Length -1, 4 and an overrun: three distinct errors, all at offset 0.
    expect_error(hex("ffffffff 10 6100 2a000000 00"), errc::negative_length, 0);
    expect_error(hex("04000000 10 6100 2a000000 00"), errc::document_too_short, 0);
    expect_error(hex("0d000000 10 6100 2a000000 00"), errc::document_overrun, 0);
    // Length 13 with a 13th byte: the terminator at 11 comes before the end.
    expect_error(hex("0d000000 10 6100 2a000000 00 00"), errc::unexpected_terminator, 11);
    // Length 11: the int32 would end at 11, past the terminator at 10.
    expect_error(hex("0b000000 10 6100 2a000000 00"), errc::element_overrun, 7);
    expect_error(hex("0b000000 10 6100 2a000000"), errc::element_overrun, 7);
    expect_error(hex("0c000000 10 6100 2a000000 00 ff"), errc::trailing_data, 12);
    expect_error(hex("0c000000 10 6100 2a00"), errc::document_overrun, 0);
    expect_error(hex("0c000000 10 6100 2a000000 01"), errc::invalid_terminator, 11);
    expect_error(hex("0c000000 14 6100 2a000000 00"), errc::unknown_element_type, 4);
    expect_error(hex("0c000000 10 616161616161 00"), errc::unterminated_cstring, 5);
    expect_error(hex("ffffff7f 10 6100 2a000000 00"), errc::document_overrun, 0);
    expect_error(hex("00000080 10 6100 2a000000 00"), errc::negative_length, 0);
    // A child may never overrun its parent: checked before advancing into it.
    expect_error(hex("14000000 03 6100 0d000000 10 6100 2a000000 00 00"), errc::document_overrun,
                 7);
    expect_trace(hex("14000000 03 6100 0c000000 10 6100 2a000000 00 00"),
                 R"({ k"a" { k"a" i42 } } )");
    // An empty input and a length cut short.
    expect_error({}, errc::incomplete_document, 0);
    expect_error(hex("0500"), errc::incomplete_document, 0);
    expect_error(hex("05000000"), errc::document_overrun, 0);
    expect_error(hex("0500000001"), errc::invalid_terminator, 4);
    expect_error(hex("07000000000000"), errc::unexpected_terminator, 4);
    expect_error(hex("07000000800000"), errc::unknown_element_type, 4);
}

// Every element type of BSON 1.1 in one document, read by all three readers.
void every_type() {
    bytes const id = hex("56e1fc72e0c917e9c4714161");
    bytes const dec = hex("01000000000000000000000000004030");
    auto const input = doc({
        elem(0x01, "d", le(std::bit_cast<std::uint64_t>(1.5), 8)),
        elem(0x02, "s", str(std::string_view("a\0b\xc3\xa9", 5))),
        elem(0x03, "o", doc({elem(0x0a, "n", {})})),
        elem(0x04, "a", doc({elem(0x10, "0", i32(-1)), elem(0x08, "1", byte1(1))})),
        elem(0x05, "b", binary(0x80, hex("0102"))),
        elem(0x06, "u", {}),
        elem(0x07, "i", id),
        elem(0x08, "f", byte1(0)),
        elem(0x09, "t", le(static_cast<std::uint64_t>(-284643869501LL), 8)),
        elem(0x0a, "z", {}),
        elem(0x0b, "r", cat({cstr("^a.c$"), cstr("imx")})),
        elem(0x0c, "p", cat({str("db.coll"), id})),
        elem(0x0d, "j", str("f()")),
        elem(0x0e, "y", str("sym")),
        elem(0x0f, "w", code_with_scope("x+1", doc({elem(0x10, "x", i32(1))}))),
        elem(0x10, "n", i32(std::numeric_limits<std::int32_t>::min())),
        elem(0x11, "T", le((std::uint64_t{123456789} << 32) | 42, 8)),
        elem(0x12, "l",
             le(static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()), 8)),
        elem(0x13, "D", dec),
        elem(0xff, "m", {}),
        elem(0x7f, "M", {}),
    });
    std::string const trace =
        R"({ k"d" d000000000000f83f k"s" s"a\x00b\xc3\xa9" k"o" { k"n" null } )"
        R"(k"a" [ i-1 true ] k"b" x128:0102 k"u" undefined k"i" o56e1fc72e0c917e9c4714161 )"
        R"(k"f" false k"t" t-284643869501 k"z" null k"r" r"^a.c$""imx" )"
        R"t(k"p" p"db.coll"56e1fc72e0c917e9c4714161 k"j" j"f()" k"y" y"sym" )t"
        R"(k"w" ( c"x+1" { k"x" i1 } ) k"n" i-2147483648 k"T" T42,123456789 )"
        R"(k"l" l9223372036854775807 k"D" D01000000000000000000000000004030 )"
        R"(k"m" minkey k"M" maxkey } )";
    expect_trace(input, trace);

    // Typed access through the view.
    auto parsed = bson::parse_view(input);
    require(BOOST_TEST(parsed.has_value()));
    auto root = parsed->root();
    BOOST_TEST_EQ(*root.at("d")->as_double(), 1.5);
    BOOST_TEST_EQ(*root.at("s")->as_string(), std::string_view("a\0b\xc3\xa9", 5));
    BOOST_TEST(root.at("o")->at("n")->is_null());
    BOOST_TEST_EQ(*root.at("a")->at(std::size_t{0})->as_int32(), -1);
    BOOST_TEST_EQ(*root.at("a")->at(std::size_t{1})->as_bool(), true);
    auto b = *root.at("b")->as_binary();
    BOOST_TEST_EQ(b.subtype, 0x80);
    BOOST_TEST_EQ(to_hex(b.data), "0102");
    BOOST_TEST(root.at("u")->is_undefined());
    BOOST_TEST_EQ(to_hex(root.at("i")->as_object_id()->bytes), to_hex(id));
    BOOST_TEST_EQ(*root.at("f")->as_bool(), false);
    BOOST_TEST_EQ(*root.at("t")->as_datetime(), -284643869501LL);
    auto r = *root.at("r")->as_regex();
    BOOST_TEST_EQ(r.pattern, "^a.c$");
    BOOST_TEST_EQ(r.options, "imx");
    auto p = *root.at("p")->as_db_pointer();
    BOOST_TEST_EQ(p.collection, "db.coll");
    BOOST_TEST_EQ(to_hex(p.id.bytes), to_hex(id));
    BOOST_TEST_EQ(*root.at("j")->as_javascript(), "f()");
    BOOST_TEST_EQ(*root.at("y")->as_symbol(), "sym");
    auto w = *root.at("w")->as_code_with_scope();
    BOOST_TEST_EQ(w.code, "x+1");
    BOOST_TEST_EQ(*w.scope.at("x")->as_int32(), 1);
    BOOST_TEST_EQ(*root.at("n")->as_int32(), std::numeric_limits<std::int32_t>::min());
    auto ts = *root.at("T")->as_timestamp();
    BOOST_TEST_EQ(ts.increment, 42u);
    BOOST_TEST_EQ(ts.seconds, 123456789u);
    BOOST_TEST_EQ(*root.at("l")->as_int64(), std::numeric_limits<std::int64_t>::max());
    auto d = *root.at("D")->as_decimal128();
    BOOST_TEST_EQ(d.high(), 0x3040000000000000ULL);
    BOOST_TEST_EQ(d.low(), 1u);
    BOOST_TEST(root.at("m")->is_min_key());
    BOOST_TEST(root.at("M")->is_max_key());
    // Every type mismatch is reported, never converted.
    BOOST_TEST(root.at("n")->as_int64().error() == errc::type_mismatch);
    BOOST_TEST(root.at("d")->as_int32().error() == errc::type_mismatch);
    BOOST_TEST(root.at("s")->as_symbol().error() == errc::type_mismatch);
    BOOST_TEST(root.at("y")->as_string().error() == errc::type_mismatch);
    BOOST_TEST(root.at("missing").error() == errc::key_not_found);
    BOOST_TEST(root.at("a")->at(std::size_t{2}).error() == errc::index_out_of_range);
    BOOST_TEST(root.at(std::size_t{0}).error() == errc::type_mismatch);
}

// Double bits survive: negative zero, NaN payloads and infinities.
void double_bits() {
    for (std::uint64_t bits : {0x8000000000000000ULL, 0x7ff8000000000012ULL, 0x7ff0000000000000ULL,
                               0xfff0000000000000ULL, 0x7ff4000000000000ULL}) {
        auto const input = doc({elem(0x01, "d", le(bits, 8))});
        error_code ec;
        bson::cursor c(input, ec);
        c.next(ec);
        c.next(ec);
        BOOST_TEST_EQ(std::bit_cast<std::uint64_t>(c.current().number()), bits);
        auto out = reencode(input, ec);
        BOOST_TEST(!ec);
        BOOST_TEST(out == input);
    }
}

// Strings: S1 to S4, embedded zeroes, UTF-8 widths (spec note 4.2).
void strings() {
    expect_trace(doc({elem(0x02, "a", str(""))}), R"({ k"a" s"" } )");
    expect_trace(doc({elem(0x02, "a", str("\xe2\x98\x86"))}), R"({ k"a" s"\xe2\x98\x86" } )");
    expect_trace(doc({elem(0x02, "a", str(std::string_view("ab\0bab\0babab", 12)))}),
                 R"({ k"a" s"ab\x00bab\x00babab" } )");
    expect_error(hex("0C0000000261000000000000"), errc::invalid_string_length, 7);
    expect_error(hex("0C000000026100FFFFFFFF00"), errc::negative_length, 7);
    expect_error(hex("10000000026100050000006200620000"), errc::element_overrun, 7);
    expect_error(hex("120000000200FFFFFF00666F6F6261720000"), errc::element_overrun, 6);
    expect_error(hex("1000000002610004000000616263FF00"), errc::unterminated_string, 14);
    expect_error(hex("0E00000002610001000000000000"), errc::unexpected_terminator, 12);
    expect_error(hex("0E00000002610002000000E90000"), errc::invalid_utf8, 11);
    // Overlong, surrogate, beyond U+10FFFF, stray continuation, truncated.
    for (std::string_view bad :
         {"\xc0\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\x80", "\xe2\x98"}) {
        expect_error(doc({elem(0x02, "a", str(bad))}), errc::invalid_utf8, 11);
        expect_error(doc({elem(0x0d, "a", str(bad))}), errc::invalid_utf8, 11);
        expect_error(doc({elem(0x0e, "a", str(bad))}), errc::invalid_utf8, 11);
    }
    // A bad sequence after valid text is located at its first byte.
    expect_error(doc({elem(0x02, "a", str("ok\xe9"))}), errc::invalid_utf8, 13);
}

// Keys are cstrings: bounded by the terminator, no embedded 0x00, UTF-8.
void keys() {
    expect_trace(doc({elem(0x0a, "", {}), elem(0x0a, "$a.b", {})}),
                 R"({ k"" null k"$a.b" null } )");
    // Repeated names are preserved in order.
    expect_trace(doc({elem(0x10, "x", i32(1)), elem(0x10, "x", i32(2))}),
                 R"({ k"x" i1 k"x" i2 } )");
    expect_error(doc({elem(0x0a, "\xff", {})}), errc::invalid_utf8, 5);
    expect_error(doc({elem(0x0a, "a\xc3", {})}), errc::invalid_utf8, 6);
    // A key written with an embedded zero leaves a 0x00 type byte early.
    expect_error(hex("0D000000107800000100000000"), errc::unexpected_terminator, 11);
}

// Arrays: keys "0", "1", ... in strict mode; any keys with the accept policy.
void arrays() {
    expect_trace(doc({elem(0x04, "a", doc({}))}), R"({ k"a" [ ] } )");
    auto const ten = [] {
        bytes body;
        for (int i = 0; i < 11; ++i) {
            auto const e = elem(0x10, std::to_string(i), i32(i));
            body.insert(body.end(), e.begin(), e.end());
        }
        return cat({i32(static_cast<std::int64_t>(body.size()) + 5), body, byte1(0)});
    }();
    expect_trace(doc({elem(0x04, "a", ten)}), R"({ k"a" [ i0 i1 i2 i3 i4 i5 i6 i7 i8 i9 i10 ] } )");
    bson::parse_options lenient;
    lenient.array_keys = bson::array_key_policy::accept;
    for (auto const& keys : {std::vector<std::string_view>{"", "1"},
                             {"0", "0"},
                             {"a", "b"},
                             {"1", "0"},
                             {"00", "1"}}) {
        auto const input = doc(
            {elem(0x04, "a", doc({elem(0x10, keys[0], i32(10)), elem(0x10, keys[1], i32(20))}))});
        // The first key is checked at 12; a correct "0" moves the check to 19.
        expect_error(input, errc::invalid_array_key, keys[0] == "0" ? 19 : 12);
        expect_trace(input, R"({ k"a" [ i10 i20 ] } )", lenient);
        error_code ec;
        auto const canonical = reencode(input, ec, lenient);
        BOOST_TEST(!ec);
        BOOST_TEST(
            canonical ==
            doc({elem(0x04, "a", doc({elem(0x10, "0", i32(10)), elem(0x10, "1", i32(20))}))}));
    }
    // Strict keys still need their terminator, before the array's end.
    expect_error(hex("0e000000 04 6100 06000000 0a 30 00"), errc::unterminated_cstring, 12);
    // Array framing errors (corpus array.json).
    expect_error(hex("140000000461000D0000001030000A0000000000"), errc::document_overrun, 7);
    expect_error(hex("140000000461000B0000001030000A0000000000"), errc::element_overrun, 14);
    expect_error(hex("1A00000004666F6F00100000000230000500000062617A000000"), errc::element_overrun,
                 16);
}

// Binary: subtypes, zero length, the old subtype 0x02 and its inner length.
void binaries() {
    expect_trace(doc({elem(0x05, "x", binary(0, {}))}), R"({ k"x" x0: } )");
    for (unsigned subtype : {0u, 1u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 0x0au, 0x7fu, 0x80u, 0xffu}) {
        auto const input = doc({elem(0x05, "x", binary(subtype, hex("deadbeef")))});
        expect_trace(input, R"({ k"x" x)" + std::to_string(subtype) + R"(:deadbeef } )");
    }
    // Subtype 0x02 holds an inner length; the value is the inner payload.
    auto const old = hex("13000000 05 7800 06000000 02 02000000 FFFF 00");
    expect_trace(old, R"({ k"x" x2:ffff } )");
    error_code ec;
    BOOST_TEST(reencode(old, ec) == old);
    expect_error(hex("13000000057800060000000203000000FFFF00"), errc::invalid_old_binary_length,
                 12);
    expect_error(hex("13000000057800060000000201000000FFFF00"), errc::invalid_old_binary_length,
                 12);
    expect_error(hex("130000000578000600000002FFFFFFFFFFFF00"), errc::invalid_old_binary_length,
                 12);
    expect_error(doc({elem(0x05, "x", cat({i32(3), byte1(2), hex("aabbcc")}))}),
                 errc::invalid_old_binary_length, 12);
    expect_error(hex("0D000000057800FFFFFFFF0000"), errc::negative_length, 7);
    expect_error(hex("1D000000057800FF0000000573FFD26444B34C6990E8E7D1DFC035D400"),
                 errc::element_overrun, 7);
}

// Booleans are exactly 0x00 or 0x01.
void booleans() {
    expect_trace(hex("090000000862000100"), R"({ k"b" true } )");
    expect_trace(hex("090000000862000000"), R"({ k"b" false } )");
    expect_error(hex("090000000862000200"), errc::invalid_boolean, 7);
    expect_error(hex("09000000086200FF00"), errc::invalid_boolean, 7);
}

// Fixed-width values must end before the terminator.
void fixed_widths() {
    expect_error(hex("0C0000000961001234567800"), errc::element_overrun, 7);
    expect_error(hex("090000001061000500"), errc::element_overrun, 7);
    expect_error(hex("0C0000001261001234567800"), errc::element_overrun, 7);
    expect_error(hex("0f0000001161002A00000015CD5B00"), errc::element_overrun, 7);
    expect_error(hex("0B0000000164000000F03F00"), errc::element_overrun, 7);
    expect_error(hex("1200000007610056E1FC72E0C917E9C471"), errc::document_overrun, 0);
    expect_error(hex("17000000 13 6400 00000000000000000000000000000000"), errc::element_overrun,
                 7);
}

// Regex: two cstrings; option order preserved, or required sorted by policy.
void regexes() {
    expect_trace(hex("0A0000000B6100000000"), R"({ k"a" r"""" } )");
    auto const unsorted = doc({elem(0x0b, "a", cat({cstr("abc"), cstr("mix")}))});
    expect_trace(unsorted, R"({ k"a" r"abc""mix" } )");
    bson::parse_options sorted;
    sorted.regex_options = bson::regex_option_policy::sorted;
    expect_error(unsorted, errc::unsorted_regex_options, 11, sorted);
    expect_error(doc({elem(0x0b, "a", cat({cstr("abc"), cstr("ii")}))}),
                 errc::unsorted_regex_options, 11, sorted);
    expect_trace(doc({elem(0x0b, "a", cat({cstr("abc"), cstr("imsux")}))}),
                 R"({ k"a" r"abc""imsux" } )", sorted);
    // A 0x00 inside the pattern or the options shows up as a bad type byte.
    expect_error(hex("0F0000000B610061006300696D0000"), errc::unknown_element_type, 11);
    expect_error(hex("100000000B61006162630069006D0000"), errc::unknown_element_type, 13);
    // Both cstrings end before the terminator.
    expect_error(hex("0a000000 0b 6100 6162 00"), errc::unterminated_cstring, 7);
    expect_error(hex("0b000000 0b 6100 6100 69 00"), errc::unterminated_cstring, 9);
    expect_error(doc({elem(0x0b, "a", cat({cstr("\xff"), cstr("")}))}), errc::invalid_utf8, 7);
    expect_error(doc({elem(0x0b, "a", cat({cstr(""), cstr("\xc3")}))}), errc::invalid_utf8, 8);
}

// DBPointer (deprecated): a namespace string and 12 bytes.
void db_pointers() {
    expect_trace(hex("1A0000000C610002000000620056E1FC72E0C917E9C471416100"),
                 R"({ k"a" p"b"56e1fc72e0c917e9c4714161 } )");
    expect_error(hex("1A0000000C6100FFFFFFFF620056E1FC72E0C917E9C471416100"), errc::negative_length,
                 7);
    expect_error(hex("1A0000000C610000000000620056E1FC72E0C917E9C471416100"),
                 errc::invalid_string_length, 7);
    expect_error(hex("1A0000000C610002000000626256E1FC72E0C917E9C471416100"),
                 errc::unterminated_string, 12);
    expect_error(hex("160000000C61000300000061620056E1FC72E0C91700"), errc::element_overrun, 7);
    expect_error(hex("1A0000000C61000300000061620056E1FC72E0C917E9C4716100"), errc::element_overrun,
                 7);
    expect_error(hex("1A0000000C610002000000E90056E1FC72E0C917E9C471416100"), errc::invalid_utf8,
                 11);
}

// Code with scope: total length consistency C1 to C5 (spec note 4.15).
void code_with_scope_rules() {
    expect_trace(hex("160000000F61000E0000000100000000050000000000"), R"({ k"a" ( c"" { } ) } )");
    auto const t = [](char const* total) {
        return hex(std::string("280000000F6100") + total +
                   "0500000061626364001300000010780001000000107900010000000000");
    };
    expect_trace(t("20000000"), R"({ k"a" ( c"abcd" { k"x" i1 k"y" i1 } ) } )");
    expect_error(t("00000000"), errc::invalid_code_with_scope_length, 7);
    expect_error(t("FFFFFFFF"), errc::negative_length, 7);
    expect_error(hex("160000000F61000D0000000100000000050000000000"),
                 errc::invalid_code_with_scope_length, 7);
    expect_error(t("1F000000"), errc::document_overrun, 20);
    expect_error(t("21000000"), errc::element_overrun, 7);
    expect_error(t("FF000000"), errc::element_overrun, 7);
    auto const s = [](char const* length) {
        return hex(std::string("280000000F610020000000") + length +
                   "61626364001300000010780001000000107900010000000000");
    };
    expect_error(s("04000000"), errc::unterminated_string, 18);
    expect_error(s("06000000"), errc::unterminated_string, 20);
    expect_error(s("FFFFFFFF"), errc::negative_length, 11);
    expect_error(s("FF000000"), errc::element_overrun, 11);
    expect_error(hex("1C0000000F001500000001000000000C000000020000000000000000"),
                 errc::invalid_string_length, 21);
    // A scope that ends before the declared total.
    auto const short_scope =
        cat({hex("17000000 0F 6100"), i32(15), str(""), doc({}), byte1(0), byte1(0)});
    expect_error(short_scope, errc::invalid_code_with_scope_length, 7);
    // A code that leaves no room for the scope's length.
    auto const no_room = cat({hex("16000000 0F 6100"), i32(14), str("abcde"), byte1(0)});
    expect_error(no_room, errc::invalid_code_with_scope_length, 7);
}

// Embedded documents (corpus document.json).
void documents() {
    expect_trace(hex("0D000000037800050000000000"), R"({ k"x" { } } )");
    expect_error(hex("1800000003666F6F000F0000001062617200FFFFFF7F0000"), errc::document_overrun,
                 9);
    // The boolean would occupy the inner terminator: a value overrun, found first.
    expect_error(hex("1500000003666F6F000A0000000862617200010000"), errc::element_overrun, 18);
    expect_error(hex("1C00000003666F6F001200000002626172000500000062617A000000"),
                 errc::element_overrun, 18);
    expect_error(hex("150000000378000D00000010610000010000000000"), errc::unexpected_terminator,
                 18);
    expect_error(doc({elem(0x03, "a", hex("04000000 00"))}), errc::document_too_short, 7);
    expect_error(doc({elem(0x03, "a", hex("ffffffff 00"))}), errc::negative_length, 7);
    expect_error(hex("0a000000 03 6100 0500 00"), errc::element_overrun, 7);
}

// Limits are policies, separate from format rules, each with its own error.
void limits() {
    auto const input = doc({elem(0x02, "key", str("abcd")), elem(0x05, "b", binary(0, hex("0102"))),
                            elem(0x04, "a", doc({elem(0x0a, "0", {}), elem(0x0a, "1", {})}))});
    expect_trace(input, R"({ k"key" s"abcd" k"b" x0:0102 k"a" [ null null ] } )");
    bson::parse_options o;
    o.limits.max_document_size = input.size() - 1;
    expect_error(input, errc::document_too_large, 0, o);
    o = {};
    o.limits.max_key_size = 2;
    expect_error(input, errc::size_limit_exceeded, 5, o);
    o = {};
    o.limits.max_string_size = 3;
    expect_error(input, errc::size_limit_exceeded, 9, o);
    o = {};
    o.limits.max_binary_size = 1;
    expect_error(input, errc::size_limit_exceeded, 21, o);
    o = {};
    o.limits.max_elements = 2;
    expect_error(input, errc::element_limit_exceeded, 28, o);
    o = {};
    o.limits.max_total_elements = 4;
    expect_error(input, errc::element_limit_exceeded, 38, o);
    o = {};
    o.limits.max_depth = 1;
    expect_error(input, errc::depth_limit_exceeded, 31, o);
    o.limits.max_depth = 0;
    expect_error(input, errc::depth_limit_exceeded, 0, o);
    // The MongoDB 16 MiB server limit is an opt-in policy value.
    BOOST_TEST_EQ(bson::mongodb_max_document_size, 16u * 1024 * 1024);
    BOOST_TEST_EQ(bson::limits{}.max_document_size, bson::format_max_size);
}

/** n nested documents under key "a", innermost empty: level k starts at 7k. */
bytes nested(std::size_t n) {
    bytes out;
    for (std::size_t k = 0; k <= n; ++k) {
        auto const length = i32(static_cast<std::int64_t>(5 + 8 * (n - k)));
        out.insert(out.end(), length.begin(), length.end());
        if (k != n)
            for (auto b : {0x03, 0x61, 0x00})
                out.push_back(static_cast<std::byte>(b));
    }
    out.insert(out.end(), n + 1, std::byte{0});
    return out;
}

// Depth is an explicit stack: deep documents never recurse, and the limit holds.
void depth() {
    auto const deep = nested(127);
    BOOST_TEST(via_cursor(deep).ok);
    BOOST_TEST(via_view(deep).ok);
    BOOST_TEST(via_parser(deep).ok);
    auto const deeper = nested(128);
    std::size_t const offset = 128 * 7;
    expect_error(deeper, errc::depth_limit_exceeded, offset);
    bson::parse_options o;
    o.limits.max_depth = 100000;
    auto const bomb = nested(20000);
    auto const cursor = via_cursor(bomb, o);
    BOOST_TEST(cursor.ok);
    BOOST_TEST_EQ(via_parser(bomb, o).trace, cursor.trace);
    BOOST_TEST_EQ(via_view(bomb, o).trace, cursor.trace);
    auto indexed = bson::parse_view(bomb, o);
    require(BOOST_TEST(indexed.has_value()));
    BOOST_TEST_EQ(indexed->record_count(), 20001u);
}

// Every type byte outside the specification is an error; none can be skipped.
void unknown_types() {
    for (unsigned t = 0x14; t < 0x100; ++t) {
        if (t == 0x7f || t == 0xff)
            continue;
        expect_error(doc({elem(t, "a", {})}), errc::unknown_element_type, 4);
    }
}

}  // namespace

int main() {
    fixture_a42();
    fixture_malformations();
    every_type();
    double_bits();
    strings();
    keys();
    arrays();
    binaries();
    booleans();
    fixed_widths();
    regexes();
    db_pointers();
    code_with_scope_rules();
    documents();
    limits();
    depth();
    unknown_types();
    return boost::report_errors();
}
