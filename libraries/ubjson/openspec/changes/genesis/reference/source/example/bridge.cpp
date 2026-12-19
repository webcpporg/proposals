// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Forward the generic events of a cursor into an encoder: a canonical input
// is reproduced byte for byte, a non-canonical one keeps its values in the
// canonical encoding, and an event UBJSON cannot represent is refused.

// tag::program[]
#include <webcpp/ubjson.hpp>

#include <webcpp/wire/bridge.hpp>
#include <webcpp/wire/cursor.hpp>

#include <cstdio>
#include <string>
#include <string_view>

namespace ub = webcpp::ubjson;
namespace wire = webcpp::wire;
using code = boost::system::error_code;

void print_hex(char const* label, std::string_view bytes) {
    std::printf("%s:", label);
    for (unsigned char c : bytes)
        std::printf(" %02x", c);
    std::printf("\n");
}

// tag::forward[]
std::string transcode(std::string_view input, code& ec) {
    std::string out;
    ub::encoder<ub::append_sink<std::string>> encoder{ub::append_sink<std::string>(out)};
    ub::adapters::event_writer<decltype(encoder)> writer{encoder};
    wire::encoder_visitor<decltype(writer)> visitor{writer};
    ub::cursor cursor(ub::as_bytes(input), ec);
    if (!ec)
        wire::drive(cursor, visitor, ec);
    return out;
}

// end::forward[]

int main() {
    code ec;
    // A counted object with the smallest markers is canonical.
    static constexpr char canonical[] =
        "{#U\x01U\x01"
        "a[U\x02U\x07i\xff]";
    std::string_view const in(canonical, sizeof canonical - 1);
    print_hex("canonical in ", in);
    print_hex("canonical out", transcode(in, ec));
    std::printf("%s\n", ec ? ec.message().c_str() : "ok");

    // A no-op byte, an int64 holding 5 and an optimized array: same values,
    // canonical encoding.
    static constexpr char loose[] = "N[L\x00\x00\x00\x00\x00\x00\x00\x05[$U#U\x02\x01\x02]";
    std::string_view const other(loose, sizeof loose - 1);
    print_hex("loose in     ", other);
    print_hex("loose out    ", transcode(other, ec));
    std::printf("%s\n", ec ? ec.message().c_str() : "ok");

    // A tag (from CBOR, say) has no UBJSON representation.
    std::string out;
    ub::encoder<ub::append_sink<std::string>> encoder{ub::append_sink<std::string>(out)};
    ub::adapters::event_writer<decltype(encoder)> writer{encoder};
    wire::event tag{};
    tag.kind = wire::event_kind::tag;
    tag.argument = 1;
    wire::forward(tag, writer, ec);
    std::printf("tag: %s, %zu bytes written\n", ec.message().c_str(), out.size());
}

// end::program[]
