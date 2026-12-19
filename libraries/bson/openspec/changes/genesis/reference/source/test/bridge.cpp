// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The bridge: generic events from the BSON wire_cursor forwarded into the
// push encoder reproduce canonical input byte for byte, and every event BSON
// cannot hold exactly is refused with unsupported_value without writing.

#include "build.hpp"
#include "fixtures.hpp"
#include "support.hpp"

#include <webcpp/bson.hpp>

#include <boost/core/lightweight_test.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace bson = webcpp::bson;
namespace wire = webcpp::wire;
using namespace webcpp::test;
using bson::errc;

namespace {

using sink_type = bson::append_sink<bytes>;
using encoder_type = bson::encoder<sink_type>;
using writer_type = bson::adapters::event_writer<sink_type>;

/** Copy a document through generic events. */
bytes copy(bytes const& input, error_code& ec) {
    bytes out;
    sink_type sink(out);
    encoder_type e(sink);
    writer_type w{e};
    bson::adapters::encoder_visitor<writer_type> v{w};
    bson::wire_cursor in(input, ec);
    if (ec) {
        return out;
    }
    auto const status = wire::drive(in, v, ec);
    BOOST_TEST(ec || status == wire::drive_status::completed);
    if (!ec && !e.done()) {
        ec = errc::incomplete_document;
    }
    return out;
}

void lossless() {
    std::size_t copied = 0;
    for (auto const& input : valid_fixtures()) {
        error_code ec;
        auto const out = copy(input, ec);
        BOOST_TEST(!ec);
        BOOST_TEST_EQ(to_hex(out), to_hex(input));
        ++copied;
    }
    BOOST_TEST_EQ(copied, valid_fixtures().size());
    // Typed output copies exactly too.
    error_code ec;
    auto const typed =
        bson::serialize(std::map<std::string, std::int64_t>{{"a", 1}, {"b", -1}}, ec);
    BOOST_TEST(copy(typed, ec) == typed);
    BOOST_TEST(!ec);
    // Every native type, deprecated ones included, and nested code with scope.
    auto const natives = doc({
        elem(0x06, "u", {}),
        elem(0x07, "o", hex("0102030405060708090a0b0c")),
        elem(0x09, "t", le(static_cast<std::uint64_t>(-5), 8)),
        elem(0x0b, "r", cat({cstr("a.c"), cstr("imsux")})),
        elem(0x0c, "p", cat({str("db.c"), hex("0c0b0a090807060504030201")})),
        elem(0x0d, "j", str("x()")),
        elem(0x0e, "y", str("sym")),
        elem(0x0f, "w",
             code_with_scope("x", doc({
                                      elem(0x0f, "in", code_with_scope("", doc({}))),
                                      elem(0x04, "a", doc({elem(0x10, "0", i32(1))})),
                                  }))),
        elem(0x11, "T", le(0xfffffffe00000001ULL, 8)),
        elem(0x13, "D", hex("ffffffffffffffffffffffffffffff7e")),
        elem(0xff, "m", {}),
        elem(0x7f, "M", {}),
        elem(0x05, "v", binary(9, hex("2700"))),
        elem(0x05, "old", cat({i32(7), byte1(2), i32(3), hex("010203")})),
    });
    BOOST_TEST_EQ(to_hex(copy(natives, ec)), to_hex(natives));
    BOOST_TEST(!ec);
}

/** Forward one event after a prefix that places it as a value. */
error_code forward_value(wire::event const& e, bool through_wire = false) {
    bytes out;
    sink_type sink(out);
    encoder_type enc(sink);
    writer_type w{enc};
    error_code ec;
    BOOST_TEST(enc.begin_document().has_value());
    BOOST_TEST(enc.key("k").has_value());
    if (through_wire) {
        wire::forward(e, w, ec);
    } else {
        bson::adapters::forward(e, w, ec);
    }
    return ec;
}

wire::event native(std::int64_t type, bytes const& data) {
    static bytes storage;
    storage = data;
    wire::event e{};
    e.kind = wire::event_kind::native;
    e.subtype = type;
    e.data = storage;
    return e;
}

void lossy() {
    using wire::event_kind;
    // Integers beyond int64, in both directions.
    BOOST_TEST(forward_value(wire::make_unsigned((std::numeric_limits<std::uint64_t>::max)())) ==
               errc::unsupported_value);
    auto below = wire::make_integer(0);
    below.negative = true;
    below.argument = std::uint64_t{1} << 63U;
    BOOST_TEST(forward_value(below) == errc::unsupported_value);
    // An int32 type byte on a value that needs int64.
    auto big32 = wire::make_integer(static_cast<std::int64_t>(std::uint64_t{1} << 40U));
    big32.subtype = 0x10;
    BOOST_TEST(forward_value(big32) == errc::unsupported_value);
    // Floats of another width keep their width elsewhere: BSON has only 64 bits.
    wire::event half{};
    half.kind = event_kind::floating;
    half.width = 16;
    half.argument = 0x3c00;
    BOOST_TEST(forward_value(half) == errc::unsupported_value);
    half.width = 32;
    BOOST_TEST(forward_value(half) == errc::unsupported_value);
    // Tags, big decimals and fragments have no BSON form.
    wire::event tag{};
    tag.kind = event_kind::tag;
    tag.argument = 1;
    BOOST_TEST(forward_value(tag) == errc::unsupported_value);
    BOOST_TEST(forward_value(tag, true) == wire::errc::unsupported_value);
    wire::event big{};
    big.kind = event_kind::decimal;
    big.data = bson::as_bytes("18446744073709551616");
    BOOST_TEST(forward_value(big) == errc::unsupported_value);
    auto part = wire::make_text("ab");
    part.partial = true;
    BOOST_TEST(forward_value(part) == errc::unsupported_value);
    // Extension codes outside a binary subtype.
    for (std::int64_t code : {-1, 0, 256}) {
        wire::event ext{};
        ext.kind = event_kind::extension;
        ext.subtype = code;
        BOOST_TEST(forward_value(ext) == errc::unsupported_value);
    }
    // Native events: a foreign code, and malformed encodings of BSON codes.
    BOOST_TEST(forward_value(native(0x14, {})) == errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x07, hex("f4"))) == errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x09, hex("01020304"))) == errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x0b, cat({raw("abc"), byte1(0)}))) == errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x0b, cat({cstr("a"), cstr("i"), cstr("m")}))) ==
               errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x0d, cat({i32(5), raw("ab"), byte1(0)}))) ==
               errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x0c, str("db"))) == errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x0f, code_with_scope("x", hex("05000000 01")))) ==
               errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x0f, cat({i32(99), str("x"), doc({})}))) ==
               errc::unsupported_value);
    BOOST_TEST(forward_value(native(0x7f, hex("00"))) == errc::unsupported_value);
    // The encoder keeps its own checks: unsorted regex options are refused, not sorted.
    BOOST_TEST(forward_value(native(0x0b, cat({cstr("a"), cstr("mi")}))) ==
               errc::unsorted_regex_options);
    BOOST_TEST(forward_value(native(0x0d, str("\xff"))) == errc::invalid_utf8);
}

void placement() {
    bytes out;
    sink_type sink(out);
    encoder_type enc(sink);
    writer_type w{enc};
    error_code ec;
    // A BSON root is a document: text or an array at the root is refused by the encoder.
    bson::adapters::forward(wire::make_text("root"), w, ec);
    BOOST_TEST(ec == errc::root_not_document);
    enc.reset();
    ec.clear();
    wire::event open{};
    open.kind = wire::event_kind::begin_map;
    bson::adapters::forward(open, w, ec);
    BOOST_TEST(!ec);
    // Inside a document text alternates between keys and values.
    bson::adapters::forward(wire::make_text("k"), w, ec);
    bson::adapters::forward(wire::make_text("v"), w, ec);
    bson::adapters::forward(wire::make_text("n"), w, ec);
    bson::adapters::forward(wire::make_integer(7), w, ec);
    wire::event close{};
    close.kind = wire::event_kind::end_map;
    bson::adapters::forward(close, w, ec);
    BOOST_TEST(!ec);
    BOOST_TEST(enc.done());
    BOOST_TEST_EQ(to_hex(out), to_hex(doc({elem(0x02, "k", str("v")), elem(0x10, "n", i32(7))})));
}

void type_bytes() {
    // adapters::forward keeps int64 for a small value read from an int64.
    auto const input = doc({elem(0x12, "l", le(1, 8)), elem(0x10, "i", i32(1))});
    error_code ec;
    BOOST_TEST(copy(input, ec) == input);
    // wire::forward has no subtype to pass: the writer then takes the smallest
    // type that holds the value (documented gap of the generic bridge).
    bytes out;
    sink_type sink(out);
    encoder_type enc(sink);
    writer_type w{enc};
    wire::encoder_visitor<writer_type> generic{w};
    bson::wire_cursor in(input, ec);
    wire::drive(in, generic, ec);
    BOOST_TEST(!ec);
    BOOST_TEST(out == doc({elem(0x10, "l", i32(1)), elem(0x10, "i", i32(1))}));
    // Values beyond int32 still take int64 without a type byte.
    BOOST_TEST(forward_value(wire::make_integer(static_cast<std::int64_t>(std::uint64_t{1} << 40U)),
                             true) == error_code{});
}

}  // namespace

int main() {
    lossless();
    lossy();
    placement();
    type_bytes();
    return boost::report_errors();
}
