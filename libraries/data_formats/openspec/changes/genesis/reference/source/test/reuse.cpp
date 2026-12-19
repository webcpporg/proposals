// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/data_formats/bencode/codecs.hpp>
#include <webcpp/data_formats/bson/codecs.hpp>
#include <webcpp/data_formats/cbor/adapters/wire/codecs.hpp>
#include <webcpp/data_formats/csv/codecs.hpp>
#include <webcpp/data_formats/message_pack/codecs.hpp>
#include <webcpp/data_formats/ubjson/codecs.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/describe.hpp>

#include <cstdint>
#include <memory_resource>
#include <string>
#include <vector>

namespace {
namespace df = webcpp::data_formats;
namespace codecs = webcpp::codecs;

struct item {
    std::string name;
    std::int32_t count{};
    bool operator==(item const&) const = default;
};
BOOST_DESCRIBE_STRUCT(item, (), (name, count))

struct batch {
    std::pmr::vector<item> entries;
};
BOOST_DESCRIBE_STRUCT(batch, (), (entries))

template <class Format>
void check_nested(Format const& format) {
    batch source;
    source.entries.push_back(item{.name = std::string(96, 'a'), .count = 8});
    auto const bytes = codecs::encode(format, source);
    if (!BOOST_TEST(bytes.has_value())) {
        return;
    }
    std::pmr::monotonic_buffer_resource pool;
    batch destination{.entries = std::pmr::vector<item>(&pool)};
    destination.entries.reserve(8);
    destination.entries.resize(3);
    destination.entries.front().name.reserve(256);
    auto const* const records = destination.entries.data();
    auto const* const buffer = destination.entries.front().name.data();
    BOOST_TEST(codecs::decode_into(format, *bytes, destination).has_value());
    BOOST_TEST(destination.entries.get_allocator().resource() == &pool);
    BOOST_TEST(destination.entries.data() == records);
    if (BOOST_TEST(destination.entries == source.entries)) {
        BOOST_TEST(destination.entries.front().name.data() == buffer);
        BOOST_TEST(destination.entries.front().name.capacity() >= 256);
    }
    source.entries.clear();
    auto const empty = codecs::encode(format, source);
    if (BOOST_TEST(empty.has_value())) {
        BOOST_TEST(codecs::decode_into(format, *empty, destination).has_value());
        BOOST_TEST(destination.entries.empty());
        BOOST_TEST(destination.entries.capacity() >= 8);
    }
}

template <class Format>
void check(Format const& format) {
    item const source{.name = std::string(80, 'x'), .count = 42};
    auto const bytes = codecs::encode(format, source);
    if (!BOOST_TEST(bytes.has_value())) {
        return;
    }
    item destination{.name = "stale", .count = -1};
    destination.name.reserve(256);
    auto const* const storage = destination.name.data();
    BOOST_TEST(codecs::decode_into(format, *bytes, destination).has_value());
    BOOST_TEST(destination == source);
    BOOST_TEST(destination.name.data() == storage);

    auto empty = *bytes;
    empty.clear();
    auto const failed = codecs::decode_into(format, empty, destination);
    BOOST_TEST(!failed);
    BOOST_TEST(failed.error());
    BOOST_TEST(codecs::decode_into(format, *bytes, destination).has_value());
    BOOST_TEST(destination == source);
    BOOST_TEST(destination.name.data() == storage);
}
}  // namespace

int main() {
    check(df::bencode::format{});
    check(df::bson::format{});
    check(df::cbor::format{});
    check(df::csv::format{});
    check(df::message_pack::formats::message_pack);
    check(df::ubjson::format{});
    check_nested(df::message_pack::formats::message_pack);
    check_nested(df::bson::format{});
    check_nested(df::cbor::format{});
    check_nested(df::ubjson::format{});
    check_nested(df::bencode::format{});
    return boost::report_errors();
}
