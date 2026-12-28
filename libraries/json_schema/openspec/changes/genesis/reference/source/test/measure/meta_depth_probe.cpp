// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Builds {"properties": {"properties": ...}} nested <depth> levels in code and validates it
// against the bundled 2020-12 meta-schema with collect::errors, the validation's memory alone in a
// counting resource; prints the depth, the verdict and the peak bytes (default_max_depth).

#include <webcpp/json_schema/validator/validator.hpp>

#include "../counting_resource.hpp"

#include <boost/json/monotonic_resource.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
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
    if (arguments.size() != 2) {
        return 2;
    }
    const std::size_t depth = std::strtoul(arguments[1], nullptr, 10);
    boost::json::monotonic_resource storage;
    boost::json::value instance = boost::json::object(&storage);
    for (std::size_t i = 0; i < depth; ++i) {
        boost::json::object outer(&storage);
        outer["properties"] = std::move(instance);
        instance = std::move(outer);
    }
    const js::validator_for<js::draft2020_12> validator;
    const auto compiled = validator.compile(
        boost::json::parse(R"({"$ref": "https://json-schema.org/draft/2020-12/schema"})"));
    if (!compiled) {
        std::printf("%zu refused\n", depth);
        return 1;
    }
    webcpp::test::counting_resource counted;
    bool valid = false;
    {
        const std::pmr::polymorphic_allocator<std::byte> allocator(&counted);
        js::validate_options options;
        options.what = js::collect::errors;
        options.max_depth = depth + 1;
        const auto outcome = compiled->validate(instance, options, allocator);
        valid = outcome && outcome->valid();
    }
    std::printf("%zu %s peak %zu bytes, %zu live after\n", depth, valid ? "valid" : "invalid",
                counted.peak, counted.live);
    return valid && counted.live == 0 ? 0 : 1;
}
