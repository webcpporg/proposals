// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The test vectors of the UBJSON specification checklist (spec-ubjson
// section 15): valid inputs with their canonical trace and invalid inputs
// with their error and absolute byte offset. Derived from the Draft 12 text;
// no external corpus is copied.

#ifndef WEBCPP_UBJSON_TEST_VECTORS_HPP
#define WEBCPP_UBJSON_TEST_VECTORS_HPP

#include "support.hpp"

#include <string>
#include <vector>

namespace test {

using ub::errc;

struct valid_case {
    char const* id;
    std::string input;
    std::string trace;
};

struct invalid_case {
    char const* id;
    std::string input;
    errc error;
    std::size_t offset;
};

inline std::string repeat(std::string const& token, std::size_t n) {
    std::string out;
    for (std::size_t i = 0; i < n; ++i)
        out += (i ? " " : "") + token;
    return out;
}

inline std::vector<valid_case> valid_cases() {
    std::string const privet = "\xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82";
    return {
        // Scalars.
        {"V01", "5a", "Z"},
        {"V02", "54", "T"},
        {"V03", "46", "F"},
        {"V04", "69 80", "i-128"},
        {"V05", "69 7f", "i127"},
        {"V06", "69 ff", "i-1"},
        {"V07", "55 00", "U0"},
        {"V08", "55 ff", "U255"},
        {"V09", "49 80 00", "I-32768"},
        {"V10", "49 01 00", "I256"},
        {"V11", "49 fe ff", "I-257"},
        {"V12", "6c 7f ff ff ff", "l2147483647"},
        {"V13", "6c 80 00 00 00", "l-2147483648"},
        {"V14", "4c 7f ff ff ff ff ff ff ff", "L9223372036854775807"},
        {"V15", "4c 80 00 00 00 00 00 00 00", "L-9223372036854775808"},
        {"V16", "4c 00 00 00 00 00 00 00 05", "L5"},
        {"V17", "64 3f 80 00 00", "d3f800000"},
        {"V18", "64 40 48 f5 c3", "d4048f5c3"},
        {"V19", "44 40 fb a5 bc 94 bc 34 cf", "D40fba5bc94bc34cf"},
        {"V20", "44 80 00 00 00 00 00 00 00", "D8000000000000000"},
        {"V21", "64 7f 80 00 00", "d7f800000"},
        {"V21b", "44 7f f8 00 00 00 00 00 01", "D7ff8000000000001"},
        {"V22", "48 69 16 33 2e 31 34 31 35 39 32 36 35 33 35 38 39 37 39 33 32 33 38 34 36",
         "H\"3.14159265358979323846\""},
        {"V23", "48 55 13 39 32 32 33 33 37 32 30 33 36 38 35 34 37 37 35 38 30 38",
         "H\"9223372036854775808\""},
        {"V24", "48 55 0a 2d 31 2e 39 33 45 2b 31 39 30", "H\"-1.93E+190\""},
        {"V25", "48 55 02 2d 30", "H\"-0\""},
        {"V25b", "48 55 01 30", "H\"0\""},
        {"V25c", "48 55 06 31 2e 35 65 2d 33", "H\"1.5e-3\""},
        {"V26", "43 61", "C97"},
        {"V27", "43 00", "C0"},
        {"V28", "43 7f", "C127"},
        {"V29", "53 55 00", "S\"\""},
        {"V30", "53 69 00", "S\"\""},
        {"V31", "53 69 05 68 65 6c 6c 6f", "S\"hello\""},
        {"V32", "53 69 0c d0 bf d1 80 d0 b8 d0 b2 d0 b5 d1 82", "S" + quote(privet)},
        {"V33", "53 4c 00 00 00 00 00 00 00 01 41", "S\"A\""},
        {"V34", "53 55 01 00", "S\"\\x00\""},
        {"V35", "53 49 00 02 68 69", "S\"hi\""},
        {"V36", "53 6c 00 00 00 02 68 69", "S\"hi\""},
        {"V37", "53 55 04 f0 9f 98 80", "S\"\\xf0\\x9f\\x98\\x80\""},
        // Containers.
        {"V40", "5b 5d", "[ ]"},
        {"V41", "7b 7d", "{ }"},
        {"V42", "5b 23 55 00", "[#0 ]"},
        {"V43", "7b 23 55 00", "{#0 }"},
        {"V44", "5b 24 55 23 55 00", "[$U#0 ]"},
        {"V45", "5b 55 01 55 02 5d", "[ U1 U2 ]"},
        {"V46", "5b 23 55 02 55 01 55 02", "[#2 U1 U2 ]"},
        {"V47", "5b 24 55 23 55 02 01 02", "[$U#2 U1 U2 ]"},
        {"V48", "5b 24 69 23 69 02 01 02", "[$i#2 i1 i2 ]"},
        {"V49", "5b 24 49 23 69 02 01 00 ff 00", "[$I#2 I256 I-256 ]"},
        {"V50", "5b 24 64 23 55 02 3f 80 00 00 40 00 00 00", "[$d#2 d3f800000 d40000000 ]"},
        {"V51", "5b 24 46 23 55 03", "[$F#3 F F F ]"},
        {"V52", "5b 24 54 23 55 02", "[$T#2 T T ]"},
        {"V53", "5b 24 5a 23 55 02", "[$Z#2 Z Z ]"},
        {"V54", "5b 24 46 23 49 02 00", "[$F#512 " + repeat("F", 512) + " ]"},
        {"V55", "7b 24 5a 23 55 02 55 01 61 55 01 62", "{$Z#2 K\"a\" Z K\"b\" Z }"},
        {"V56", "7b 24 55 23 55 02 55 01 61 01 55 01 62 02", "{$U#2 K\"a\" U1 K\"b\" U2 }"},
        {"V57",
         "7b 24 49 23 69 02 69 05 66 69 72 73 74 01 00 69 06 73 65 63 6f 6e 64 ff 00",
         "{$I#2 K\"first\" I256 K\"second\" I-256 }"},
        {"V58", "5b 24 53 23 55 02 55 01 61 55 00", "[$S#2 S\"a\" S\"\" ]"},
        {"V59", "5b 24 43 23 55 02 61 62", "[$C#2 C97 C98 ]"},
        {"V60", "5b 24 48 23 55 01 55 01 30", "[$H#1 H\"0\" ]"},
        {"V61", "5b 24 5b 23 55 02 23 55 01 55 05 5d", "[$[#2 [#1 U5 ] [ ] ]"},
        {"V62", "5b 24 5b 23 55 01 24 55 23 55 02 01 02", "[$[#1 [$U#2 U1 U2 ] ]"},
        {"V63", "5b 24 7b 23 55 01 55 01 61 54 7d", "[${#1 { K\"a\" T } ]"},
        {"V64", "7b 55 01 61 55 01 7d", "{ K\"a\" U1 }"},
        {"V65", "7b 69 01 61 69 01 7d", "{ K\"a\" i1 }"},
        {"V66", "7b 23 55 01 55 01 61 54", "{#1 K\"a\" T }"},
        {"V67", "7b 55 00 5a 7d", "{ K\"\" Z }"},
        {"V68", "7b 23 55 01 55 02 6f 63 5b 23 55 04 55 00 55 01 55 02 55 03",
         "{#1 K\"oc\" [#4 U0 U1 U2 U3 ] }"},
        {"V69", "7b 55 02 6f 63 5b 55 00 5d 7d", "{ K\"oc\" [ U0 ] }"},
        {"V70", "5b 5b 24 5a 23 55 01 5a 5d", "[ [$Z#1 Z ] Z ]"},
        // Every remaining optimized type and every integer marker as a length or count.
        {"V71", "5b 24 6c 23 55 01 00 00 00 05", "[$l#1 l5 ]"},
        {"V72", "5b 24 4c 23 55 01 00 00 00 00 00 00 00 05", "[$L#1 L5 ]"},
        {"V73", "5b 24 44 23 55 01 3f f0 00 00 00 00 00 00", "[$D#1 D3ff0000000000000 ]"},
        {"V74", "7b 24 53 23 55 01 55 01 61 55 01 62", "{$S#1 K\"a\" S\"b\" }"},
        {"V75", "7b 24 5b 23 55 01 55 01 61 5d", "{$[#1 K\"a\" [ ] }"},
        {"V76", "7b 24 54 23 55 01 55 01 61", "{$T#1 K\"a\" T }"},
        {"V77", "7b 24 48 23 55 01 55 01 61 55 02 2d 31", "{$H#1 K\"a\" H\"-1\" }"},
        {"V78", "7b 24 7b 23 55 01 55 01 61 23 55 00", "{${#1 K\"a\" {#0 } }"},
        {"V79", "7b 49 00 01 61 5a 7d", "{ K\"a\" Z }"},
        {"V80", "7b 6c 00 00 00 01 61 5a 7d", "{ K\"a\" Z }"},
        {"V81", "7b 4c 00 00 00 00 00 00 00 01 61 5a 7d", "{ K\"a\" Z }"},
        {"V82", "5b 23 69 01 5a", "[#1 Z ]"},
        {"V83", "5b 23 49 00 01 5a", "[#1 Z ]"},
        {"V84", "5b 23 6c 00 00 00 01 5a", "[#1 Z ]"},
        {"V85", "5b 23 4c 00 00 00 00 00 00 00 01 5a", "[#1 Z ]"},
        {"V86", "5b 24 5b 23 55 01 5d", "[$[#1 [ ] ]"},
        {"V87", "5b 24 43 23 55 01 4e", "[$C#1 C78 ]"},
        {"V88", "7b 24 5a 23 55 00", "{$Z#0 }"},
        {"V89", "5b 5a 54 46 69 01 55 02 49 00 03 6c 00 00 00 04 4c 00 00 00 00 00 00 00 05 "
                "64 3f 80 00 00 44 3f f0 00 00 00 00 00 00 48 55 01 37 43 38 53 55 01 39 5b 5d "
                "7b 7d 5d",
         "[ Z T F i1 U2 I3 l4 L5 d3f800000 D3ff0000000000000 H\"7\" C56 S\"9\" [ ] { } ]"},
        // No-op placement (spec-ubjson section 7), and no-op bytes inside payloads.
        {"N01", "5b 4e 55 01 4e 4e 55 02 4e 5d", "[ U1 U2 ]"},
        {"N02", "7b 4e 55 01 61 54 4e 7d", "{ K\"a\" T }"},
        {"N03", "7b 55 01 61 4e 54 7d", "{ K\"a\" T }"},
        {"N04", "4e 4e 5a", "Z"},
        {"N05", "5a 4e", "Z"},
        {"N06", "5b 23 55 02 4e 55 01 55 02", "[#2 U1 U2 ]"},
        {"N13", "7b 23 55 01 4e 55 01 61 4e 54", "{#1 K\"a\" T }"},
        {"N14", "5b 24 55 23 55 02 4e 4e", "[$U#2 U78 U78 ]"},
        {"N15", "53 55 01 4e", "S\"N\""},
        {"N16", "55 4e", "U78"},
        {"N17", "7b 55 01 4e 5a 7d", "{ K\"N\" Z }"},
    };
}

inline std::vector<invalid_case> invalid_cases() {
    std::string deep(65 * 3, ' ');
    for (std::size_t i = 0; i < 65; ++i)
        deep.replace(i * 3, 2, "5b");
    return {
        {"E01", "", errc::incomplete, 0},
        {"E02a", "41", errc::invalid_marker, 0},
        {"E02b", "42", errc::invalid_marker, 0},
        {"E02u", "75", errc::invalid_marker, 0},
        {"E02m", "6d", errc::invalid_marker, 0},
        {"E02M", "4d", errc::invalid_marker, 0},
        {"E02h", "68", errc::invalid_marker, 0},
        {"E02E", "45", errc::invalid_marker, 0},
        {"E02s", "73", errc::invalid_marker, 0},
        {"E02A", "61", errc::invalid_marker, 0},
        {"E02o", "6f", errc::invalid_marker, 0},
        {"E02O", "4f", errc::invalid_marker, 0},
        {"E03a", "5d", errc::unexpected_close, 0},
        {"E03b", "7d", errc::unexpected_close, 0},
        {"E03c", "24", errc::invalid_marker, 0},
        {"E03d", "23", errc::invalid_marker, 0},
        {"E04", "49 01", errc::incomplete, 2},
        {"E05", "4c 00 00", errc::incomplete, 3},
        {"E06", "64 3f 80", errc::incomplete, 3},
        {"E07", "53 55 05 68 65", errc::incomplete, 5},
        {"E08", "5b 55 01", errc::incomplete, 3},
        {"E09", "7b 55 01 61", errc::incomplete, 4},
        {"E10", "5b 23 55 03 55 01 55 02", errc::incomplete, 8},
        {"E11", "53 69 ff", errc::negative_length, 1},
        {"E12", "53 49 ff ff", errc::negative_length, 1},
        {"E13", "53 4c ff ff ff ff ff ff ff ff", errc::negative_length, 1},
        {"E14", "5b 23 69 ff", errc::negative_length, 2},
        {"E14b", "7b 69 ff", errc::negative_length, 1},
        {"E15", "53 64 3f 80 00 00", errc::invalid_length, 1},
        {"E16", "53 43 01 41", errc::invalid_length, 1},
        {"E17", "53 48 55 01 31 41", errc::invalid_length, 1},
        {"E18", "53 5a", errc::invalid_length, 1},
        {"E19", "53 55 01 ff", errc::invalid_utf8, 3},
        {"E20", "53 55 01 80", errc::invalid_utf8, 3},
        {"E21", "53 55 02 c0 80", errc::invalid_utf8, 3},
        {"E22", "53 55 03 ed a0 80", errc::invalid_utf8, 4},
        {"E23", "53 55 04 f4 90 80 80", errc::invalid_utf8, 4},
        {"E24", "53 55 01 c3", errc::invalid_utf8, 3},
        {"E24b", "53 55 03 41 e2 82", errc::invalid_utf8, 4},
        {"E25", "7b 55 01 ff 5a 7d", errc::invalid_utf8, 3},
        {"E26a", "43 80", errc::invalid_char, 1},
        {"E26b", "43 ff", errc::invalid_char, 1},
        {"E27", "5b 24 43 23 55 01 80", errc::invalid_char, 6},
        {"E28", "5b 24 55 55 01 5d", errc::missing_count, 3},
        {"E29", "7b 24 55 7d", errc::missing_count, 3},
        {"E30", "5b 23 55 01 24 55 01", errc::invalid_marker, 4},
        {"E31a", "5b 24 5d 23 55 00", errc::invalid_container_type, 2},
        {"E31b", "5b 24 7d 23 55 00", errc::invalid_container_type, 2},
        {"E31c", "5b 24 24 23 55 00", errc::invalid_container_type, 2},
        {"E31d", "5b 24 23 23 55 00", errc::invalid_container_type, 2},
        {"E31e", "5b 24 41 23 55 00", errc::invalid_container_type, 2},
        {"E32", "5b 23 55 01 55 01 5d", errc::trailing_data, 6},
        {"E33", "7b 55 01 61 5b 23 55 00 5d 7d", errc::unexpected_close, 8},
        {"E34", "5b 24 5a 23 55 01 5a", errc::trailing_data, 6},
        {"E35", "7b 53 55 01 61 54 7d", errc::key_expected, 1},
        {"E36", "7b 55 01 61 7d", errc::missing_value, 4},
        {"E37a", "5b 7d", errc::unexpected_close, 1},
        {"E37b", "7b 5d", errc::unexpected_close, 1},
        {"E38", "48 55 00", errc::invalid_number, 3},
        {"E39", "48 55 02 2b 31", errc::invalid_number, 3},
        {"E40", "48 55 02 30 31", errc::invalid_number, 4},
        {"E41", "48 55 02 31 2e", errc::invalid_number, 5},
        {"E42", "48 55 02 2e 35", errc::invalid_number, 3},
        {"E43", "48 55 0a 2d 31 2e 39 33 2b 45 31 39 30", errc::invalid_number, 8},
        {"E44", "48 55 03 4e 61 4e", errc::invalid_number, 3},
        {"E45", "48 55 08 49 6e 66 69 6e 69 74 79", errc::invalid_number, 3},
        {"E46", "48 55 03 20 31 20", errc::invalid_number, 3},
        {"E47", "48 55 02 31 ff", errc::invalid_number, 4},
        {"E47b", "48 55 02 31 65", errc::invalid_number, 5},
        {"E48", "5b 24 5a 23 4c 7f ff ff ff ff ff ff ff", errc::element_limit_exceeded, 4},
        {"E49", "53 4c 7f ff ff ff ff ff ff ff", errc::size_limit_exceeded, 1},
        {"E50", "5b 23 6c 7f ff ff ff", errc::element_limit_exceeded, 2},
        {"E51", "5b 24 4c 23 6c 00 10 00 00", errc::incomplete, 9},
        {"E52", "53 4c 00 00 00 01 00 00 00 00", errc::size_limit_exceeded, 1},
        {"E53", deep, errc::depth_limit_exceeded, 64},
        {"E54", "5a 5a", errc::trailing_data, 1},
        {"E55", "5b 23 5b 55 02", errc::invalid_length, 2},
        {"E56", "5b 24 55 23 55 01", errc::incomplete, 6},
        {"E57", "7b 23 55 01 55 01 61 5a 7d", errc::trailing_data, 8},
        {"E58", "7b 55 01 61 5d", errc::unexpected_close, 4},
        {"E59", "7b 23 55 01 7d", errc::unexpected_close, 4},
        {"E60", "5b 23 55 01 5d", errc::unexpected_close, 4},
        {"E61", "7b 55 01 61 24", errc::invalid_marker, 4},
        {"E62", "7b 5a", errc::key_expected, 1},
        // No-op rows that must fail.
        {"N07", "4e", errc::incomplete, 1},
        {"N08", "5b 24 4e 23 55 02", errc::invalid_container_type, 2},
        {"N09", "5b 24 4e 23 55 00", errc::invalid_container_type, 2},
        {"N10", "53 4e 00", errc::invalid_length, 1},
        {"N11", "5b 24 55 4e 23 55 01 05", errc::missing_count, 3},
        {"N12", "7b 24 55 23 55 01 4e 55 01 61 05", errc::key_expected, 6},
        {"N19", "5b 23 4e 55 01", errc::invalid_length, 2},
        {"N20", "4e 4e", errc::incomplete, 2},
    };
}

}  // namespace test

#endif  // WEBCPP_UBJSON_TEST_VECTORS_HPP
