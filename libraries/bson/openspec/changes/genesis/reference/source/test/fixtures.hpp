// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Small fixtures shared by the streaming, cursor, view, differential and
// fuzz smoke tests: valid documents covering every type, and malformed ones
// with their expected error and offset.

#ifndef WEBCPP_BSON_TEST_FIXTURES_HPP
#define WEBCPP_BSON_TEST_FIXTURES_HPP

#include "build.hpp"
#include "support.hpp"

#include <webcpp/bson/error.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

namespace webcpp::test {

/** Valid documents, each small enough for exhaustive splitting. */
inline std::vector<bytes> valid_fixtures() {
    bytes const id = hex("56e1fc72e0c917e9c4714161");
    return {
        hex("0c 00 00 00 10 61 00 2a 00 00 00 00"),
        doc({}),
        doc({elem(0x01, "d", le(std::bit_cast<std::uint64_t>(-0.0), 8)),
             elem(0x02, "s", str(std::string_view("a\0\xc3\xa9\xe2\x98\x86\xf0\x9f\x98\x80", 12))),
             elem(0x12, "l", le(static_cast<std::uint64_t>(-1), 8))}),
        doc({elem(0x03, "o",
                  doc({elem(0x04, "a", doc({elem(0x0a, "0", {}), elem(0x08, "1", byte1(1))}))})),
             elem(0x10, "after", i32(7))}),
        doc({elem(0x05, "b", binary(0, hex("00ff00ff"))),
             elem(0x05, "o", hex("06000000 02 02000000 ffff")), elem(0x05, "e", binary(0x80, {}))}),
        doc({elem(0x06, "u", {}), elem(0x07, "i", id), elem(0x09, "t", le(1, 8)),
             elem(0x0a, "n", {}), elem(0x11, "T", le(0xffffffffffffffffULL, 8)),
             elem(0x13, "D", hex("0100000000000000000000000000407c")), elem(0xff, "m", {}),
             elem(0x7f, "M", {})}),
        doc({elem(0x0b, "r", cat({cstr("^ab\xc3\xa9"), cstr("ix")})),
             elem(0x0c, "p", cat({str("db.c"), id})), elem(0x0d, "j", str("f()")),
             elem(0x0e, "y", str("sym"))}),
        doc({elem(0x0f, "w",
                  code_with_scope("x+y", doc({elem(0x10, "x", i32(1)),
                                              elem(0x0f, "inner", code_with_scope("", doc({})))}))),
             elem(0x10, "z", i32(std::numeric_limits<std::int32_t>::min()))}),
        doc({elem(0x10, "dup", i32(1)), elem(0x10, "dup", i32(2)), elem(0x0a, "", {})}),
    };
}

/** A malformed input with its expected error and offset. */
struct broken {
    bytes input;
    bson::errc code;
    std::size_t offset;
};

/** Malformed inputs whose root length covers the input exactly or overruns it. */
inline std::vector<broken> broken_fixtures() {
    using bson::errc;
    return {
        {hex("ffffffff 10 6100 2a000000 00"), errc::negative_length, 0},
        {hex("04000000 10 6100 2a000000 00"), errc::document_too_short, 0},
        {hex("0d000000 10 6100 2a000000 00"), errc::document_overrun, 0},
        {hex("0d000000 10 6100 2a000000 00 00"), errc::unexpected_terminator, 11},
        {hex("0b000000 10 6100 2a000000"), errc::element_overrun, 7},
        {hex("0c000000 10 6100 2a000000 01"), errc::invalid_terminator, 11},
        {hex("0c000000 14 6100 2a000000 00"), errc::unknown_element_type, 4},
        {hex("0c000000 10 616161616161 00"), errc::unterminated_cstring, 5},
        {hex("14000000 03 6100 0d000000 10 6100 2a000000 00 00"), errc::document_overrun, 7},
        {hex("1000000002610004000000616263FF00"), errc::unterminated_string, 14},
        {hex("0E00000002610002000000E90000"), errc::invalid_utf8, 11},
        {hex("13000000057800060000000203000000FFFF00"), errc::invalid_old_binary_length, 12},
        {hex("090000000862000200"), errc::invalid_boolean, 7},
        {hex("280000000F6100000000000500000061626364001300000010780001000000107900010000000000"),
         errc::invalid_code_with_scope_length, 7},
        {hex("280000000F61001F0000000500000061626364001300000010780001000000107900010000000000"),
         errc::document_overrun, 20},
        {hex("100000000B61006162630069006D0000"), errc::unknown_element_type, 13},
        {hex("1A0000000C610002000000E90056E1FC72E0C917E9C471416100"), errc::invalid_utf8, 11},
        {hex("140000000461000B0000001030000A0000000000"), errc::element_overrun, 14},
        {hex("0d000000 04 6100 05000000 01 00"), errc::invalid_terminator, 11},
        {hex("08000000 0a ff00 00"), errc::invalid_utf8, 5},
    };
}

}  // namespace webcpp::test

#endif  // WEBCPP_BSON_TEST_FIXTURES_HPP
