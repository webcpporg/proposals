// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <memory_resource>
#include <string>
#include <string_view>
#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serialize.hpp>

namespace bc = webcpp::bencode;

namespace {
void streamed_binary() {
    using allocator = std::pmr::polymorphic_allocator<std::byte>;
    std::array<std::byte, 1536> storage{};
    std::pmr::monotonic_buffer_resource pool(storage.data(), storage.size(),
                                             std::pmr::null_memory_resource());
    bc::basic_stream_parser<allocator> reader({}, allocator(&pool));
    // A declaration and one byte must not reserve the entire announced length.
    BOOST_TEST(reader.write(bc::as_bytes("67108860:x")));
    auto truncated = reader.finish();
    BOOST_TEST(!truncated && truncated.error().code == bc::errc::incomplete_string);
    BOOST_TEST(!reader.release());
    reader.reset();

    // The arena fits one owned scalar, including its trailing binary zero.
    std::string payload(1024, '\0');
    for (std::size_t i = 0; i + 1 < payload.size(); ++i)
        payload[i] = static_cast<char>(i & 255);
    BOOST_TEST(reader.write(bc::as_bytes("1024:")));
    std::array<char, 17> part{};
    for (std::size_t at = 0; at < payload.size(); at += part.size()) {
        auto const n = payload.copy(part.data(), part.size(), at);
        auto next = reader.write(bc::as_bytes(std::string_view(part.data(), n)));
        part.fill('x');
        BOOST_TEST(next && next->consumed == n);
        if (!next)
            return;
    }
    BOOST_TEST(reader.finish());
    auto value = reader.release();
    reader.reset();
    BOOST_TEST(reader.write(bc::as_bytes("0:")));
    BOOST_TEST(reader.finish());
    auto empty = reader.release();
    BOOST_TEST(empty && empty->is_byte_string() && empty->if_byte_string()->empty());
    BOOST_TEST(value && value->is_byte_string());
    if (value && value->is_byte_string()) {
        BOOST_TEST(value->get_allocator().resource() == &pool);
        BOOST_TEST(bc::as_text(value->if_byte_string()->view()) == payload);
    }
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    reader.reset();
    BOOST_TEST(reader.write(bc::as_bytes("1024:")));
    auto exhausted = reader.write(bc::as_bytes(payload));
    BOOST_TEST(!exhausted && exhausted.error().code == bc::errc::allocation_failure);
    BOOST_TEST(!reader.release());
#endif
}

void scalar_lifetimes() {
    std::string binary(1024, '\0');
    for (std::size_t i = 0; i < binary.size(); ++i)
        binary[i] = static_cast<char>(i & 255);
    auto const payload = "1024:" + binary;

    // A single large scalar fits in a resource too small for two copies.
    std::array<std::byte, 1536> storage{};
    std::pmr::monotonic_buffer_resource resource(storage.data(), storage.size(),
                                                 std::pmr::null_memory_resource());
    using allocator = std::pmr::polymorphic_allocator<std::byte>;
    auto input = payload;
    auto owned = bc::parse(bc::as_bytes(input), {}, allocator(&resource));
    std::fill(input.begin(), input.end(), 'x');
    BOOST_TEST(owned && owned->is_byte_string());
    if (owned && owned->is_byte_string()) {
        BOOST_TEST(owned->get_allocator().resource() == &resource);
        BOOST_TEST(bc::as_text(owned->if_byte_string()->view()) == binary);
    }

    auto const wire = "li-123456789012345678901234567890e0:" + payload + "e";
    auto packet = wire + "i42e";
    bc::parse_options options;
    options.limits.max_document_size = wire.size();
    auto prefix = bc::parse_prefix(bc::as_bytes(packet), options);
    BOOST_TEST(prefix && prefix->consumed == wire.size());
    if (!prefix)
        return;
    BOOST_TEST(packet.substr(prefix->consumed) == "i42e");
    std::fill(packet.begin(), packet.end(), 'x');
    auto encoded = bc::serialize(prefix->value);
    BOOST_TEST(encoded && bc::as_text(*encoded) == wire);

    // The same scratch array is overwritten as soon as each write returns.
    bc::stream_parser reader(options);
    std::array<char, 17> chunk{};
    for (std::size_t at = 0; at < wire.size(); at += chunk.size()) {
        auto count = wire.copy(chunk.data(), chunk.size(), at);
        auto progress = reader.write(bc::as_bytes(std::string_view(chunk.data(), count)));
        chunk.fill('x');
        BOOST_TEST(progress && progress->consumed == count);
    }
    BOOST_TEST(reader.finish());
    auto streamed = reader.release();
    BOOST_TEST(streamed && *streamed == prefix->value);
}
}  // namespace

int main() {
    streamed_binary();
    scalar_lifetimes();
    auto input = bc::as_bytes("d1:ai-123e1:bld1:x0:eee");
    std::array<std::byte, 16384> storage{};
    std::pmr::monotonic_buffer_resource resource(storage.data(), storage.size(),
                                                 std::pmr::null_memory_resource());
    using allocator = std::pmr::polymorphic_allocator<std::byte>;
    auto document = bc::parse(input, {}, allocator(&resource));
    BOOST_TEST(document);
    if (document) {
        auto a = document->if_dictionary()->at("a");
        BOOST_TEST(a && a->get_allocator().resource() == &resource);
        BOOST_TEST(a && a->if_integer()->decimal() == "-123");
    }
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    auto exhausted = bc::parse(input, {}, allocator(std::pmr::null_memory_resource()));
    BOOST_TEST(!exhausted && exhausted.error().code == bc::errc::allocation_failure);
#endif
    bc::parse_options inspect;
    inspect.policy = bc::parsing_mode::inspect;
    BOOST_TEST(!bc::parse(bc::as_bytes("01:x"), inspect));
    std::string key(5000, 'k');
    auto message = "d5000:" + key + "0:e";
    auto stable = bc::parse(bc::as_bytes(message));
    BOOST_TEST(stable);
    std::array<bc::parser_frame, 3> frames{};
    std::array<std::byte, 5100> keys{};
    bc::stream_parser reader({}, {}, {frames, keys});
    BOOST_TEST(reader.write(bc::as_bytes(message)));
    BOOST_TEST(reader.finish());
    auto streamed = reader.release();
    BOOST_TEST(streamed && stable && *streamed == *stable);
    return boost::report_errors();
}
