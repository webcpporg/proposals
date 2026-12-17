// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <string_view>
#include <utility>
#include <webcpp/bencode/concepts.hpp>
#include <webcpp/bencode/options.hpp>
#include <webcpp/bencode/views.hpp>

namespace bc = webcpp::bencode;

static_assert(bc::limits{}.max_depth == 64);
static_assert(!std::convertible_to<bc::token_index, bc::byte_offset>);
static_assert(bc::stable_byte_range<bc::bytes&>);
static_assert(!bc::stable_byte_range<bc::bytes>);
static_assert(!bc::byte_input_range<std::vector<int>>);

namespace bv = bc::views;

template <class R>
concept selectable = requires(R&& input) { bv::find_view(std::forward<R>(input), "x"); };

static_assert(selectable<bc::bytes&>);
static_assert(selectable<bc::bytes_view>);
static_assert(!selectable<bc::bytes>);
static_assert(!selectable<std::string&>);
static_assert(bc::encoded_bytes_provider<bv::encoded_view>);

void select_field() {
    auto wire = bc::as_bytes("d1:ad1:xi1ee1:xli2ed1:xi3eee1:zi4ee");
    auto field = bv::find_view(wire, "x");
    BOOST_TEST(field);
    if (field) {
        auto span = field->encoded_bytes();
        BOOST_TEST(bc::as_text(span) == "li2ed1:xi3eee");
        auto range = field->source_range();
        BOOST_TEST(range.begin.value == 15);
        BOOST_TEST(range.end.value == 28);
        BOOST_TEST(span.data() == wire.data() + 15);
    }
    auto scalar = bv::find_view(wire, std::string_view{"z"});
    BOOST_TEST(scalar && bc::as_text(scalar->encoded_bytes()) == "i4e");
    auto raw = bc::as_bytes(
        "d0:0:1:a1:x3:a\0b2:\0\xff"
        "e");
    auto binary = bv::find_view(raw, "a\0b");
    BOOST_TEST(binary && bc::as_text(binary->encoded_bytes()) == std::string_view("2:\0\xff", 4));
    auto empty = bv::find_view(raw, bc::bytes_view{});
    BOOST_TEST(empty && bc::as_text(empty->encoded_bytes()) == "0:");
    auto dict = bv::find_view(wire, bc::as_bytes("a"));
    BOOST_TEST(dict && bc::as_text(dict->encoded_bytes()) == "d1:xi1ee");
    auto reject = [](bc::bytes_view input, bc::errc reason, bc::limits bounds = {}) {
        auto result = bv::find_view(input, "x", bounds);
        BOOST_TEST(!result && result.error().code == reason);
    };
    reject(bc::as_bytes("d1:ad1:xi1eee"), bc::errc::key_not_found);
    reject(bc::as_bytes("de"), bc::errc::key_not_found);
    reject(bc::as_bytes("ld1:xi1eee"), bc::errc::type_mismatch);
    reject(bc::as_bytes("i1e"), bc::errc::type_mismatch);
    reject(bc::as_bytes("d1:xi1e1:xi2ee"), bc::errc::duplicate_dictionary_key);
    reject(bc::as_bytes("d1:xi1e1:ai2ee"), bc::errc::unordered_dictionary_keys);
    reject(bc::as_bytes("d1:xi1e1:y03:abce"), bc::errc::non_canonical_encoding);
    reject(bc::as_bytes("d1:xi1e1:y"), bc::errc::incomplete_document);
    reject(bc::as_bytes("d1:xi1ee3:abc"), bc::errc::trailing_data);
    reject(bc::as_bytes("d1:xi1e1:yi2ee"), bc::errc::token_limit_exceeded, {.max_tokens = 3});
    std::array<bc::parser_frame, 1> slots{};
    auto limited = bv::find_view(wire, "x", {}, bc::parser_workspace{slots, {}});
    BOOST_TEST(!limited && limited.error().code == bc::errc::workspace_exhausted);
}

int main() {
    select_field();
    bc::result<int> r = bc::fail(bc::errc::invalid_integer, 7);
    BOOST_TEST(!r);
    BOOST_TEST_EQ(r.error().offset.value, 7u);
    boost::system::error_code ec = r.error().code;
    BOOST_TEST_EQ(ec.message(), "invalid_integer");
    BOOST_TEST_EQ(std::string(ec.category().name()), "webcpp.bencode");
    BOOST_TEST(bc::byte_less{}(bc::as_bytes("\x7f"), bc::as_bytes("\x80")));
    BOOST_TEST(bc::byte_less{}(bc::as_bytes("a"), bc::as_bytes("aa")));
    BOOST_TEST(bc::as_bytes("a\0b").size() == 3);
    const std::string text("a\0b", 3);
    BOOST_TEST(bc::as_text(bc::as_bytes(text)) == text);
    return boost::report_errors();
}
