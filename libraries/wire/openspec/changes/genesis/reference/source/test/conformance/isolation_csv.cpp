// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Dependency isolation: this program includes CSV and Wire only and is
// built with the CSV target alone, so the include paths of the other
// formats and of Codecs are absent. A CSV or Wire header that reached
// another format would not compile here.

#include "model.hpp"

#include <webcpp/csv.hpp>
#include <webcpp/wire.hpp>

#if __has_include(<webcpp/bencode.hpp>) || __has_include(<webcpp/cbor.hpp>) || \
    __has_include(<webcpp/message_pack.hpp>) || __has_include(<webcpp/bson.hpp>) || \
    __has_include(<webcpp/ubjson.hpp>) || __has_include(<webcpp/codecs.hpp>)
#error "a format or Codecs is reachable without being linked"
#endif

#include <boost/core/lightweight_test.hpp>

int main() {
    namespace csv = webcpp::csv;
    boost::system::error_code ec;
    auto const out = csv::serialize(conformance::demo_entry(), ec);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(out, "name,length\r\ndemo,42\r\n");
    conformance::file_entry back{};
    csv::parse_into(back, out, ec);
    BOOST_TEST(!ec);
    BOOST_TEST(back == conformance::demo_entry());
    return boost::report_errors();
}
