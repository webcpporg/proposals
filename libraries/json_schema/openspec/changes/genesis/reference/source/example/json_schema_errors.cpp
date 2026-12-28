// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Where each error is: the instance location, the evaluation path to its keyword, and the keyword's
// absolute location, each a JSON Pointer escaped as RFC 6901 writes it.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::errors[]
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({
        "properties": {"a/b": {"maxLength": 1}},
        "required": ["x"]
    })"));
    const auto instance = boost::json::parse(R"({"a/b": "xyz"})");
    const auto outcome = schema->validate(instance);
    for (const js::error& e : outcome->errors()) {
        std::cout << e.keyword() << '\n'
                  << "  instance: '" << e.instance_location() << "'\n"
                  << "  keyword: " << e.keyword_location() << '\n'
                  << "  absolute: " << e.absolute_keyword_location() << '\n';
    }
    // end::errors[]
}
