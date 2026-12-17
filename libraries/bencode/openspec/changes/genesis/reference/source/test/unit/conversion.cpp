// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/conversion.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory_resource>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace bc = webcpp::bencode;

namespace {
struct position {
    std::int32_t x;
};

struct coordinates {
    std::int32_t origin;
};

struct same_length {
    bool operator()(std::string const& a, std::string const& b) const {
        return a.size() < b.size();
    }
};
}  // namespace

template <>
struct bc::value_traits<position> {
    static bc::result<bc::value> from(position p, coordinates c) {
        return bc::value_from(p.x - c.origin);
    }

    static bc::result<position> read(bc::value const& v, coordinates c) {
        auto n = bc::value_to<std::int32_t>(v);
        if (!n)
            return n.error();
        return position{*n + c.origin};
    }
};

namespace {
template <class T>
void round_trip(T const& input) {
    auto encoded = bc::value_from(input);
    BOOST_TEST(encoded.has_value());
    if (!encoded)
        return;
    auto decoded = bc::value_to<T>(*encoded);
    BOOST_TEST(decoded.has_value());
    if (decoded)
        BOOST_TEST(*decoded == input);
}

void scalars() {
    // Given types narrower than the exact integer, conversion either fits or fails.
    round_trip(std::int64_t{-42});
    round_trip(std::string("a\0b", 3));
    auto literal = bc::value_from("a\0b");
    BOOST_TEST(literal.has_value());
    if (literal) {
        auto borrowed = bc::value_to<std::string_view>(*literal);
        BOOST_TEST(borrowed && *borrowed == std::string_view("a\0b", 3));
        BOOST_TEST(!bc::value_to<std::int32_t>(*literal));
    }
    auto neg = bc::value_from(-1);
    BOOST_TEST(neg && !bc::value_to<std::uint64_t>(*neg));
    auto large = bc::value_from(65536);
    BOOST_TEST(large && !bc::value_to<std::uint16_t>(*large));
}

void octets() {
    // Contiguous octets map to a single string, preserving embedded zero bytes.
    std::array<std::byte, 3> data{std::byte{0x80}, std::byte{}, std::byte{0xff}};
    round_trip(data);
    round_trip(std::vector<std::byte>(data.begin(), data.end()));
    round_trip(std::array<std::uint8_t, 3>{0, 1, 255});
    auto v = bc::value_from(std::span(data));
    BOOST_TEST(v && v->is_byte_string());
    if (!v || !v->is_byte_string())
        return;
    auto view = bc::value_to<bc::bytes_view>(*v);
    BOOST_TEST(view && view->size() == 3 && view->data() == v->if_byte_string()->view().data());
    auto fixed = bc::value_to<std::span<std::byte const, 3>>(*v);
    BOOST_TEST(fixed && (*fixed)[2] == data[2]);
    BOOST_TEST(!(bc::value_to<std::array<std::byte, 2>>(*v)));
    BOOST_TEST(!(bc::value_to<std::span<std::byte const, 4>>(*v)));
}

void lists() {
    round_trip(std::vector<std::int32_t>{1, 2, 3});
    round_trip(std::array<std::int32_t, 3>{1, 2, 3});
    round_trip(std::tuple<std::int32_t, std::string>{9, "value"});
    round_trip(std::tuple<>{});
    round_trip(std::pair<std::string, std::vector<std::int32_t>>{"a", {4, 5}});
    auto pairs = bc::value_from(std::vector<std::pair<std::string, std::int32_t>>{{"k", 1}});
    BOOST_TEST(pairs && pairs->is_list());
    auto v = bc::value_from(std::array<std::int32_t, 2>{10, -1});
    BOOST_TEST(v && v->is_list());
    if (!v)
        return;
    BOOST_TEST(!(bc::value_to<std::tuple<std::int32_t>>(*v)));
    BOOST_TEST(!(bc::value_to<std::array<std::int32_t, 1>>(*v)));
    BOOST_TEST(!bc::value_to<std::vector<std::uint32_t>>(*v));
}

void maps() {
    // Wire ordering must not depend on the order or comparator of the C++ map.
    std::unordered_map<std::string, std::int32_t> unordered{{"b", 2}, {"a", 1}};
    round_trip(unordered);
    round_trip(std::map<std::string, std::int32_t, std::greater<>>{{"z", 1}, {"a", 2}});
    round_trip(std::map<std::array<std::byte, 2>, std::string>{
        {{std::byte{0xff}, std::byte{}}, "high"}, {{std::byte{}, std::byte{}}, "low"}});
    auto v = bc::value_from(unordered);
    BOOST_TEST(v && v->is_dictionary());
    if (!v || !v->is_dictionary())
        return;
    auto const& dict = *v->if_dictionary();
    BOOST_TEST(dict.size() == 2 && bc::as_text(dict.begin()->first.view()) == "a");
    using lossy_map = std::map<std::string, std::int32_t, same_length>;
    auto result = bc::value_to<lossy_map>(*v);
    BOOST_TEST(!result && result.error().code == bc::errc::duplicate_dictionary_key);
}

void custom() {
    auto v = bc::value_from(std::vector<position>{{42}}, coordinates{40});
    BOOST_TEST(v.has_value());
    if (!v)
        return;
    auto adjusted = bc::value_to<std::vector<std::int32_t>>(*v);
    BOOST_TEST(adjusted && adjusted->size() == 1 && adjusted->front() == 2);
    auto back = bc::value_to<std::vector<position>>(*v, coordinates{40});
    BOOST_TEST(back && back->size() == 1 && back->front().x == 42);
}

void storage() {
    std::array<std::byte, 8192> memory{};
    std::pmr::monotonic_buffer_resource pool(memory.data(), memory.size(),
                                             std::pmr::null_memory_resource());
    using alloc = std::pmr::polymorphic_allocator<std::byte>;
    std::vector<std::string> input{std::string(73, 'p')};
    auto v = bc::value_from(input, bc::basic_conversion_context<alloc>{alloc{&pool}});
    BOOST_TEST(v && v->get_allocator().resource() == &pool);
    if (!v)
        return;
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    auto exhausted = bc::value_from(
        input, bc::basic_conversion_context<alloc>{alloc{std::pmr::null_memory_resource()}});
    BOOST_TEST(!exhausted && exhausted.error().code == bc::errc::allocation_failure);
#endif
    auto back = bc::value_to<std::vector<std::string>>(*v);
    BOOST_TEST(back && *back == input);
}
}  // namespace

int main() {
    scalars();
    octets();
    lists();
    maps();
    custom();
    storage();
    return boost::report_errors();
}
