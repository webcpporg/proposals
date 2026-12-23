// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The two allocators: what a compiled schema owns lives in the first, what a validation makes in
// the second, here two monotonic resources.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>
#include <memory_resource>

namespace js = webcpp::json_schema;

int main() {
    // tag::allocators[]
    std::pmr::monotonic_buffer_resource schema_memory;
    std::pmr::monotonic_buffer_resource validation_memory;
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({"items": {"type": "integer"}})"),
                                          js::compile_options(), &schema_memory);
    const auto instance = boost::json::parse("[1, 2.5]");
    const auto outcome = schema->validate(instance, js::validate_options(), &validation_memory);
    std::cout << "valid: " << std::boolalpha << outcome->valid() << '\n';
    // end::allocators[]
}
