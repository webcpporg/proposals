// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Two translation units share the alias, the specialization and the owner's templates.

#include "bencode_units.hpp"

#include <boost/core/lightweight_test.hpp>

namespace be = webcpp::data_formats::bencode;

int main() {
    app::file_entry const value{"demo", 42};
    boost::system::error_code ec;
    auto const here = be::serialize(value, ec);
    BOOST_TEST(!ec);
    BOOST_TEST_EQ(here, "d6:lengthi42e4:name4:demoe");
    BOOST_TEST_EQ(encode_in_second_unit(value), here);
    // The owner's spelling sees the specialization made through the alias.
    BOOST_TEST_EQ((::webcpp::bencode::adapters::field_name<&app::file_entry::size>), "length");
    // The owner's output cursor is reachable through the alias; the serializer
    // still finds application overloads by argument-dependent lookup.
    auto cursor = be::bencode_cursor(value);
    (void)cursor;
    app::file_entry back{};
    be::parse_into(back, here, ec);
    BOOST_TEST(!ec);
    BOOST_TEST(back == value);
    return boost::report_errors();
}
