// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "model.hpp"

#include <webcpp/wire/cursor.hpp>
#include <webcpp/wire/input.hpp>

namespace odr {
report second_unit() {
    namespace be = webcpp::bencode;
    namespace wire = webcpp::wire;
    boost::system::error_code ec;
    report r;
    std::vector<piece> const pieces{{.hash = "a", .index = 1}, {.hash = "b", .index = 2}};
    r.pieces = be::serialize(pieces, ec);
    r.counter = be::serialize(counter{7}, ec);
    be::parse_into(r.parsed, r.pieces, ec);
    be::cursor native(be::as_bytes(r.pieces));
    be::adapters::wire_cursor events(native, ec);
    wire::typed_reader<std::vector<piece>, be::adapters::wire_binding> reader(r.read);
    wire::drive(events, reader, ec);
    if (ec) {
        r.read.clear();
    }
    r.override_address = &be::adapters::field_name<&piece::hash>;
    r.layout_address = wire::record_schema<piece, be::adapters::wire_binding>::declared.data();
    return r;
}
}  // namespace odr
