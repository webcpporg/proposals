// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The official suite's draft 2020-12, each schema emitted as 2020-12 and compiled again: the
// two graphs are equivalent and every test has the same verdict (known_failures/
// draft2020-12-round-trip.json); `--record` prints the list instead, which record_known lays out.

#include "runner.hpp"

#include <webcpp/json_schema/validator/validator.hpp>

#include <cstddef>
#include <span>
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
            .output = false,
            .round_trip = js::dialect::draft2020_12,
        });
}
