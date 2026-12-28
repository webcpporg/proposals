// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// base64 as RFC 4648, section 4, has it: its alphabet alone, padded, with nothing between.

#include <webcpp/json_schema/detail/content/base64.hpp>

#include "counting_resource.hpp"

#include <boost/core/lightweight_test.hpp>

#include <cstddef>
#include <memory_resource>
#include <string>
#include <string_view>

namespace js = webcpp::json_schema;

namespace {

constexpr std::string_view alphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

// The bytes of `text`, or "!" for what is not base64; the check and the decoder agree on which.
std::string decoded(std::string_view text) {
    webcpp::test::counting_resource memory;
    std::string bytes = "!";
    {
        const auto out = js::detail::base64_decode(text, memory);
        BOOST_TEST_EQ(js::detail::is_base64(text), out.has_value());
        if (out) {
            bytes = std::string(*out);
        }
    }
    BOOST_TEST_EQ(memory.live, 0U);
    return bytes;
}

// `bytes` in base64, by the text of the RFC: 24 bits at a time, the last group padded.
std::string encoded(std::string_view bytes) {
    std::string out;
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        const std::string_view group = bytes.substr(i, 3);
        unsigned long bits = 0;
        for (std::size_t j = 0; j < 3; ++j) {
            bits = (bits * 256) + (j < group.size() ? static_cast<unsigned char>(group[j]) : 0U);
        }
        std::string four;
        for (int j = 0; j < 4; ++j) {
            four.insert(four.begin(), alphabet[bits % 64]);
            bits /= 64;
        }
        four.replace(group.size() + 1, 3 - group.size(), 3 - group.size(), '=');
        out += four;
    }
    return out;
}

// The vectors of RFC 4648, section 10.
void the_test_vectors() {
    BOOST_TEST_EQ(decoded(""), "");
    BOOST_TEST_EQ(decoded("Zg=="), "f");
    BOOST_TEST_EQ(decoded("Zm8="), "fo");
    BOOST_TEST_EQ(decoded("Zm9v"), "foo");
    BOOST_TEST_EQ(decoded("Zm9vYg=="), "foob");
    BOOST_TEST_EQ(decoded("Zm9vYmE="), "fooba");
    BOOST_TEST_EQ(decoded("Zm9vYmFy"), "foobar");
    BOOST_TEST_EQ(decoded("+/+/"), "\xfb\xff\xbf");
}

// Every byte in every position of a group, whatever the padding.
void every_byte() {
    std::string bytes;
    for (int i = 0; i < 256; ++i) {
        bytes.push_back(static_cast<char>(i));
    }
    for (std::size_t from = 0; from < 3; ++from) {
        for (std::size_t dropped = 0; dropped < 3; ++dropped) {
            const std::string part = bytes.substr(from, bytes.size() - from - dropped);
            BOOST_TEST(decoded(encoded(part)) == part);
        }
    }
}

// A byte outside the alphabet is refused in any position, `=` too but at the end.
void every_other_byte() {
    for (int i = 0; i < 256; ++i) {
        const char c = static_cast<char>(i);
        const bool letter = alphabet.find(c) != std::string_view::npos;
        for (std::size_t at = 0; at < 8; ++at) {
            std::string text = "Zm9vYmFy";
            text[at] = c;
            const bool padding = c == '=' && at == 7;
            BOOST_TEST_EQ(js::detail::is_base64(text), letter || padding);
            BOOST_TEST_EQ(decoded(text) != "!", letter || padding);
        }
    }
}

void what_is_refused() {
    for (const std::string_view text : {
             "Zg",         // the padding is required
             "Zg=",        // and whole
             "Z",          // six bits are no byte
             "Z===",       // nor are they with padding
             "====",       // which stands for nothing alone
             "Zg==Zg==",   // and only at the end
             "Zg=v",       // of the last group
             "Zm9v====",   // once
             "Zm9v\n",     // no line break
             "Zm9v YmFy",  // no space
             " Zm9v",      // on either side
             "Zm9v-_8=",   // nor the alphabet of section 5
         }) {
        BOOST_TEST_EQ(decoded(text), "!");
    }
    // Bits that padding leaves over may be anything (section 3.5).
    BOOST_TEST_EQ(decoded("Zh=="), "f");
    BOOST_TEST_EQ(decoded("Zm9="), "fo");
}

}  // namespace

int main() {
    the_test_vectors();
    every_byte();
    every_other_byte();
    what_is_refused();
    return boost::report_errors();
}
