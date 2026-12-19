// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Dependency isolation: this program includes CBOR and Wire only and is
// built with the CBOR target alone, so the include paths of the other
// formats and of Codecs are absent. A CBOR or Wire header that reached
// another format would not compile here.

#include "model.hpp"

#include <webcpp/cbor/adapters/wire.hpp>
#include <webcpp/cbor/views/item.hpp>
#include <webcpp/wire.hpp>

#if __has_include(<webcpp/bencode.hpp>) || __has_include(<webcpp/message_pack.hpp>) || \
    __has_include(<webcpp/bson.hpp>) || __has_include(<webcpp/ubjson.hpp>) || \
    __has_include(<webcpp/csv.hpp>) || __has_include(<webcpp/codecs.hpp>)
#error "a format or Codecs is reachable without being linked"
#endif

#include <boost/core/lightweight_test.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

int main() {
    namespace cbor = webcpp::cbor;
    auto const entry = conformance::demo_entry();
    cbor::adapters::serializer sr;
    sr.reset(&entry);
    boost::system::error_code ec;
    std::size_t reads{};
    auto const out = conformance::one_byte_reads(sr, ec, reads);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(conformance::hex_of(out),
                  "a2 64 6e 61 6d 65 64 64 65 6d 6f 66 6c 65 6e 67 74 68 18 2a");
    std::vector<std::uint8_t> input;
    for (auto const b : out) {
        input.push_back(std::to_integer<std::uint8_t>(b));
    }
    auto doc = cbor::views::read(cbor::bytes_view(input));
    BOOST_TEST(doc.has_value());
    conformance::file_entry back{};
    if (doc) {
        cbor::adapters::project(doc->root(), back, ec);
    }
    BOOST_TEST(!ec);
    BOOST_TEST(back == entry);
    return boost::report_errors();
}
