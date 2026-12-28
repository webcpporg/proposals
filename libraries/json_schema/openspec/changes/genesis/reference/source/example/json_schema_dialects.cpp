// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The dialect of a schema: chosen by its $schema among those the validator reads, and what one
// draft says that another does not.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::dialects[]
    const js::validator every;
    const auto draft4 = every.compile(boost::json::parse(R"({
        "$schema": "http://json-schema.org/draft-04/schema#",
        "type": "integer"
    })"));
    const auto draft7 = every.compile(boost::json::parse(R"({
        "$schema": "http://json-schema.org/draft-07/schema#",
        "type": "integer"
    })"));
    const auto one = boost::json::parse("1.0");
    std::cout << std::boolalpha << "draft 4: " << draft4->is_valid(one) << '\n'
              << "draft 7: " << draft7->is_valid(one) << '\n';

    const js::validator_for<js::draft2020_12> newest;
    const auto refused = newest.compile(boost::json::parse(R"({
        "$schema": "http://json-schema.org/draft-07/schema#"
    })"));
    std::cout << refused.error().code.message() << ": " << refused.error().what << '\n';
    // end::dialects[]
}
