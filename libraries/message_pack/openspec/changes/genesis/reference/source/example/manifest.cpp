// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::program[]
#include <webcpp/message_pack/adapters.hpp>

#include <boost/describe.hpp>
#include <boost/system/error_code.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mp = webcpp::message_pack;

// tag::schema[]
namespace {

struct file_entry {
    std::string name;
    std::uint64_t size{};
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

struct manifest {
    std::vector<file_entry> files;
    std::unordered_map<std::string, std::string> tags;
};
BOOST_DESCRIBE_STRUCT(manifest, (), (files, tags))

}  // namespace

// Every format writes and matches "length" for this member.
template <>
inline constexpr std::string_view webcpp::wire::field_name<&file_entry::size> = "length";
// end::schema[]

namespace {

void print_hex(mp::byte_view bytes) {
    for (auto const b : bytes) {
        std::print("{:02x}", std::to_integer<unsigned>(b));
    }
    std::println("");
}

void print(manifest const& m) {
    for (auto const& f : m.files) {
        std::println("  {}: {} bytes", f.name, static_cast<unsigned long long>(f.size));
    }
    for (auto const& [k, v] : m.tags) {
        std::println("  tag {}={}", k, v);
    }
}

}  // namespace

int main() {
    manifest const original{.files = {{.name = "demo", .size = 42}}, .tags = {{"k", "v"}}};
    boost::system::error_code ec;

    // tag::serialize[]
    // Records are maps with str keys in declaration order.
    auto const bytes = mp::serialize(original, ec);
    if (ec) {
        return 1;
    }
    print_hex(bytes);
    // end::serialize[]

    // tag::parse_into[]
    // Straight into the destination: no index, closed records, checked integers.
    manifest parsed;
    mp::parse_into(parsed, mp::byte_view(bytes), ec);
    if (ec) {
        return 2;
    }
    std::println("parse_into:");
    print(parsed);
    // end::parse_into[]

    // tag::project[]
    // Or index once and project any value of the document.
    auto const document = mp::parse_view(bytes);
    if (!document) {
        return 3;
    }
    manifest projected;
    mp::adapters::project(document->root(), projected, ec);
    if (ec) {
        return 4;
    }
    std::println("project:");
    print(projected);
    // end::project[]

    // tag::serializer[]
    // The pull serializer fills caller buffers of any size, here 8 bytes.
    mp::serializer writer;
    writer.reset(&original);
    std::array<std::byte, 8> buffer{};
    std::size_t reads = 0;
    std::vector<std::byte> pulled;
    while (!writer.done()) {
        auto const chunk = writer.read(std::span<std::byte>(buffer), ec);
        if (ec) {
            return 5;
        }
        pulled.insert(pulled.end(), chunk.begin(), chunk.end());
        ++reads;
    }
    std::println("{} reads, same bytes: {}", reads, pulled == bytes ? "yes" : "no");
    // end::serializer[]

    // tag::errors[]
    // An unknown key is an error unless the mapping ignores it.
    std::vector<std::byte> extra(bytes);
    extra[0] = std::byte{0x83};
    for (auto c : std::string_view("\xa5owner\xa3"
                                   "ann")) {
        extra.push_back(static_cast<std::byte>(c));
    }
    mp::parse_into(parsed, mp::byte_view(extra), ec);
    std::println("closed record: {}", ec.message());
    mp::parse_into(parsed, mp::byte_view(extra), ec, mp::parse_options(),
                   {webcpp::wire::unknown_keys::ignore});
    std::println("ignoring unknown keys: {}", ec ? ec.message().c_str() : "ok");
    // end::errors[]

    // tag::opaque[]
    // A str holding bytes that are not UTF-8: refused, unless the text policy is opaque.
    std::vector<std::byte> const legacy{
        std::byte{0x91},
        std::byte{0xa2},
        std::byte{0xc3},
        std::byte{0x28},
    };
    std::vector<std::string> texts;
    mp::parse_into(texts, mp::byte_view(legacy), ec);
    std::println("utf8 policy: {}", ec.message());
    mp::parse_into<mp::text_policy::opaque>(texts, mp::byte_view(legacy), ec);
    if (ec || texts.size() != 1) {
        return 6;
    }
    std::println("opaque policy: {} bytes kept", texts[0].size());
    // end::opaque[]
    return 0;
}

// end::program[]
