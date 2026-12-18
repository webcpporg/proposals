// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <string>
#include <string_view>
#include <webcpp/bencode.hpp>

namespace bc = webcpp::bencode;
using namespace std::literals;

namespace {
struct sample {
    std::string_view wire;
    bool valid;
};

constexpr sample vectors[]{{"i0e", true},
                           {"i42e", true},
                           {"i-42e", true},
                           {"0:", true},
                           {"5:hello", true},
                           {"le", true},
                           {"de", true},
                           {"li1ei2ei3ee", true},
                           {"d1:ai1e1:bi2ee", true},
                           {"i18446744073709551616e", true},
                           {"i-9223372036854775809e", true},
                           {"d4:infod4:name1:xee", true},
                           {"lll0:eee", true},
                           {"d0:de1:xlee", true},
                           {"3:a\0b"sv, true},
                           {"10:0123456789", true},
                           {"d1:\x80"
                            "i0e1:\xff"
                            "0:e",
                            true},
                           {"", false},
                           {"d", false},
                           {"l", false},
                           {"di1ei0ee", false},
                           {"d1:ae", false},
                           {"d1:ai1e1:ai2ee", false},
                           {"d1:bi1e1:ai2ee", false},
                           {"03:abc", false},
                           {"i-0e", false},
                           {"ie", false},
                           {"i03e", false},
                           {"i+42e", false},
                           {"i42", false},
                           {"i1ei2e", false},
                           {"1a", false},
                           {"4:abc", false},
                           {"18446744073709551616:", false},
                           {"-1:x", false},
                           {"i0eX", false}};

// Reproduce the bytes using only checked operations on borrowed nodes.
template <class Writer>
bool replay(bc::views::value_view v, Writer& out) {
    if (v.is_integer())
        return out.integer(v.get_integer()).has_value();
    if (v.is_byte_string())
        return out.bytes(v.payload_bytes()).has_value();
    if (v.is_array()) {
        if (!out.begin_array())
            return false;
        auto array = v.try_as_array();
        if (!array)
            return false;
        for (auto child : *array)
            if (!replay(child, out))
                return false;
        return out.end_array().has_value();
    }
    if (!out.begin_object())
        return false;
    auto object = v.try_as_object();
    if (!object)
        return false;
    for (auto [key, child] : *object)
        if (!out.key(key) || !replay(child, out))
            return false;
    return out.end_object().has_value();
}
}  // namespace

int main() {
    for (auto const& [wire, valid] : vectors) {
        auto input = bc::as_bytes(wire);
        auto doc = bc::views::parse_view(input);
        BOOST_TEST(doc.has_value() == valid);
        BOOST_TEST(bc::validate_canonical(input).has_value() == valid);
        if (!valid || !doc)
            continue;
        for (std::size_t i = 0; i < input.size(); ++i) {
            BOOST_TEST(!bc::validate_canonical(input.first(i)));
            BOOST_TEST(!bc::views::parse_view(input.first(i)));
        }
        std::array<std::byte, 128> storage{};
        bc::span_sink sink(storage);
        bc::encoder out(sink);
        BOOST_TEST(replay(doc->root(), out));
        BOOST_TEST(out.finish().has_value());
        BOOST_TEST(bc::as_text(bc::byte_view(storage).first(sink.bytes_written())) == wire);
    }
    return boost::report_errors();
}
