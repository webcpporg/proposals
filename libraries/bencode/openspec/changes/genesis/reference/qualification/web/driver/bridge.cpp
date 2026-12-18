// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <emscripten/emscripten.h>
#include <boost/container/vector.hpp>
#include <webcpp/bencode/adapters.hpp>
#include <webcpp/bencode/views.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace be = webcpp::bencode;

struct record {
    std::string payload;
    std::uint64_t id;
};
BOOST_DESCRIBE_STRUCT(record, (), (payload, id))

namespace {
using batch = boost::container::vector<record>;
using code = boost::system::error_code;

// The browser owns the input allocation. Keep only the most recent result alive.
record single;
batch multiple;
std::string encoded;
std::string_view output;

unsigned token(record const& item) {
    return static_cast<unsigned>(item.id) ^ item.payload.size();
}

unsigned token(batch const& items) {
    return items.empty() ? 0 : token(items.back()) ^ items.size();
}

template <class T>
unsigned decode(T& saved, std::string_view input) {
    code ec;
    T fresh;
    be::parse_into(fresh, input, ec);
    if (ec)
        return 0;
    saved = std::move(fresh);
    return token(saved);
}

template <class T>
unsigned encode(T const& value) {
    code ec;
    encoded = be::serialize(value, ec);
    output = encoded;
    return ec ? 0 : output.size();
}

template <class T>
unsigned roundtrip(std::string_view input) {
    code ec;
    T value;
    be::parse_into(value, input, ec);
    return ec ? 0 : encode(value);
}

unsigned extract(std::string_view input, bool ping) {
    auto index = be::parse_view(be::as_bytes(input));
    if (!index)
        return 0;
    auto parent = index->root().at(ping ? "a" : "info");
    if (!parent)
        return 0;
    auto field = parent->at(ping ? "id" : "name");
    if (!field)
        return 0;
    auto bytes = field->try_as_byte_string();
    if (!bytes)
        return 0;
    // Borrow from the caller's input, which remains valid after the index dies.
    output = be::as_text(*bytes);
    return output.size();
}
}  // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE unsigned read_record(char const* buf, unsigned size, bool many) {
    return many ? decode(multiple, {buf, size}) : decode(single, {buf, size});
}

EMSCRIPTEN_KEEPALIVE unsigned write_record(bool many) {
    return many ? encode(multiple) : encode(single);
}

EMSCRIPTEN_KEEPALIVE unsigned transcode(char const* buf, unsigned size, bool many) {
    return many ? roundtrip<batch>({buf, size}) : roundtrip<record>({buf, size});
}

EMSCRIPTEN_KEEPALIVE unsigned read_field(char const* buf, unsigned size, bool ping) {
    return extract({buf, size}, ping);
}

EMSCRIPTEN_KEEPALIVE char const* output_data() {
    return output.data();
}
}
