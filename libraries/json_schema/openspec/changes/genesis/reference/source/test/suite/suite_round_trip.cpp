// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The round trip of one dialect's suite, which the build names: each schema emitted into its own
// dialect, compiled again, compared, and the tests run against the one compiled again.

#include "runner.hpp"

#include <webcpp/json_schema/validator/validator.hpp>

#include <cstddef>
#include <span>
#include <string_view>

namespace js = webcpp::json_schema;

int main(int argc, char** argv) {
    constexpr js::dialect target = js::dialect::WEBCPP_TEST_JSON_SCHEMA_DIALECT_TAG;
    const js::validator validator;
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    const webcpp::test::suite::run_options options{
        .root = WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE,
        .dialect = WEBCPP_TEST_JSON_SCHEMA_DIALECT_DIR,
        .known_failures = WEBCPP_TEST_JSON_SCHEMA_KNOWN,
        .record = arguments.size() > 1 && std::string_view(arguments[1]) == "--record",
        .output = false,
        .round_trip = target,
        .default_dialect = target,
    };
    if constexpr (target == js::dialect::openapi3_0) {
        return webcpp::test::suite::run_openapi(validator, options,
                                                WEBCPP_TEST_JSON_SCHEMA_OPENAPI);
    } else {
        return webcpp::test::suite::run(validator, options);
    }
}
