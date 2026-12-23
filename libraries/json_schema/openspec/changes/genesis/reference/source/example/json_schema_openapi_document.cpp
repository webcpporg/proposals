// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A schema of a whole OpenAPI document, compiled where it is: a reference into the document names
// it, and its own references are found there.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::document[]
    js::registry registry;
    (void)registry.add("https://example.com/api.json", boost::json::parse(R"({
        "openapi": "3.0.4",
        "info": {"title": "Pets", "version": "1"},
        "paths": {},
        "components": {"schemas": {
            "Pet": {"required": ["tag"], "properties": {"tag": {"$ref": "#/components/schemas/Tag"}}},
            "Tag": {"type": "string", "nullable": true}
        }}
    })"));
    const js::validator_for<js::openapi3_0> validator;
    const auto pet = validator.compile(
        boost::json::parse(R"({"$ref": "https://example.com/api.json#/components/schemas/Pet"})"),
        {.registry = &registry});
    std::cout << std::boolalpha << pet->is_valid(boost::json::parse(R"({"tag": null})")) << ' '
              << pet->is_valid(boost::json::parse(R"({"tag": 1})")) << '\n';
    // end::document[]
}
