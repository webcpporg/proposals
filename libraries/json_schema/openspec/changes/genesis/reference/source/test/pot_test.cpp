// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The committed .pot catalogue is what tools/pot.hpp prints from the message table.

#include "../tools/pot.hpp"

#include "suite/runner.hpp"

#include <boost/core/lightweight_test.hpp>

#include <sstream>
#include <string>

int main() {
    std::ostringstream printed;
    webcpp::tools::write_pot(printed);
    const std::string committed = webcpp::test::suite::read_file(WEBCPP_TEST_JSON_SCHEMA_POT);
    BOOST_TEST(printed.str() == committed);  // regenerate: the make_pot program into i18n/
    BOOST_TEST(committed.find("msgctxt \"max_length\"\nmsgid \"Expected at most {expected} "
                              "characters but found {count}.\"\n") != std::string::npos);
    return boost::report_errors();
}
