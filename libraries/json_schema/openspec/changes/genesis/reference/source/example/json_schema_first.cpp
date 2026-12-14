// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A schema compiled once, an instance checked against it: is_valid for the verdict, validate for
// the errors and their messages.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::first[]
    const js::validator validator;
    auto schema = validator.compile(boost::json::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "type": "object",
        "required": ["name"]
    })"));
    if (!schema) {
        std::cout << "refused at " << schema.error().where << '\n';
        return 1;
    }
    const boost::json::value instance = boost::json::parse(R"({"age": 3})");
    std::cout << "is_valid: " << std::boolalpha << schema->is_valid(instance) << '\n';
    const auto outcome = schema->validate(instance);
    for (const js::error& e : outcome->errors()) {
        std::cout << e.keyword() << " at '" << e.instance_location() << "': " << outcome->message(e)
                  << '\n';
    }
    // end::first[]
}
