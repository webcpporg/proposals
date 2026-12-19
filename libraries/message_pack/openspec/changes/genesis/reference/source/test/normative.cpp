// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Normative coverage of the MessagePack specification (msgpack/msgpack
// spec.md at commit 8aa09e2): every marker, every boundary vector of the
// research checklist, non-minimal widths, the never-used marker, the
// timestamp extension, and malformed input with its error and offset. Every
// vector is decoded through the cursor, the view and the push parser, which
// must agree.

#include "support/common.hpp"

#include <boost/core/lightweight_test.hpp>

#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace test;

struct vector_case {
    std::string_view input;
    std::string_view expected;
};

// Decode through all readers, check agreement, then compare the value text.
void check(vector_case const& c, mp::parse_options const& options = {}) {
    auto const input = hex(c.input);
    auto const got = values(input, options);
    if (!BOOST_TEST_EQ(got, c.expected))
        std::printf("  input: %s\n", std::string(c.input).c_str());
    auto const cursor = by_cursor(input, options);
    auto const view = by_view(input, options);
    auto const whole = by_parser(input, 0, options);
    BOOST_TEST(agree(cursor, view));
    BOOST_TEST(agree(cursor, whole));
    // Incremental input reaches the same acceptance; accepted input the same events.
    auto const bytewise = by_parser(input, 1, options);
    BOOST_TEST_EQ(!bytewise.ec, !cursor.ec);
    if (!cursor.ec)
        BOOST_TEST(agree(bytewise, cursor));
}

void check_all(std::vector<vector_case> const& cases, mp::parse_options const& options = {}) {
    for (auto const& c : cases)
        check(c, options);
}

void marker_map() {
    for (unsigned m = 0; m < 256; ++m) {
        auto const f = mp::format_of(static_cast<std::uint8_t>(m));
        if (m == 0xc1) {
            BOOST_TEST(!f.has_value());
            continue;
        }
        if (!BOOST_TEST(f.has_value()))
            continue;
        mp::kind expected{};
        if (m <= 0x7f || m >= 0xe0 || (m >= 0xcc && m <= 0xd3))
            expected = mp::kind::integer;
        else if (m <= 0x8f || m == 0xde || m == 0xdf)
            expected = mp::kind::map;
        else if (m <= 0x9f || m == 0xdc || m == 0xdd)
            expected = mp::kind::array;
        else if (m <= 0xbf || (m >= 0xd9 && m <= 0xdb))
            expected = mp::kind::str;
        else if (m == 0xc0)
            expected = mp::kind::nil;
        else if (m == 0xc2 || m == 0xc3)
            expected = mp::kind::boolean;
        else if (m >= 0xc4 && m <= 0xc6)
            expected = mp::kind::bin;
        else if (m == 0xca || m == 0xcb)
            expected = mp::kind::floating;
        else
            expected = mp::kind::ext;
        BOOST_TEST(mp::kind_of(*f) == expected);
    }
    // Head sizes, marker plus fixed fields.
    BOOST_TEST_EQ(mp::head_size(mp::format::uint64), 9u);
    BOOST_TEST_EQ(mp::head_size(mp::format::float32), 5u);
    BOOST_TEST_EQ(mp::head_size(mp::format::str8), 2u);
    BOOST_TEST_EQ(mp::head_size(mp::format::ext8), 3u);
    BOOST_TEST_EQ(mp::head_size(mp::format::ext32), 6u);
    BOOST_TEST_EQ(mp::head_size(mp::format::fixext16), 2u);
    BOOST_TEST_EQ(mp::head_size(mp::format::map32), 5u);
    // Every single-byte value decodes or is rejected precisely.
    for (unsigned m = 0; m < 256; ++m) {
        bytes one{static_cast<std::byte>(m)};
        auto const t = by_cursor(one);
        auto const f = mp::format_of(static_cast<std::uint8_t>(m));
        if (m == 0xc1) {
            BOOST_TEST(t.ec == mp::errc::reserved_marker);
        } else if (mp::head_size(*f) > 1) {
            BOOST_TEST(t.ec == mp::errc::incomplete);
        } else if (*f == mp::format::fixstr || *f == mp::format::fixarray ||
                   *f == mp::format::fixmap) {
            // Only the empty forms are complete in one byte.
            BOOST_TEST_EQ(!t.ec, (m & 0x1f) == 0 || ((m & 0xe0) != 0xa0 && (m & 0x0f) == 0));
        } else {
            BOOST_TEST(!t.ec);
        }
    }
}

void fixtures() {
    check_all({
        {"81 a1 61 2a", "{1 s'61' 42 }"},
        {"82 a4 6e 61 6d 65 a4 64 65 6d 6f a6 6c 65 6e 67 74 68 2a",
         "{2 s'6e616d65' s'64656d6f' s'6c656e677468' 42 }"},
        {"93 01 02 03", "[3 1 2 3 ]"},
        {"81 a1 61 92 01 81 a1 62 c0", "{1 s'61' [2 1 {1 s'62' nil } ] }"},
        {"82 a7 63 6f 6d 70 61 63 74 c3 a6 73 63 68 65 6d 61 00",
         "{2 s'636f6d70616374' true s'736368656d61' 0 }"},
        {"90", "[0 ]"},
        {"80", "{0 }"},
        {"a0", "s''"},
        {"c4 00", "b''"},
        {"c0", "nil"},
        {"c2", "false"},
        {"c3", "true"},
    });
    BOOST_TEST_EQ(exact(hex("81 a1 61 2a")),
                  "r0@0 fixmap:{1 k1@1 fixstr:s'61' v1@3 pfix:42 r0@4 fixmap:}");
}

void integers() {
    check_all({
        {"00", "0"},
        {"01", "1"},
        {"7f", "127"},
        {"cc 80", "128"},
        {"cc ff", "255"},
        {"cd 01 00", "256"},
        {"cd 7f ff", "32767"},
        {"cd ff ff", "65535"},
        {"ce 00 01 00 00", "65536"},
        {"ce 7f ff ff ff", "2147483647"},
        {"ce ff ff ff ff", "4294967295"},
        {"cf 00 00 00 01 00 00 00 00", "4294967296"},
        {"cf 7f ff ff ff ff ff ff ff", "9223372036854775807"},
        {"cf 80 00 00 00 00 00 00 00", "9223372036854775808"},
        {"cf ff ff ff ff ff ff ff ff", "18446744073709551615"},
        {"ff", "-1"},
        {"e0", "-32"},
        {"d0 df", "-33"},
        {"d0 80", "-128"},
        {"d1 ff 7f", "-129"},
        {"d1 80 00", "-32768"},
        {"d2 ff ff 7f ff", "-32769"},
        {"d2 80 00 00 00", "-2147483648"},
        {"d3 ff ff ff ff 7f ff ff ff", "-2147483649"},
        {"d3 80 00 00 00 00 00 00 00", "-9223372036854775808"},
    });
    // Every legal width decodes to the same Integer.
    check_all({
        {"cc 00", "0"},
        {"cd 00 00", "0"},
        {"ce 00 00 00 00", "0"},
        {"cf 00 00 00 00 00 00 00 00", "0"},
        {"d0 00", "0"},
        {"d1 00 00", "0"},
        {"d2 00 00 00 00", "0"},
        {"d3 00 00 00 00 00 00 00 00", "0"},
        {"d0 ff", "-1"},
        {"d1 ff ff", "-1"},
        {"d2 ff ff ff ff", "-1"},
        {"d3 ff ff ff ff ff ff ff ff", "-1"},
        {"cc 7f", "127"},
        {"cd 00 ff", "255"},
        {"ce 00 00 ff ff", "65535"},
        {"cf 00 00 00 00 ff ff ff ff", "4294967295"},
        {"d0 e0", "-32"},
        {"d1 ff 80", "-128"},
        {"d2 ff ff 80 00", "-32768"},
        {"d3 ff ff ff ff 80 00 00 00", "-2147483648"},
        {"d0 05", "5"},
        {"d1 00 80", "128"},
    });
    // The exact format stays visible.
    BOOST_TEST_EQ(exact(hex("d0 05")), "r0@0 i8:5");
    BOOST_TEST_EQ(exact(hex("cd 00 ff")), "r0@0 u16:255");
}

void floats() {
    check_all({
        {"ca 3f 80 00 00", "f32:3f800000"},
        {"cb 3f f0 00 00 00 00 00 00", "f64:3ff0000000000000"},
        {"cb bf f0 00 00 00 00 00 00", "f64:bff0000000000000"},
        {"ca 3f c0 00 00", "f32:3fc00000"},
        {"cb 3f b9 99 99 99 99 99 9a", "f64:3fb999999999999a"},
        {"cb 40 09 21 fb 54 44 2d 18", "f64:400921fb54442d18"},
        {"ca 00 00 00 00", "f32:0"},
        {"ca 80 00 00 00", "f32:80000000"},
        {"cb 80 00 00 00 00 00 00 00", "f64:8000000000000000"},
        {"ca 7f 80 00 00", "f32:7f800000"},
        {"ca ff 80 00 00", "f32:ff800000"},
        {"cb 7f f0 00 00 00 00 00 00", "f64:7ff0000000000000"},
        {"ca 7f c0 00 00", "f32:7fc00000"},
        {"cb 7f f8 00 00 00 00 00 00", "f64:7ff8000000000000"},
        // Signaling NaN payloads and NaN signs survive bit for bit.
        {"ca 7f 80 00 01", "f32:7f800001"},
        {"cb 7f f0 00 00 00 00 00 01", "f64:7ff0000000000001"},
        {"ca ff c0 00 01", "f32:ffc00001"},
        {"ca 7f 7f ff ff", "f32:7f7fffff"},
        {"ca 00 00 00 01", "f32:1"},
        {"cb 7e 37 e4 3c 88 00 75 9c", "f64:7e37e43c8800759c"},
    });
    // The double value of a binary32 widens exactly.
    auto const one_and_half = hex("ca 3f c0 00 00");
    auto doc = mp::parse_view(one_and_half);
    BOOST_TEST_EQ(*doc->root().as_double(), 1.5);
    auto const signed_zero = hex("ca 80 00 00 00");
    auto zero = mp::parse_view(signed_zero);
    auto const negative_zero = *zero->root().as_double();
    BOOST_TEST(negative_zero == 0.0 && std::signbit(negative_zero));
}

std::string sized(std::string_view head, std::size_t n, std::uint8_t fill) {
    return std::string(head) + " " + hex_of(repeat(n, fill));
}

std::string payload(char tag, std::size_t n, std::uint8_t fill) {
    return std::string(1, tag) + "'" + hex_of(repeat(n, fill)) + "'";
}

void strings() {
    std::vector<std::pair<std::string, std::string>> table{
        {sized("a0", 0, 0x61), payload('s', 0, 0x61)},
        {sized("a1", 1, 0x61), payload('s', 1, 0x61)},
        {sized("bf", 31, 0x61), payload('s', 31, 0x61)},
        {sized("d9 20", 32, 0x61), payload('s', 32, 0x61)},
        {sized("d9 ff", 255, 0x61), payload('s', 255, 0x61)},
        {sized("da 01 00", 256, 0x61), payload('s', 256, 0x61)},
        {sized("da ff ff", 65535, 0x61), payload('s', 65535, 0x61)},
        {sized("db 00 01 00 00", 65536, 0x61), payload('s', 65536, 0x61)},
        // Non-minimal lengths are the same String.
        {sized("d9 00", 0, 0), payload('s', 0, 0)},
        {sized("da 00 00", 0, 0), payload('s', 0, 0)},
        {sized("db 00 00 00 00", 0, 0), payload('s', 0, 0)},
        {"d9 01 61", "s'61'"},
        {"da 00 01 61", "s'61'"},
        {"db 00 00 00 01 61", "s'61'"},
        {sized("d9 1f", 31, 0x61), payload('s', 31, 0x61)},
        {sized("da 00 20", 32, 0x61), payload('s', 32, 0x61)},
        {"a1 00", "s'00'"},
        // Binary is a distinct family.
        {sized("c4 ff", 255, 0xb0), payload('b', 255, 0xb0)},
        {sized("c5 01 00", 256, 0xb0), payload('b', 256, 0xb0)},
        {sized("c5 ff ff", 65535, 0xb0), payload('b', 65535, 0xb0)},
        {sized("c6 00 01 00 00", 65536, 0xb0), payload('b', 65536, 0xb0)},
        {"c5 00 00", "b''"},
        {"c6 00 00 00 00", "b''"},
        {sized("c5 00 ff", 255, 1), payload('b', 255, 1)},
    };
    for (auto const& [in, out] : table)
        check({in, out});
    BOOST_TEST_EQ(exact(hex("d9 01 61")), "r0@0 str8:s'61'");
    BOOST_TEST_EQ(exact(hex("c4 01 61")), "r0@0 bin8:b'61'");
}

void utf8() {
    // Native readers expose raw bytes; the checked accessor validates.
    struct row {
        std::string_view input;
        bool valid;
    };

    std::vector<row> const rows{
        {"a1 00", true},          {"a2 c2 80", true},       {"a3 ed 9f bf", true},
        {"a3 ef bf bf", true},    {"a4 f4 8f bf bf", true}, {"a1 80", false},
        {"a1 ff", false},         {"a1 c3", false},         {"a2 c3 28", false},
        {"a2 c0 80", false},      {"a3 e0 80 80", false},   {"a3 ed a0 80", false},
        {"a4 f4 90 80 80", false}};
    for (auto const& r : rows) {
        auto const input = hex(r.input);
        BOOST_TEST(!by_cursor(input).ec);
        auto doc = mp::parse_view(input);
        if (!BOOST_TEST(doc.has_value()))
            continue;
        auto const root = doc->root();
        BOOST_TEST(root.as_str().has_value());
        auto const checked = root.as_utf8();
        BOOST_TEST_EQ(checked.has_value(), r.valid);
        if (!r.valid)
            BOOST_TEST(checked.error() == mp::errc::invalid_utf8);
    }
}

void containers() {
    auto const nils = [](std::size_t n) { return hex_of(repeat(n, 0xc0)); };
    auto const nil_events = [](std::size_t n) {
        std::string out;
        for (std::size_t i = 0; i < n; ++i)
            out += "nil ";
        return out;
    };
    auto const pairs = [](std::size_t n) {
        bytes out;
        for (std::size_t i = 0; i < n; ++i) {
            bytes k = i < 128   ? bytes{static_cast<std::byte>(i)}
                      : i < 256 ? bytes{std::byte{0xcc}, static_cast<std::byte>(i)}
                                : bytes{std::byte{0xcd}, static_cast<std::byte>(i >> 8),
                                        static_cast<std::byte>(i & 0xff)};
            out.insert(out.end(), k.begin(), k.end());
            out.push_back(std::byte{0xc0});
        }
        return hex_of(out);
    };
    auto const pair_events = [](std::size_t n) {
        std::string out;
        for (std::size_t i = 0; i < n; ++i)
            out += std::to_string(i) + " nil ";
        return out;
    };
    for (auto [head, n] :
         std::vector<std::pair<std::string, std::size_t>>{{"90", 0},
                                                          {"dc 00 00", 0},
                                                          {"dd 00 00 00 00", 0},
                                                          {"91", 1},
                                                          {"dc 00 01", 1},
                                                          {"dd 00 00 00 01", 1},
                                                          {"9f", 15},
                                                          {"dc 00 10", 16},
                                                          {"dc ff ff", 65535},
                                                          {"dd 00 01 00 00", 65536}}) {
        check({head + nils(n), "[" + std::to_string(n) + " " + nil_events(n) + "]"}, unlimited());
    }
    for (auto [head, n] :
         std::vector<std::pair<std::string, std::size_t>>{{"80", 0},
                                                          {"de 00 00", 0},
                                                          {"df 00 00 00 00", 0},
                                                          {"81", 1},
                                                          {"de 00 01", 1},
                                                          {"df 00 00 00 01", 1},
                                                          {"8f", 15},
                                                          {"de 00 10", 16},
                                                          {"de ff ff", 65535},
                                                          {"df 00 01 00 00", 65536}}) {
        check({head + pairs(n), "{" + std::to_string(n) + " " + pair_events(n) + "}"}, unlimited());
    }
    // msgpack-c fixture pairs.
    check_all({{"91 00", "[1 0 ]"},
               {"dc 00 01 00", "[1 0 ]"},
               {"dd 00 00 00 01 00", "[1 0 ]"},
               {"81 a1 61 61", "{1 s'61' 97 }"},
               {"de 00 01 a1 61 61", "{1 s'61' 97 }"},
               {"df 00 00 00 01 a1 61 61", "{1 s'61' 97 }"},
               {"91 90", "[1 [0 ] ]"},
               {"91 91 a1 61", "[1 [1 s'61' ] ]"}});
}

void map_keys() {
    // Keys of every kind are values; repeated keys are preserved in wire order.
    check_all({
        {"82 a1 61 01 a1 61 02", "{2 s'61' 1 s'61' 2 }"},
        {"82 01 c0 cc 01 c0", "{2 1 nil 1 nil }"},
        {"82 01 c0 a1 31 c0", "{2 1 nil s'31' nil }"},
        {"81 01 a1 61", "{1 1 s'61' }"},
        {"81 c0 c0", "{1 nil nil }"},
        {"81 90 c0", "{1 [0 ] nil }"},
        {"81 80 c0", "{1 {0 } nil }"},
        {"81 ca 7f c0 00 00 c0", "{1 f32:7fc00000 nil }"},
        {"82 cb 00 00 00 00 00 00 00 00 c0 cb 80 00 00 00 00 00 00 00 c0",
         "{2 f64:0 nil f64:8000000000000000 nil }"},
        {"81 c4 01 00 c0", "{1 b'00' nil }"},
        {"81 d4 01 00 c0", "{1 x1'00' nil }"},
        {"81 81 01 02 03", "{1 {1 1 2 } 3 }"},
    });
    BOOST_TEST_EQ(exact(hex("81 91 01 02")),
                  "r0@0 fixmap:{1 k1@1 fixarr:[1 e2@2 pfix:1 k1@3 fixarr:] v1@3 pfix:2 "
                  "r0@4 fixmap:}");
}

void extensions() {
    check_all({
        {"d4 01 aa", "x1'aa'"},
        {"d5 01 aa bb", "x1'aabb'"},
        {"d6 01 aa bb cc dd", "x1'aabbccdd'"},
        {"d7 01 " + hex_of(repeat(8, 0xee)), "x1'" + hex_of(repeat(8, 0xee)) + "'"},
        {"d8 01 " + hex_of(repeat(16, 0xee)), "x1'" + hex_of(repeat(16, 0xee)) + "'"},
        {"c7 00 01", "x1''"},
        {"c7 03 01 aa bb cc", "x1'aabbcc'"},
        {"c7 11 01 " + hex_of(repeat(17, 2)), "x1'" + hex_of(repeat(17, 2)) + "'"},
        {"c7 ff 01 " + hex_of(repeat(255, 3)), "x1'" + hex_of(repeat(255, 3)) + "'"},
        {"c8 01 00 01 " + hex_of(repeat(256, 4)), "x1'" + hex_of(repeat(256, 4)) + "'"},
        {"c8 ff ff 01 " + hex_of(repeat(65535, 5)), "x1'" + hex_of(repeat(65535, 5)) + "'"},
        {"c9 00 01 00 00 01 " + hex_of(repeat(65536, 6)), "x1'" + hex_of(repeat(65536, 6)) + "'"},
        {"c7 01 01 aa", "x1'aa'"},
        {"c7 10 01 " + hex_of(repeat(16, 7)), "x1'" + hex_of(repeat(16, 7)) + "'"},
        {"d4 7f 00", "x127'00'"},
        {"d4 00 00", "x0'00'"},
        {"d4 80 00", "x-128'00'"},
        {"d4 fe 00", "x-2'00'"},
    });
    BOOST_TEST_EQ(exact(hex("c7 01 01 aa")), "r0@0 ext8:x1'aa'");
}

struct stamp_case {
    std::string_view input;
    std::int64_t seconds;
    std::uint32_t nanoseconds;
};

void timestamps() {
    std::vector<stamp_case> const valid{
        {"d6 ff 00 00 00 00", 0, 0},
        {"d6 ff 00 00 00 01", 1, 0},
        {"d6 ff 5a 4a f6 a5", 1514862245, 0},
        {"d6 ff ff ff ff ff", 4294967295, 0},
        {"d7 ff 00 00 00 01 00 00 00 00", 4294967296, 0},
        {"d7 ff 00 00 00 04 00 00 00 00", 0, 1},
        {"d7 ff 00 00 00 04 00 00 00 01", 1, 1},
        {"d7 ff a1 dc d7 c8 5a 4a f6 a5", 1514862245, 678901234},
        {"d7 ff 00 00 00 04 80 00 00 00", 2147483648, 1},
        {"d7 ff ee 6b 27 ff ff ff ff ff", 17179869183, 999999999},
        {"c7 0c ff 00 00 00 00 00 00 00 04 00 00 00 00", 17179869184, 0},
        {"c7 0c ff 00 00 00 00 ff ff ff ff ff ff ff ff", -1, 0},
        {"c7 0c ff 1d cd 65 00 ff ff ff ff ff ff ff ff", -1, 500000000},
        {"c7 0c ff 3b 9a c9 ff ff ff ff ff ff ff ff ff", -1, 999999999},
        {"c7 0c ff 3b 9a c9 ff ff ff ff ff 7c 55 81 7f", -2208988801, 999999999},
        {"c7 0c ff 00 00 00 00 80 00 00 00 00 00 00 00", INT64_MIN, 0},
        {"c7 0c ff 3b 9a c9 ff 7f ff ff ff ff ff ff ff", INT64_MAX, 999999999},
        // Non-minimal layouts and widths.
        {"d7 ff 00 00 00 00 00 00 00 00", 0, 0},
        {"c7 0c ff 00 00 00 00 00 00 00 00 00 00 00 00", 0, 0},
        {"c7 04 ff 00 00 00 00", 0, 0},
        {"c8 00 08 ff 00 00 00 04 00 00 00 01", 1, 1},
    };
    for (auto const& c : valid) {
        auto const input = hex(c.input);
        auto const t = by_cursor(input);
        BOOST_TEST(!t.ec);
        auto doc = mp::parse_view(input);
        if (!BOOST_TEST(doc.has_value()))
            continue;
        auto const instant = doc->root().as_timestamp();
        if (!BOOST_TEST(instant.has_value()))
            continue;
        BOOST_TEST_EQ(instant->seconds, c.seconds);
        BOOST_TEST_EQ(instant->nanoseconds, c.nanoseconds);
        BOOST_TEST(agree(by_parser(input, 1), t));
    }
    std::vector<std::string> const invalid{
        "d7 ff ee 6b 28 00 00 00 00 00",
        "d7 ff ff ff ff fc 00 00 00 00",
        "c7 0c ff 3b 9a ca 00 00 00 00 00 00 00 00 00",
        "c7 0c ff ff ff ff ff 00 00 00 00 00 00 00 00",
        "d4 ff 00",
        "d5 ff 00 00",
        "d8 ff " + hex_of(repeat(16, 0)),
        "c7 00 ff",
        "c7 0b ff " + hex_of(repeat(11, 0)),
        "c7 0d ff " + hex_of(repeat(13, 0)),
    };
    mp::parse_options opaque;
    opaque.timestamps = mp::timestamp_policy::opaque;
    for (auto const& text : invalid) {
        auto const input = hex(text);
        check({text, "error:invalid_timestamp@0"});
        // Every split of the incremental parser reaches the same verdict.
        for (std::size_t k = 0; k <= input.size(); ++k) {
            mp::basic_parser<recording_handler> p(mp::parse_options{});
            error_code ec;
            auto const first = p.write_some(true, mp::byte_view(input).first(k), ec);
            if (!ec)
                p.write_some(false, mp::byte_view(input).subspan(first), ec);
            BOOST_TEST(ec == mp::errc::invalid_timestamp);
            BOOST_TEST_EQ(p.error_offset(), 0u);
        }
        // An opaque reader carries the same bytes as a plain extension.
        auto const t = by_cursor(input, opaque);
        BOOST_TEST(!t.ec);
        auto doc = mp::parse_view(input, opaque);
        if (BOOST_TEST(doc.has_value())) {
            BOOST_TEST(doc->root().as_ext()->type == -1);
            BOOST_TEST(doc->root().as_timestamp().error() == mp::errc::invalid_timestamp);
        }
    }
    check({"d6 ff 00 00", "error:incomplete@0"});
    // A timestamp split anywhere is delivered whole, never in fragments.
    auto const stamp = hex("81 a1 74 c7 0c ff 1d cd 65 00 ff ff ff ff ff ff ff ff");
    for (std::size_t k = 0; k <= stamp.size(); ++k) {
        mp::basic_parser<recording_handler> p(mp::parse_options{});
        error_code ec;
        auto const n = p.write_some(true, mp::byte_view(stamp).first(k), ec);
        p.write_some(false, mp::byte_view(stamp).subspan(n), ec);
        BOOST_TEST(!ec);
        BOOST_TEST_EQ(p.handler().out.fragments, 2u);
    }
}

void malformed() {
    std::vector<vector_case> const cases{
        {"", "error:incomplete@0"},
        {"c1", "error:reserved_marker@0"},
        {"91 c1", "error:reserved_marker@1"},
        {"81 c1 c0", "error:reserved_marker@1"},
        {"82 c0 c0 c1 c0", "error:reserved_marker@3"},
        {"cc", "error:incomplete@0"},
        {"cd 00", "error:incomplete@0"},
        {"cf 00 00 00 00 00 00 00", "error:incomplete@0"},
        {"d3 ff ff ff", "error:incomplete@0"},
        {"ca 00 00 00", "error:incomplete@0"},
        {"cb 00 00 00 00 00 00 00", "error:incomplete@0"},
        {"d9", "error:incomplete@0"},
        {"d9 01", "error:incomplete@0"},
        {"a2 61", "error:incomplete@0"},
        {"c5 00", "error:incomplete@0"},
        // A count the remaining bytes cannot satisfy fails at its header.
        {"92 01", "error:incomplete@0"},
        {"81", "error:incomplete@0"},
        {"81 a1 61", "error:incomplete@3"},
        {"92 92 01 02", "error:incomplete@4"},
        {"91 92 01", "error:incomplete@1"},
        {"c7", "error:incomplete@0"},
        {"c7 01", "error:incomplete@0"},
        {"d4 01", "error:incomplete@0"},
        {"c0 c0", "error:trailing_data@1"},
        {"91 c0 c0", "error:trailing_data@2"},
    };
    check_all(cases);
    // Huge claims in short buffers: budgets first, then the remaining-bytes check.
    check({"dd ff ff ff ff", "error:element_limit_exceeded@0"});
    check({"df ff ff ff ff", "error:element_limit_exceeded@0"});
    check({"c9 ff ff ff ff 01", "error:payload_limit_exceeded@0"});
    check({"db ff ff ff ff", "error:payload_limit_exceeded@0"});
    check({"c6 ff ff ff ff", "error:payload_limit_exceeded@0"});
    auto const open = unlimited();
    check({"dd ff ff ff ff", "error:incomplete@0"}, open);
    check({"dd 00 00 00 02 c0", "error:incomplete@0"}, open);
    check({"df 80 00 00 00 c0 c0", "error:incomplete@0"}, open);
    check({"df ff ff ff ff", "error:incomplete@0"}, open);
    check({"c9 ff ff ff ff 01", "error:incomplete@0"}, open);
    check({"db ff ff ff ff", "error:incomplete@0"}, open);
    check({"c6 ff ff ff ff", "error:incomplete@0"}, open);
    // Depth: 100000 nested arrays stop at the budget without touching the stack.
    auto deep = join(repeat(100000, 0x91), hex("c0"));
    auto const t = by_cursor(deep);
    BOOST_TEST(t.ec == mp::errc::depth_limit_exceeded);
    BOOST_TEST_EQ(t.offset, 64u);
    auto const v = by_view(deep);
    BOOST_TEST(v.ec == mp::errc::depth_limit_exceeded);
    BOOST_TEST_EQ(v.offset, 64u);
    auto o = unlimited();
    o.max_depth = 100000;
    BOOST_TEST(!by_cursor(deep, o).ec);
    // The index is built without recursion; walking it here would recurse.
    BOOST_TEST(mp::parse_view(deep, o).has_value());
    // The stream form accepts two roots and reports where each starts.
    auto const two = by_cursor(hex("c0 c0"), {}, mp::framing::sequence);
    BOOST_TEST(!two.ec);
    BOOST_TEST_EQ(joined(two.events), "r0@0 nil:nil r0@1 nil:nil");
}

void budgets() {
    mp::parse_options o;
    o.max_depth = 2;
    check({"91 91 c0", "[1 [1 nil ] ]"}, o);
    check({"91 91 91 c0", "error:depth_limit_exceeded@2"}, o);
    o = {};
    o.max_input_bytes = 4;
    check({"93 01 02 03", "[3 1 2 3 ]"}, o);
    check({"94 01 02 03 04", "error:input_limit_exceeded@0"}, o);
    check({"a4 61 62 63 64", "error:input_limit_exceeded@0"}, o);
    check({"92 a1 61 cd 00 01", "error:input_limit_exceeded@3"}, o);
    o = {};
    o.max_payload_bytes = 3;
    check({"a3 61 62 63", "s'616263'"}, o);
    check({"a4 61 62 63 64", "error:payload_limit_exceeded@0"}, o);
    check({"c4 04 00 00 00 00", "error:payload_limit_exceeded@0"}, o);
    check({"c7 04 01 00 00 00 00", "error:payload_limit_exceeded@0"}, o);
    o = {};
    o.max_items = 3;
    check({"92 01 02", "[2 1 2 ]"}, o);
    check({"93 01 02 03", "error:item_limit_exceeded@3"}, o);
    o = {};
    o.max_array_elements = 2;
    o.max_map_pairs = 1;
    check({"92 01 02", "[2 1 2 ]"}, o);
    check({"93 01 02 03", "error:element_limit_exceeded@0"}, o);
    check({"81 01 02", "{1 1 2 }"}, o);
    check({"82 01 02 03 04", "error:element_limit_exceeded@0"}, o);
}

}  // namespace

int main() {
    marker_map();
    fixtures();
    integers();
    floats();
    strings();
    utf8();
    containers();
    map_keys();
    extensions();
    timestamps();
    malformed();
    budgets();
    return boost::report_errors();
}
