// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A 2020-12 schema written for an OpenAPI 3.0 document: its definitions come back as components,
// and a type that may be null as `nullable`.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::openapi[]
    const js::validator validator;
    const auto document = validator.load(boost::json::parse(R"({
        "$defs": {"name": {"type": "string", "minLength": 1}},
        "type": "object",
        "properties": {"first": {"$ref": "#/$defs/name"}, "nick": {"type": ["string", "null"]}}
    })"));
    const auto out = js::emit(*document, js::dialect::openapi3_0);
    std::cout << boost::json::serialize(out->schema) << '\n';
    std::cout << boost::json::serialize(out->components) << '\n';
    // end::openapi[]
}
