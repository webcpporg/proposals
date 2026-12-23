// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What a schema compiled to: the plan that is_valid runs, as text.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::explain[]
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({
        "$id": "https://example.com/order",
        "properties": {
            "id": {"type": "string", "minLength": 1},
            "count": {"$ref": "#/$defs/count"}
        },
        "required": ["id"],
        "type": "object",
        "$defs": {"count": {"minimum": 1, "type": "integer"}}
    })"));
    std::cout << schema->explain();
    // end::explain[]
}
