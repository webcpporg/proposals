// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <webcpp/bencode/serialize.hpp>

#include <array>
#include <iterator>
#include <memory_resource>

namespace bc = webcpp::bencode;

namespace {
struct refusing_sink {
    std::size_t calls{};

    bc::result<void> write(bc::bytes_view) {
        if (++calls > 1) {
            return bc::fail(bc::errc::sink_error, 0, bc::stage::serialize);
        }
        return {};
    }
};

void test_wire(bc::value const& value, std::string_view expected) {
    auto const size = bc::serialized_size(value);
    BOOST_TEST(size && *size == expected.size());
    auto const encoded = bc::serialize(value);
    BOOST_TEST(encoded && bc::as_text(*encoded) == expected);
    std::array<std::byte, 1024> output{};
    std::pmr::monotonic_buffer_resource arena(output.data(), output.size(),
                                              std::pmr::null_memory_resource());
    auto const owned =
        bc::serialize_with_allocator(value, std::pmr::polymorphic_allocator<std::byte>(&arena));
    BOOST_TEST(owned && owned->get_allocator().resource() == &arena);
    BOOST_TEST(owned && bc::as_text(*owned) == expected);
    bc::bytes short_buffer(expected.size() - 1, std::byte{17});
    auto untouched = short_buffer;
    auto short_result = bc::serialize_into(value, short_buffer);
    BOOST_TEST(!short_result && short_result.error().code == bc::errc::insufficient_buffer);
    BOOST_TEST(short_buffer == untouched);
    bc::bytes exact(expected.size());
    auto const span_result = bc::serialize_into(value, exact);
    BOOST_TEST(span_result && *span_result == expected.size());
    BOOST_TEST_EQ(bc::as_text(exact), expected);
    bc::bytes iterative;
    auto advanced = bc::serialize(value, std::back_inserter(iterative));
    BOOST_TEST(advanced && advanced->written == expected.size());
    BOOST_TEST_EQ(bc::as_text(iterative), expected);
    auto pointers = bc::serialize(value, output.data());
    BOOST_TEST(pointers && pointers->out == output.data() + expected.size());

    bc::serialize_options options;
    options.limits.max_output_size = expected.size() - 1;
    auto limited = bc::serialize(value, options);
    BOOST_TEST(!limited && limited.error().code == bc::errc::output_limit_exceeded);

    bc::serializer writer;
    BOOST_TEST(!writer.read(output));
    for (std::size_t step = 1; step <= expected.size() + 1; ++step) {
        BOOST_TEST(writer.reset(value));
        BOOST_TEST(!writer.done());
        auto empty = writer.read({});
        BOOST_TEST(!empty && empty.error().code == bc::errc::insufficient_buffer);
        bc::bytes reconstructed;
        while (!writer.done()) {
            auto block = bc::buffer(output).first(step);
            auto n = writer.read(block);
            if (!BOOST_TEST(n && *n > 0 && *n <= step)) {
                break;
            }
            reconstructed.insert(reconstructed.end(), block.data(), block.data() + *n);
        }
        BOOST_TEST_EQ(bc::as_text(reconstructed), expected);
        auto end = writer.read({});
        BOOST_TEST(end && *end == 0);
    }
}
}  // namespace

int main() {
    test_wire(bc::value{}, "i0e");
    test_wire(bc::value(std::string_view{}), "0:");
    test_wire(bc::value(bc::list{}), "le");
    test_wire(bc::value(bc::dictionary{}), "de");

    bc::dictionary dict;
    bc::list values;
    BOOST_TEST(values.push_back(bc::value(-1)));
    auto big = bc::integer::from_decimal("18446744073709551616");
    if (!BOOST_TEST(big)) {
        return boost::report_errors();
    }
    BOOST_TEST(values.push_back(bc::value(*big)));
    BOOST_TEST(dict.insert(bc::byte_string("b"), bc::value(values)));
    BOOST_TEST(dict.insert(bc::byte_string("aa"), bc::value(std::string_view("123456789\0", 10))));
    auto const tree = bc::value(dict);
    using namespace std::string_view_literals;
    test_wire(tree,
              "d2:aa10:123456789\0"
              "1:bli-1ei18446744073709551616eee"sv);

    refusing_sink sink;
    auto result = bc::serialize_to(tree, sink);
    BOOST_TEST(!result && result.error().code == bc::errc::sink_error);
    BOOST_TEST(!result && result.error().total == 1);
    BOOST_TEST_EQ(sink.calls, 2u);

    bc::serialize_options options;
    options.limits.max_depth = 1;
    result = bc::serialized_size(tree, options);
    BOOST_TEST(!result && result.error().code == bc::errc::depth_limit_exceeded);
    options = {};
    options.limits.max_integer_digits = 19;
    result = bc::serialized_size(tree, options);
    BOOST_TEST(!result && result.error().code == bc::errc::digit_limit_exceeded);
    options = {};
    options.limits.max_tokens = 6;
    result = bc::serialized_size(tree, options);
    BOOST_TEST(!result && result.error().code == bc::errc::token_limit_exceeded);
    options.limits.max_tokens = 7;
    BOOST_TEST(bc::serialized_size(tree, options));
    bc::basic_serializer<bc::value, 1> shallow;
    BOOST_TEST(shallow.reset(tree));
    std::array<std::byte, 64> output{};
    auto stopped = shallow.read(output);
    BOOST_TEST(!stopped && stopped.error().code == bc::errc::workspace_exhausted);
    BOOST_TEST(!stopped && stopped.error().consumed == shallow.bytes_written());
    BOOST_TEST(!shallow.done());
    BOOST_TEST(!shallow.read(output));
    bc::value scalar;
    BOOST_TEST(shallow.reset(scalar));
    bc::count_sink rest;
    BOOST_TEST(shallow.read(bc::buffer(output).first(1)));
    BOOST_TEST(shallow.write_to(rest));
    BOOST_TEST_EQ(rest.bytes_written(), 2u);
    BOOST_TEST_EQ(shallow.bytes_written(), 3u);
    BOOST_TEST(shallow.done());

    bc::serializer sticky;
    BOOST_TEST(sticky.reset(tree));
    refusing_sink refusing;
    BOOST_TEST(!sticky.write_to(refusing));
    BOOST_TEST(!sticky.write_to(refusing));
    BOOST_TEST_EQ(refusing.calls, 2u);
    BOOST_TEST_EQ(sticky.bytes_written(), 1u);
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    auto refused = bc::serialize_with_allocator(
        tree, std::pmr::polymorphic_allocator<std::byte>(std::pmr::null_memory_resource()));
    BOOST_TEST(!refused && refused.error().code == bc::errc::allocation_failure);
#endif
    return boost::report_errors();
}
