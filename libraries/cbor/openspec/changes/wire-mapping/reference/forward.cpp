// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/data_formats/cbor/adapters/wire.hpp>
#include <webcpp/data_formats/cbor/cursor.hpp>
#include <webcpp/wire/bridge.hpp>
#include <webcpp/wire/cursor.hpp>

#include <boost/system/error_code.hpp>

#include <array>
#include <cstdint>

namespace cbor = webcpp::data_formats::cbor;
namespace wire = webcpp::wire;

int main() {
    // Five, encoded with an extra argument byte. A native reader can inspect it.
    constexpr std::array<std::uint8_t, 2> input{0x18, 0x05};
    cbor::bytes_cursor native(input);
    auto const begin = native.next();
    if (!begin || !*begin || (**begin).type() != cbor::event_kind::document_begin) {
        return 1;
    }
    auto const number = native.next();
    if (!number || !*number || (**number).type() != cbor::event_kind::unsigned_integer) {
        return 2;
    }
    auto const location = (**number).location();
    if (!location.non_preferred || location.offset != 0 || location.item_offset != 0) {
        return 3;
    }

    // Re-encoding the value alone would silently replace the input with 0x05.
    boost::system::error_code ec;
    cbor::adapters::wire_cursor cursor(cbor::bytes_view(input), ec);
    if (ec || cursor.done() || !cursor.current().non_preferred) {
        return 4;
    }
    std::array<std::uint8_t, 2> buffer{};
    cbor::bytes_encoder encoder{cbor::span_sink(cbor::writable_bytes(buffer))};
    cbor::adapters::event_writer<cbor::bytes_encoder> writer{encoder};
    wire::encoder_visitor<decltype(writer)> visitor{writer};
    wire::drive(cursor, visitor, ec);
    return ec == wire::errc::unsupported_value && encoder.bytes_written() == 0 ? 0 : 5;
}
