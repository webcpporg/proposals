// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// compile_or_throw: the schema of a compile that succeeds, and the refusal of one that fails
// raised as a boost::system::system_error. validate_schema is off, so that the loader's shape
// check is what throws, whatever meta-schema checks come later.

#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/system/system_error.hpp>

namespace js = webcpp::json_schema;

int main() {
    const js::validator_for<js::draft2020_12> validator;
    const js::schema s = validator.compile_or_throw(boost::json::parse(R"({"type": "string"})"));
    BOOST_TEST(s.is_valid(boost::json::parse("\"a\"")));
    try {
        (void)validator.compile_or_throw(boost::json::parse(R"({"minLength": -1})"),
                                         {.validate_schema = false});
        BOOST_ERROR("compile_or_throw of a refused schema returned");
    } catch (const boost::system::system_error& e) {
        BOOST_TEST(e.code() == js::errc::invalid_keyword_value);
    }
    return boost::report_errors();
}
