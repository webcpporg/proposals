// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Dependency isolation: this program includes Bencode and Wire only and is
// built with the Bencode target alone, so the include paths of the other
// formats and of Codecs are absent. A Bencode or Wire header that reached
// another format would not compile here.

#include "model.hpp"

#include <webcpp/bencode.hpp>
#include <webcpp/wire.hpp>

#if __has_include(<webcpp/cbor.hpp>) || __has_include(<webcpp/message_pack.hpp>) || \
    __has_include(<webcpp/bson.hpp>) || __has_include(<webcpp/ubjson.hpp>) || \
    __has_include(<webcpp/csv.hpp>) || __has_include(<webcpp/codecs.hpp>)
#error "a format or Codecs is reachable without being linked"
#endif

#include <boost/core/lightweight_test.hpp>

int main() {
    boost::system::error_code ec;
    auto const out = webcpp::bencode::serialize(conformance::demo_entry(), ec);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(out, "d6:lengthi42e4:name4:demoe");
    conformance::file_entry back{};
    webcpp::bencode::parse_into(back, out, ec);
    BOOST_TEST(!ec);
    BOOST_TEST(back == conformance::demo_entry());
    return boost::report_errors();
}
