// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Dependency isolation: this program includes UBJSON and Wire only and is
// built with the UBJSON target alone, so the include paths of the other
// formats and of Codecs are absent. A UBJSON or Wire header that reached
// another format would not compile here.

#include "model.hpp"

#include <webcpp/ubjson.hpp>
#include <webcpp/wire.hpp>

#if __has_include(<webcpp/bencode.hpp>) || __has_include(<webcpp/cbor.hpp>) || \
    __has_include(<webcpp/message_pack.hpp>) || __has_include(<webcpp/bson.hpp>) || \
    __has_include(<webcpp/csv.hpp>) || __has_include(<webcpp/codecs.hpp>)
#error "a format or Codecs is reachable without being linked"
#endif

#include <boost/core/lightweight_test.hpp>

int main() {
    namespace ub = webcpp::ubjson;
    boost::system::error_code ec;
    auto const out = ub::serialize(conformance::demo_entry(), ec);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(conformance::hex_of(out),
                  "7b 23 55 02 55 04 6e 61 6d 65 53 55 04 64 65 6d 6f"
                  " 55 06 6c 65 6e 67 74 68 55 2a");
    conformance::file_entry back{};
    ub::parse_into(back, ub::as_bytes(out), ec);
    BOOST_TEST(!ec);
    BOOST_TEST(back == conformance::demo_entry());
    return boost::report_errors();
}
