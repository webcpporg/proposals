// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// An encoder used as a visitor: wire::encoder_visitor over one format's
// event writer, pumped by wire::drive from another format's cursor.
// MessagePack and CBOR forward into each other losslessly with exact bytes
// in both directions, in declaration and in deterministic order;
// MessagePack into BSON takes the smallest integer width (int32); a CBOR
// tag into MessagePack and a MessagePack boolean into Bencode are refused
// with unsupported_value, and nothing is written for the refused event.

#include "model.hpp"

#include <webcpp/data_formats/bencode.hpp>
#include <webcpp/data_formats/bson.hpp>
#include <webcpp/data_formats/cbor/adapters/wire.hpp>
#include <webcpp/data_formats/message_pack.hpp>

#include <webcpp/wire/bridge.hpp>
#include <webcpp/wire/cursor.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace be = webcpp::data_formats::bencode;
namespace bson = webcpp::data_formats::bson;
namespace cbor = webcpp::data_formats::cbor;
namespace mp = webcpp::data_formats::message_pack;
namespace wire = webcpp::wire;
using boost::system::error_code;
using conformance::bytes;
using conformance::hex;
using conformance::hex_of;

namespace {

// The manifest in MessagePack (general profile) and in CBOR (general
// profile): the same declaration order, so each is the other's exact image.
constexpr std::string_view message_pack_hex =
    "82 a5 66 69 6c 65 73 92"
    " 82 a4 6e 61 6d 65 a4 64 65 6d 6f a6 6c 65 6e 67 74 68 2a"
    " 82 a4 6e 61 6d 65 a1 78 a6 6c 65 6e 67 74 68 07"
    " a4 74 61 67 73 81 a1 6b a1 76";
constexpr std::string_view cbor_hex =
    "a2 65 66 69 6c 65 73 82"
    " a2 64 6e 61 6d 65 64 64 65 6d 6f 66 6c 65 6e 67 74 68 18 2a"
    " a2 64 6e 61 6d 65 61 78 66 6c 65 6e 67 74 68 07"
    " 64 74 61 67 73 a1 61 6b 61 76";

// The same pair in deterministic order: "tags" first in both formats.
constexpr std::string_view message_pack_sorted_hex =
    "82 a4 74 61 67 73 81 a1 6b a1 76 a5 66 69 6c 65 73 92"
    " 82 a4 6e 61 6d 65 a4 64 65 6d 6f a6 6c 65 6e 67 74 68 2a"
    " 82 a4 6e 61 6d 65 a1 78 a6 6c 65 6e 67 74 68 07";
constexpr std::string_view cbor_sorted_hex =
    "a2 64 74 61 67 73 a1 61 6b 61 76 65 66 69 6c 65 73 82"
    " a2 64 6e 61 6d 65 64 64 65 6d 6f 66 6c 65 6e 67 74 68 18 2a"
    " a2 64 6e 61 6d 65 61 78 66 6c 65 6e 67 74 68 07";

std::vector<std::uint8_t> u8(bytes const& in) {
    std::vector<std::uint8_t> out;
    for (auto const b : in) {
        out.push_back(std::to_integer<std::uint8_t>(b));
    }
    return out;
}

/** Forward a MessagePack document into a CBOR encoder of the general profile. */
bytes message_pack_to_cbor(bytes const& in, error_code& ec) {
    std::vector<std::uint8_t> storage(512);
    cbor::bytes_encoder encoder{cbor::span_sink(cbor::writable_bytes(storage))};
    cbor::adapters::event_writer<cbor::bytes_encoder> writer{encoder};
    wire::encoder_visitor<decltype(writer)> visitor{writer};
    mp::cursor events(mp::byte_view(in), ec);
    if (ec) {
        return {};
    }
    auto const status = wire::drive(events, visitor, ec);
    if (ec) {
        return {};
    }
    BOOST_TEST(status == wire::drive_status::completed);
    auto const size = encoder.finish();
    if (!size) {
        ec = size.error().code;
        return {};
    }
    storage.resize(*size);
    return conformance::to_bytes(storage);
}

/** Forward a CBOR document into a MessagePack encoder; the bytes written so far. */
bytes cbor_to_message_pack(bytes const& in, error_code& ec) {
    auto const input = u8(in);
    bytes out;
    mp::encoder encoder{mp::append_sink<bytes>(out)};
    mp::adapters::event_writer writer{encoder};
    wire::encoder_visitor<decltype(writer)> visitor{writer};
    cbor::adapters::wire_cursor events(cbor::bytes_view(input), ec);
    if (ec) {
        return out;
    }
    auto const status = wire::drive(events, visitor, ec);
    if (ec) {
        return out;
    }
    BOOST_TEST(status == wire::drive_status::completed);
    if (!encoder.finish()) {
        ec = encoder.error();
    }
    return out;
}

// Feed a split UTF-8 sequence and a binary string through both actual writers.
void fragments() {
    for (auto const kind : {wire::event_kind::text, wire::event_kind::bytes}) {
        auto const payload = hex("e2 82 ac");
        bytes output;
        mp::encoder packed{mp::append_sink<bytes>(output)};
        mp::adapters::event_writer writer{packed};
        std::vector<std::uint8_t> storage(16);
        cbor::bytes_encoder encoded{cbor::span_sink(cbor::writable_bytes(storage))};
        cbor::adapters::event_writer<cbor::bytes_encoder> other{encoded};
        error_code ec;
        auto part = wire::make_bytes(payload);
        part.kind = kind;
        for (std::size_t i = 0; i < payload.size(); ++i) {
            part.data = wire::byte_view(payload).subspan(i, 1);
            part.partial = i + 1 < payload.size();
            wire::forward(part, writer, ec);
            BOOST_TEST(!ec);
            wire::forward(part, other, ec);
            BOOST_TEST(!ec);
            if (ec) {
                return;
            }
        }
        BOOST_TEST(packed.finish());
        auto const size = encoded.finish();
        BOOST_TEST(size);
        if (size) {
            storage.resize(*size);
            BOOST_TEST_EQ(hex_of(conformance::to_bytes(storage)),
                          kind == wire::event_kind::text ? "63 e2 82 ac" : "43 e2 82 ac");
        }
        BOOST_TEST_EQ(hex_of(output),
                      kind == wire::event_kind::text ? "a3 e2 82 ac" : "c4 03 e2 82 ac");
    }
}

void invalid_fragments() {
    bytes output;
    mp::encoder encoder{mp::append_sink<bytes>(output)};
    mp::adapters::event_writer writer{encoder};
    error_code ec;
    auto first = wire::make_text("a");
    first.partial = true;
    first.count = 3;
    wire::forward(first, writer, ec);
    BOOST_TEST(!ec);
    auto const prefix = output;
    auto check = [&](wire::event const& e) {
        ec.clear();
        wire::forward(e, writer, ec);
        BOOST_TEST(ec == wire::errc::unsupported_value);
        BOOST_TEST(output == prefix);
    };
    auto bad = wire::make_text("b");
    check(bad);
    bad.count = 3;
    check(bad);
    bad.kind = wire::event_kind::bytes;
    bad.partial = true;
    check(bad);
    bad = wire::make_text("bcd");
    check(bad);
    bad = wire::make_text("bc");
    bad.count = 3;
    bad.partial = true;
    check(bad);
    bad.partial = false;
    ec.clear();
    wire::forward(bad, writer, ec);
    BOOST_TEST(!ec);
    BOOST_TEST(encoder.finish());
    BOOST_TEST_EQ(hex_of(output), "a3 61 62 63");
}

void lossless_pairs() {
    error_code ec;
    BOOST_TEST_EQ(hex_of(message_pack_to_cbor(hex(message_pack_hex), ec)), cbor_hex);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(hex_of(message_pack_to_cbor(hex(message_pack_sorted_hex), ec)), cbor_sorted_hex);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(hex_of(cbor_to_message_pack(hex(cbor_hex), ec)), message_pack_hex);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(hex_of(cbor_to_message_pack(hex(cbor_sorted_hex), ec)), message_pack_sorted_hex);
    BOOST_TEST(!ec);
}

void message_pack_to_bson() {
    // Without a BSON type byte on the event, the writer takes the smallest
    // width that holds the value: 42 becomes an int32 (type 0x10).
    auto const in = hex("82 a4 6e 61 6d 65 a4 64 65 6d 6f a6 6c 65 6e 67 74 68 2a");
    bytes out;
    bson::append_sink<bytes> sink(out);
    bson::encoder<bson::append_sink<bytes>> encoder(sink);
    bson::adapters::event_writer<bson::append_sink<bytes>> writer{encoder};
    wire::encoder_visitor<decltype(writer)> visitor{writer};
    error_code ec;
    mp::cursor events(mp::byte_view(in), ec);
    BOOST_TEST(!ec);
    BOOST_TEST(wire::drive(events, visitor, ec) == wire::drive_status::completed);
    BOOST_TEST(!ec);
    BOOST_TEST(encoder.done());
    BOOST_TEST_EQ(hex_of(out),
                  "20 00 00 00 02 6e 61 6d 65 00 05 00 00 00 64 65 6d 6f 00"
                  " 10 6c 65 6e 67 74 68 00 2a 00 00 00 00");
}

void refused_pairs() {
    // CBOR tag 1 (an epoch time) has no MessagePack form: the tag event is
    // refused and nothing is written for it.
    {
        error_code ec;
        auto const out = cbor_to_message_pack(hex("c1 1a 51 4b 67 b0"), ec);
        BOOST_TEST_EQ(ec, wire::make_error_code(wire::errc::unsupported_value));
        BOOST_TEST(out.empty());
    }
    // A non-preferred integer head must not silently change into a fixint.
    {
        error_code ec;
        BOOST_TEST(cbor_to_message_pack(hex("18 01"), ec).empty());
        BOOST_TEST(ec == wire::errc::unsupported_value);
    }
    // Bencode has no boolean: {"a": true} stops at the boolean, after the
    // dictionary and its key were accepted, and the root never completes.
    {
        auto const in = hex("81 a1 61 c3");
        std::array<std::byte, 64> storage{};
        be::span_sink sink(storage);
        be::encoder<be::span_sink> encoder(sink);
        be::adapters::event_writer<be::span_sink> writer(encoder);
        wire::encoder_visitor<decltype(writer)> visitor{writer};
        error_code ec;
        mp::cursor events(mp::byte_view(in), ec);
        BOOST_TEST(!ec);
        BOOST_TEST(wire::drive(events, visitor, ec) == wire::drive_status::failed);
        BOOST_TEST_EQ(ec, wire::make_error_code(wire::errc::unsupported_value));
        BOOST_TEST(!encoder.done());
        BOOST_TEST(!events.done());
    }
}

}  // namespace

int main() {
    fragments();
    invalid_fragments();
    lossless_pairs();
    message_pack_to_bson();
    refused_pairs();
    return boost::report_errors();
}
