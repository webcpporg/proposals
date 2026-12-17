// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/serialize.hpp>
#include <webcpp/bencode/views.hpp>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <utility>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    using namespace std::string_view_literals;
    // A signed DNS answer for a documentation address. The DHT carries the
    // key and signature as raw bytes, and the timestamp as an integer.
    auto const public_key = bc::as_bytes(
        "\xed\xc3\x79\xc7\xa0\xf7\x85\x96\x73\xeb\x82\x51\x59\xb6\x00\x28"
        "\xa3\x07\x20\xc3\xca\x2e\x60\x19\x17\x4d\x23\x69\xeb\x64\xbd\x43"sv);
    auto const signature = bc::as_bytes(
        "\xd6\x02\x7e\x67\xa8\x95\xc9\xe0\xae\xd6\x90\x92\x18\x5e\x13\xe0"
        "\x78\xf5\xde\x87\x46\x43\x3e\x12\x2f\x50\x97\x40\x25\x85\x8e\x82"
        "\xbd\x2c\xaf\xaf\xee\x0e\xbc\xb0\x86\xb3\x79\x9c\x1b\xdc\x92\xca"
        "\xdf\xeb\x7b\x94\x2a\xae\x13\x30\xca\x5c\xfe\x23\xb0\x0d\x40\x0a"sv);
    auto const packet = bc::as_bytes(
        "\x00\x00\x84\x00\x00\x00\x00\x01\x00\x00\x00\x00\x34"
        "7zbzut7y66n3ch9mojeiupoyfntoqegd3ezgygezjwtsu45rzibo"
        "\x00\x00\x01\x00\x01\x00\x00\x01\x2c\x00\x04\xc0\x00\x02\x01"sv);
    constexpr std::int64_t timestamp = 1'700'000'000'000'000;

    bc::value const dns{bc::byte_string{packet}};
    auto size = bc::serialized_size(dns);
    if (public_key.size() != 32 || signature.size() != 64 || !size || *size > 1000) {
        return 1;
    }
    bc::dictionary fields;
    if (!fields.insert(bc::byte_string{"k"}, bc::value{bc::byte_string{public_key}}) ||
        !fields.insert(bc::byte_string{"seq"}, bc::value{timestamp}) ||
        !fields.insert(bc::byte_string{"sig"}, bc::value{bc::byte_string{signature}}) ||
        !fields.insert(bc::byte_string{"v"}, dns)) {
        return 1;
    }

    auto encoded = bc::serialize(bc::value{std::move(fields)});
    if (!encoded) {
        return 1;
    }
    auto index = bc::views::parse_view(*encoded);
    if (!index) {
        return 1;
    }
    auto v = index->root().at("v");
    if (!v || !std::ranges::equal(v->payload_bytes(), packet)) {
        return 1;
    }
    std::cout << "DNS packet " << packet.size() << " bytes, encoded v " << v->encoded_size()
              << " bytes, item fields " << encoded->size() << " bytes\n";
    return 0;
}

// end::program[]
