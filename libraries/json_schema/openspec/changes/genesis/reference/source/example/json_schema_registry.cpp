// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A document the program holds, added to a registry under its URI: a schema that refers to that
// URI compiles against it, and the registry serves every compile that names it.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::registry[]
    js::registry registry;
    (void)registry.add("https://example.com/money.json", boost::json::parse(R"({
        "type": "object",
        "required": ["amount", "currency"]
    })"));
    const js::validator validator;
    const auto schema = validator.compile(
        boost::json::parse(R"({"items": {"$ref": "https://example.com/money.json"}})"),
        {.registry = &registry});
    std::cout << std::boolalpha
              << schema->is_valid(boost::json::parse(R"([{"amount": 3, "currency": "EUR"}])"))
              << ' ' << schema->is_valid(boost::json::parse(R"([{"amount": 3}])")) << '\n';
    // end::registry[]
}
