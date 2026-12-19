// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::program[]
#include <webcpp/bson.hpp>

#include <boost/describe.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <print>
#include <span>

namespace bson = webcpp::bson;

namespace {

struct answer {
    std::int32_t a{};
};
BOOST_DESCRIBE_STRUCT(answer, (), (a))

void show(char const* label, std::span<std::byte const> bytes) {
    std::print("{}", label);
    for (auto const b : bytes) {
        std::print(" {:02x}", static_cast<unsigned>(b));
    }
    std::println("");
}

}  // namespace

int main() {
    // Write {"a": int32(42)} into caller storage with the push encoder.
    std::array<std::byte, 64> storage{};
    bson::span_sink sink(storage);
    bson::encoder<bson::span_sink> out(sink);
    if (!out.begin_document() || !out.key("a") || !out.int32(42) || !out.end_document()) {
        return 1;
    }
    show("encoded:", sink.written());

    // Index it without copying and read the value back.
    auto doc = bson::parse_view(sink.written());
    if (!doc) {
        return 2;
    }
    auto a = doc->root().at("a");
    std::println("a is int32: {:d}, value {}, at offset {}", a && a->is(bson::element_type::int32),
                 *a->as_int32(), a->offset());

    // The same bytes from a described record, and back into one.
    boost::system::error_code ec;
    auto bytes = bson::serialize(answer{42}, ec);
    show("serialized:", bytes);
    answer back{};
    bson::parse_into(back, bytes, ec);
    std::println("parse_into: {}, a = {}", ec ? ec.message() : "ok", back.a);

    // A declared length that does not match is reported with its offset.
    auto broken = bytes;
    broken[0] = std::byte{0x0d};
    auto const failed = bson::parse_view(broken);
    std::println("length 13: {} at offset {}", failed.error().code.message(),
                 failed.error().offset);
}

// end::program[]
