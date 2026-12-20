// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The official suite's draft 2020-12 with every passing test's reports checked against the
// official output schema, against its known failures (known_failures/draft2020-12-output.json);
// `--record` prints the list instead, which record_known lays out.

#include "runner.hpp"

#include <webcpp/json_schema/validator/validator.hpp>

#include <string_view>

namespace js = webcpp::json_schema;

int main(int argc, char** argv) {
    const js::validator_for<js::draft2020_12> validator;
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    return webcpp::test::suite::run(
        validator,
        {
            .root = WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE,
            .dialect = "draft2020-12",
            .known_failures = WEBCPP_TEST_JSON_SCHEMA_KNOWN,
            .record = arguments.size() > 1 && std::string_view(arguments[1]) == "--record",
            .output = true,
        });
}
