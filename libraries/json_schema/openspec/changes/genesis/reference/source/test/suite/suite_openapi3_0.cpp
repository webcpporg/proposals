// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// OpenAPI 3.0, which has no official suite: the cases of draft 4's whose schemas are Schema
// Objects, and those of test/openapi, against its known failures (known_failures/openapi3-0.json);
// `--record` prints the list instead, which record_known lays out.

#include "runner.hpp"

#include <webcpp/json_schema/validator/validator.hpp>

#include <cstddef>
#include <span>
#include <string_view>

namespace js = webcpp::json_schema;

int main(int argc, char** argv) {
    const js::validator validator;
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    return webcpp::test::suite::run_openapi(
        validator,
        {
            .root = WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE,
            .dialect = "openapi3-0",
            .known_failures = WEBCPP_TEST_JSON_SCHEMA_KNOWN,
            .record = arguments.size() > 1 && std::string_view(arguments[1]) == "--record",
            .default_dialect = js::dialect::openapi3_0,
        },
        WEBCPP_TEST_JSON_SCHEMA_OPENAPI);
}
