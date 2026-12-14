// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// An outcome as the reports of 2020-12: flag, the verdict alone, and basic, the errors as a list.

#include <webcpp/json_schema.hpp>

#include <boost/json.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::output[]
    const js::validator validator;
    const auto schema =
        validator.compile(boost::json::parse(R"({"properties": {"a": {"type": "string"}}})"));
    const auto instance = boost::json::parse(R"({"a": 1})");
    const auto outcome = schema->validate(instance);
    std::cout << boost::json::serialize(*outcome->to_json(js::output_format::flag)) << '\n';
    std::cout << boost::json::serialize(*outcome->to_json(js::output_format::basic)) << '\n';
    // end::output[]
}
