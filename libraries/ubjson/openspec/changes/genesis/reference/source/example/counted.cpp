// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Counted and optimized UBJSON containers: written with the push encoder,
// read back with the cursor and the views. Binary data is the optimized
// uint8 array `[$U#n`; an optimized array of booleans has no payload at all.

// tag::program[]
#include <webcpp/ubjson.hpp>

#include <cstdint>
#include <cstdio>
#include <string>

namespace ub = webcpp::ubjson;

void print_hex(std::string const& bytes) {
    for (std::size_t i = 0; i < bytes.size(); ++i)
        std::printf("%s%02x", i ? " " : "  ", static_cast<unsigned char>(bytes[i]));
    std::printf("\n");
}

int main() {
    // tag::encode[]
    std::string out;
    ub::encoder<ub::append_sink<std::string>> e{ub::append_sink<std::string>(out)};
    std::byte const payload[] = {std::byte{1}, std::byte{2}};
    (void)e.begin_object({3, ub::marker::none});  // {#3: three pairs, no closing marker
    (void)e.key("bytes");
    (void)e.uint8_array(payload);  // [$U#2 01 02: the mission fixture
    (void)e.key("flags");
    (void)e.begin_array({4, ub::marker::boolean_true});  // [$T#4: four true values, no payload
    for (int i = 0; i < 4; ++i)
        (void)e.boolean(true);
    (void)e.end_array();
    (void)e.key("ids");
    (void)e.begin_array({2, ub::marker::int16});  // [$I#2: elements without markers
    (void)e.integer(std::int16_t{-300});
    (void)e.integer(std::int16_t{300});
    (void)e.end_array();
    (void)e.end_object();
    // end::encode[]
    std::printf("done %d, %zu bytes:\n", e.done(), out.size());
    print_hex(out);

    // Misuse is refused, never repaired: a second element of [#1.
    std::string spare;
    ub::encoder<ub::append_sink<std::string>> f{ub::append_sink<std::string>(spare)};
    (void)f.begin_array({1, ub::marker::none});
    (void)f.null();
    auto const refused = f.null();
    std::printf("extra element: %s, %zu bytes kept\n", refused.error().message().c_str(),
                spare.size());

    // tag::cursor[]
    boost::system::error_code ec;
    ub::cursor c(ub::as_bytes(out), ec);
    while (!c.done()) {
        auto const& ev = c.current();
        if (ev.kind == ub::event_kind::array_begin || ev.kind == ub::event_kind::object_begin)
            std::printf(
                "depth %u: %c with type %c, count %llu\n", ev.depth, static_cast<char>(ev.type),
                ev.element_type == ub::marker::none ? '-' : static_cast<char>(ev.element_type),
                static_cast<unsigned long long>(ev.length));
        c.next(ec);
    }
    // end::cursor[]

    // tag::views[]
    auto doc = ub::parse_view(ub::as_bytes(out));
    if (!doc)
        return 1;
    auto root = doc->root();
    auto bytes = root.at("bytes")->as_binary();
    auto flags = root.at("flags")->as_array();
    auto ids = root.at("ids")->as_array();
    std::printf("binary of %zu bytes, %zu flags, ids[1] = %d\n", bytes->size(), flags->size(),
                *ids->at(1)->as_integer<int>());
    std::printf("%zu index slots for %zu input bytes\n", doc->record_count(), out.size());
    // end::views[]

    // A count larger than the budget is refused when the header is read,
    // before any element: 2^31-1 nulls from 9 bytes.
    std::string const many("[$Z#l\x7f\xff\xff\xff", 9);
    auto const huge = ub::parse_view(ub::as_bytes(many));
    std::printf("huge count: %s at %zu\n", huge.error().code.message().c_str(),
                huge.error().offset);
}

// end::program[]
