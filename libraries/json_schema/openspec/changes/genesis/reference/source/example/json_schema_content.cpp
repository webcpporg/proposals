// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A JSON document inside a string, checked by the schema that contentSchema has for it.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::content[]
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({
        "properties": {
            "payload": {
                "contentMediaType": "application/json",
                "contentSchema": {"properties": {"id": {"type": "integer"}}}
            }
        }
    })"),
                                          {.content_assertion = true});
    const auto message = boost::json::parse(R"({"payload": "{\"id\": \"seven\"}"})");
    const auto outcome = schema->validate(message);
    for (const js::error& e : outcome->errors()) {
        std::cout << "at '" << e.instance_location() << "': " << outcome->message(e) << '\n';
    }
    // end::content[]
}
