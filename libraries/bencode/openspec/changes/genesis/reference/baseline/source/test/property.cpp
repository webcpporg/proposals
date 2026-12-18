// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <webcpp/bencode.hpp>

#include <array>
#include <random>
#include <string>
#include <string_view>

namespace bc = webcpp::bencode;

// This independent generator spells lengths and integers with the standard library.
// Each generated key is strictly greater than the previous unsigned octet.
namespace {
std::string fixture(std::mt19937& gen, unsigned depth) {
    std::string out;
    switch (gen() % (depth == 0 ? 2 : 4)) {
        case 0: return "i" + std::to_string(static_cast<std::int64_t>(gen()) - 2147483648LL) + "e";
        case 1: {
            std::string binary(gen() % 63, '\0');
            for (char& c : binary)
                c = static_cast<char>(gen() % 256);
            return std::to_string(binary.size()) + ":" + binary;
        }
        case 2: out = "l"; break;
        default: out = "d"; break;
    }
    auto count = gen() % 5;
    for (unsigned j = 0; j < count; ++j) {
        if (out.front() == 'd') {
            out += "1:";
            out += static_cast<char>(j * 75);
        }
        out += fixture(gen, depth - 1);
    }
    return out + "e";
}
}  // namespace

int main() {
    std::mt19937 gen(0xbed1);
    for (int iteration = 0; iteration < 512; ++iteration) {
        auto sample = fixture(gen, 5);
        auto input = bc::as_bytes(sample);
        auto dom = bc::parse(input);
        auto doc = bc::views::parse_view(input);
        BOOST_TEST(dom && doc);
        if (!dom || !doc)
            continue;
        auto encoded = bc::serialize(*dom);
        BOOST_TEST(encoded && bc::as_text(*encoded) == sample);
        if (!encoded)
            continue;
        auto again = bc::parse(*encoded);
        BOOST_TEST(again && *again == *dom);
        auto index_bytes = bc::serialize(doc->root());
        BOOST_TEST(index_bytes && *index_bytes == *encoded);

        bc::stream_parser parser;
        for (auto remaining = input; !remaining.empty();) {
            auto n = (std::min)(remaining.size(), std::size_t{1} + gen() % 11);
            BOOST_TEST(parser.write(remaining.first(n)));
            remaining = remaining.subspan(n);
        }
        BOOST_TEST(parser.finish());
        auto item = parser.release();
        BOOST_TEST(item && *item == *dom);

        bc::serializer writer;
        BOOST_TEST(writer.reset(*dom));
        std::array<std::byte, 13> scratch{};
        std::string collected;
        while (!writer.done()) {
            auto n = writer.read(bc::buffer(scratch).first(1 + gen() % scratch.size()));
            BOOST_TEST(n && *n > 0 && *n <= scratch.size());
            if (!n || !*n || *n > scratch.size())
                break;
            collected.append(bc::as_text(bc::bytes_view(scratch).first(*n)));
        }
        BOOST_TEST(collected == sample);
        auto cut = gen() % sample.size();
        BOOST_TEST(!bc::validate_canonical(input.first(cut)));
    }
    return boost::report_errors();
}
