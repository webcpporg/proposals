// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Builds {"items": ...} nested <depth> levels in code, then loads, compiles, validates [] and
// destroys it, the schema's and the validation's memory in one counting resource; prints the depth
// and the peak bytes (default_max_schema_depth).

#include <webcpp/json_schema/validator/validator.hpp>

#include "../counting_resource.hpp"

#include <boost/json/array.hpp>
#include <boost/json/monotonic_resource.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory_resource>
#include <span>
#include <utility>

namespace js = webcpp::json_schema;

int main(int argc, char** argv) {
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    if (arguments.size() < 2 || arguments.size() > 3) {
        return 2;
    }
    const std::size_t depth = std::strtoul(arguments[1], nullptr, 10);
    boost::json::monotonic_resource storage;
    boost::json::value schema = boost::json::object(&storage);
    for (std::size_t i = 0; i < depth; ++i) {
        boost::json::object outer(&storage);
        outer["items"] = std::move(schema);
        schema = std::move(outer);
    }
    webcpp::test::counting_resource counted;
    bool valid = false;
    {
        const std::pmr::polymorphic_allocator<std::byte> allocator(&counted);
        const js::validator_for<js::draft2020_12> validator;
        js::compile_options options;
        options.max_schema_depth = depth + 1;
        options.validate_schema = arguments.size() == 3;  // any third argument
        const auto compiled = validator.compile(schema, options, allocator);
        if (!compiled) {
            std::printf("%zu refused\n", depth);
            return 1;
        }
        const boost::json::array empty(&storage);
        const auto outcome = compiled->validate(empty, js::validate_options(), allocator);
        valid = outcome && outcome->valid();
    }
    std::printf("%zu %s peak %zu bytes, %zu live after\n", depth, valid ? "valid" : "invalid",
                counted.peak, counted.live);
}
