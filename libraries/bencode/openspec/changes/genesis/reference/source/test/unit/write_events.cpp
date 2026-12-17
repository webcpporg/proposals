// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/encoder.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <limits>

namespace bc = webcpp::bencode;

int main() {
    // Verify observable wire bytes even when the caller reuses temporary key storage.
    std::array<std::byte, 96> buffer{};
    bc::span_sink target(buffer);
    bc::encoder out(target);
    BOOST_TEST(out.begin_dictionary());
    BOOST_TEST(out.key(""));
    BOOST_TEST(out.integer((std::numeric_limits<std::int64_t>::min)()));
    std::array<std::byte, 1> key{std::byte{0x7f}};
    BOOST_TEST(out.key(key));
    BOOST_TEST(out.begin_list());
    BOOST_TEST(out.bytes({}));
    BOOST_TEST(out.integer("18446744073709551616"));
    BOOST_TEST(out.end_list());
    key.front() = std::byte{0x80};
    BOOST_TEST(out.key(key));
    BOOST_TEST(out.begin_dictionary());
    BOOST_TEST(out.end_dictionary());
    BOOST_TEST(out.end_dictionary());
    BOOST_TEST(out.finish());
    auto const wire =
        std::string_view(reinterpret_cast<char const*>(buffer.data()), target.bytes_written());
    BOOST_TEST_EQ(out.bytes_written(), wire.size());
    BOOST_TEST_EQ(wire,
                  "d0:i-9223372036854775808e1:\x7f"
                  "l0:i18446744073709551616ee1:\x80"
                  "dee");
    BOOST_TEST(!out.integer(2));
    BOOST_TEST_EQ(out.bytes_written(), wire.size());

    for (auto bad : {"", "-", "00", "-0", "-01", "4e", "+1", " 2", "2 ", "0.0"}) {
        bc::count_sink sink;
        bc::encoder writer(sink);
        BOOST_TEST(!writer.integer(bad));
        BOOST_TEST(!writer.integer(0));
        BOOST_TEST(!writer.finish());
        BOOST_TEST_EQ(sink.bytes_written(), 0u);
    }
    for (auto bad : {"a", "b"}) {
        bc::count_sink sink;
        bc::encoder writer(sink);
        BOOST_TEST(writer.begin_dictionary());
        BOOST_TEST(writer.key("b"));
        BOOST_TEST(writer.integer(1));
        BOOST_TEST(!writer.key(bad));
        BOOST_TEST(!writer.finish());
        BOOST_TEST_EQ(sink.bytes_written(), 7u);
    }
    {
        bc::count_sink sink;
        bc::encoder writer(sink);
        BOOST_TEST(writer.begin_dictionary());
        BOOST_TEST(writer.key("x"));
        BOOST_TEST(!writer.end_dictionary());
        BOOST_TEST(!writer.finish());
    }
    {
        bc::count_sink sink;
        bc::encoder writer(sink);
        BOOST_TEST(writer.begin_dictionary());
        BOOST_TEST(!writer.integer(1));
    }
    {
        bc::count_sink sink;
        bc::encoder writer(sink);
        BOOST_TEST(writer.begin_list());
        BOOST_TEST(!writer.end_dictionary());
    }
    {
        bc::count_sink sink;
        bc::encoder writer(sink);
        BOOST_TEST(!writer.finish());
    }
    {
        bc::count_sink sink;
        bc::encoder writer(sink);
        BOOST_TEST(writer.begin_list());
        BOOST_TEST(!writer.finish());
    }
    {
        bc::count_sink sink;
        std::array<std::byte, 3> storage{};
        bc::encoder writer(sink, {}, bc::encoder_workspace{storage});
        BOOST_TEST(writer.begin_dictionary());
        BOOST_TEST(writer.key("a"));
        BOOST_TEST(writer.begin_dictionary());
        BOOST_TEST(writer.key("zz"));
        BOOST_TEST(writer.integer(1));
        BOOST_TEST(writer.end_dictionary());
        BOOST_TEST(writer.key("b"));
        BOOST_TEST(writer.integer(2));
        BOOST_TEST(writer.end_dictionary());
        BOOST_TEST(writer.finish());
    }
    {
        bc::count_sink sink;
        bc::encoder writer(sink, {}, bc::encoder_workspace{});
        BOOST_TEST(writer.begin_dictionary());
        auto overflow = writer.key("a");
        BOOST_TEST(!overflow && overflow.error().code == bc::errc::workspace_exhausted);
        BOOST_TEST_EQ(writer.bytes_written(), 1u);
    }
    {
        bc::span_sink sink(buffer);
        bc::encoder writer(sink);
        BOOST_TEST(writer.begin_dictionary());
        BOOST_TEST(writer.key("a\0b"));
        BOOST_TEST(writer.integer(2));
        BOOST_TEST(writer.end_dictionary());
        BOOST_TEST(writer.finish());
        BOOST_TEST_EQ(bc::as_text(bc::bytes_view(buffer).first(writer.bytes_written())),
                      std::string_view("d3:a\0bi2ee", 10));
    }
    {
        bc::count_sink sink;
        bc::encoder writer(sink);
        BOOST_TEST(!writer.integer("1\0x"));
    }
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    {
        bc::count_sink sink;
        bc::encoder writer(sink, {}, std::pmr::null_memory_resource());
        BOOST_TEST(writer.begin_dictionary());
        auto refused = writer.key("a");
        BOOST_TEST(!refused && refused.error().code == bc::errc::allocation_failure);
        BOOST_TEST_EQ(writer.bytes_written(), 1u);
    }
#endif
    return boost::report_errors();
}
