// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::program[]
#include <webcpp/bson.hpp>

#include <boost/describe.hpp>

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bson = webcpp::bson;
namespace wire = webcpp::wire;

struct file_entry {
    std::string name;
    std::uint64_t size{};
    bool operator==(file_entry const&) const = default;
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

struct manifest {
    std::vector<file_entry> files;
    std::unordered_map<std::string, std::string> tags;
    bool operator==(manifest const&) const = default;
};
BOOST_DESCRIBE_STRUCT(manifest, (), (files, tags))

// Every format writes `size` as "length".
template <>
inline constexpr std::string_view webcpp::wire::field_name<&file_entry::size> = "length";

int main() {
    manifest const m{{{"a.bin", 1024}, {"b.bin", 7}}, {{"team", "qa"}, {"env", "dev"}}};

    // Sort map keys so the bytes do not depend on the hash table.
    boost::system::error_code ec;
    auto const bytes = bson::serialize(m, ec, {.maps = bson::map_order::bytewise});
    std::printf("serialized: %zu bytes, %s\n", bytes.size(), ec ? ec.message().c_str() : "ok");

    // Read it straight into a fresh value: no index, no intermediate document.
    manifest direct;
    bson::parse_into(direct, bytes, ec);
    std::printf("parse_into: %s, equal %d\n", ec ? ec.message().c_str() : "ok", direct == m);

    // Or navigate a view first and project only one part of it.
    auto doc = bson::parse_view(bytes);
    if (!doc)
        return 1;
    auto files = doc->root().at("files");
    std::vector<file_entry> listed;
    bson::adapters::project(*files, listed, ec);
    for (auto const& f : listed)
        std::printf("  %s: %llu bytes\n", f.name.c_str(), static_cast<unsigned long long>(f.size));
    for (auto [key, value] : *doc->root().at("tags")->as_document())
        std::printf("  tag %.*s=%.*s\n", static_cast<int>(key.size()), key.data(),
                    static_cast<int>(value.as_string()->size()), value.as_string()->data());

    // Records are closed: an unknown field is reported, unless ignored on purpose.
    file_entry entry;
    bson::adapters::project(*doc->root().at("files")->at(std::size_t{0}), entry, ec);
    std::printf("first entry: %s %s\n", ec ? ec.message().c_str() : "ok", entry.name.c_str());
    std::unordered_map<std::string, std::uint64_t> wrong;
    bson::parse_into(wrong, bytes, ec);
    std::printf("as a map of integers: %s\n", ec.message().c_str());
    std::vector<file_entry> unused;
    bson::adapters::project(doc->root(), unused, ec);
    std::printf("the root as a sequence: %s\n", ec.message().c_str());
    file_entry strict;
    bson::adapters::project(doc->root(), strict, ec);
    std::printf("the root as a file entry: %s\n", ec.message().c_str());
    bson::adapters::project(doc->root(), strict, ec, {.unknown = wire::unknown_keys::ignore});
    std::printf("ignoring unknown keys: %s\n", ec.message().c_str());
}

// end::program[]
