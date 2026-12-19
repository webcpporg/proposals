// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// UBJSON through WebCPP Codecs: the same described record, sized exactly,
// encoded and decoded with the format-independent operations.

// tag::program[]
#include <webcpp/ubjson/codecs.hpp>

#include <boost/describe.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

struct attachment {
    std::string name;
    std::vector<std::byte> data;  // binary: written as [$U#n
    bool operator==(attachment const&) const = default;
};
BOOST_DESCRIBE_STRUCT(attachment, (), (name, data))

int main() {
    namespace ub = webcpp::ubjson;
    namespace codecs = webcpp::codecs;
    attachment const source{"logo", {std::byte{0x89}, std::byte{0x50}, std::byte{0x4e}}};
    auto const size = codecs::encoded_size(ub::format{}, source);
    auto const bytes = codecs::encode(ub::format{}, source);
    if (!bytes || bytes->size() != size)
        return 1;
    std::printf("%zu bytes:", bytes->size());
    for (auto b : *bytes)
        std::printf(" %02x", b);
    std::printf("\n");
    auto const restored = codecs::decode<attachment>(ub::format{}, *bytes);
    if (!restored || *restored != source)
        return 1;
    std::printf("restored %s with %zu bytes\n", restored->name.c_str(), restored->data.size());

    // Strict decoding: one root, then nothing but no-op bytes.
    auto extra = *bytes;
    extra.push_back('Z');
    auto const refused = codecs::decode<attachment>(ub::format{}, extra);
    std::printf("trailing byte: %s\n", refused.error().message().c_str());
}

// end::program[]
