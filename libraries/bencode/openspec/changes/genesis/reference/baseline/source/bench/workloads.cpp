// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serialize.hpp>
#include <webcpp/bencode/views.hpp>

#include "cases.hpp"

namespace bc = webcpp::bencode;
namespace bv = bc::views;
using sample::observe;
using sample::require;

namespace {
bc::value feed(bc::bytes_view input, std::size_t limit) {
    bc::stream_parser parser;
    while (!input.empty()) {
        auto const fragment = input.first((std::min)(input.size(), limit));
        auto step = parser.write(fragment);
        require(step && step->consumed == fragment.size());
        input = input.subspan(step->consumed);
    }
    require(parser.finish().has_value());
    auto value = parser.release();
    require(value.has_value());
    return std::move(*value);
}

void fragments(sample::fixture const& f, bc::bytes_view input) {
    for (std::size_t size : {16, 64, 256, 1024, 4096, 16384, 65536}) {
        auto output = bc::serialize(feed(input, size));
        require(output && bc::as_text(*output) == f.input);
        f.measure("stream_" + std::to_string(size), [&] {
            auto root = feed(input, size);
            observe(root);
        });
    }
}

void lookup(sample::fixture const& f, bc::bytes_view input, std::string_view key) {
    auto doc = bv::parse_view(input);
    require(doc.has_value());
    auto ref = doc->root().at(key);
    auto field = bv::find_view(input, key);
    require(ref && field && ref->source_range() == field->source_range());
    auto const get_indexed = [&] {
        auto index = bv::parse_view(input);
        require(index.has_value());
        auto entry = index->root().at(key);
        require(entry.has_value());
        observe(entry->encoded_bytes());
    };
    auto const get_selected = [&] {
        auto entry = bv::find_view(input, key);
        require(entry.has_value());
        observe(entry->encoded_bytes());
    };
    f.measure("parse_view_at", get_indexed);
    f.measure("find_view", get_selected);
}
}  // namespace

int main() {
    sample::fixtures([](sample::fixture const& f) {
        auto const input = bc::as_bytes(f.input);
        if (f.name == "metadata")
            fragments(f, input);
        if (f.name == "datagram")
            lookup(f, input, "a");
        if (f.name == "metadata")
            lookup(f, input, "info");
        if (f.name == "keys256")
            lookup(f, input, "common__1255");
    });
}
