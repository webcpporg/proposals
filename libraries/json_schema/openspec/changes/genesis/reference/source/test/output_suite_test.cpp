// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The suite's output tests: each report of each test, in the format the test names, is valid
// against the schema the test gives for it, which refers to the official output schema.

#include <webcpp/json_schema.hpp>

#include "suite/runner.hpp"

#include <boost/core/lightweight_test.hpp>

#include <filesystem>
#include <iostream>

namespace js = webcpp::json_schema;
namespace suite = webcpp::test::suite;

namespace {

const js::validator_for<js::draft2020_12> validator;

int check_outputs(const std::filesystem::path& path, const boost::json::object& test,
                  const js::outcome& outcome, const js::compile_options& options) {
    int checked = 0;
    for (const auto& [name, expected] : test.at("output").as_object()) {
        const auto format = suite::output_format_named(name);
        BOOST_TEST(format.has_value());
        if (!format) {
            std::cerr << path << ": unknown output format " << name << '\n';
            continue;
        }
        const auto report = outcome.to_json(*format);
        const auto check = validator.compile(expected, options);
        if (!BOOST_TEST(report.has_value() && check.has_value())) {
            continue;
        }
        const auto why = suite::report_problem(*report, *format, outcome.valid(), *check);
        if (!BOOST_TEST(why.empty())) {
            std::cerr << path << " / " << test.at("description").as_string() << ": " << why << '\n';
        }
        ++checked;
    }
    return checked;
}

// Checks every test of one file of content/, and returns how many reports it checked.
int check_file(const std::filesystem::path& path, const js::compile_options& options) {
    int checked = 0;
    // Held: a range-for over parse(...).as_array() would read the parsed value after it died.
    const boost::json::value cases = boost::json::parse(suite::read_file(path));
    for (const auto& c : cases.as_array()) {
        const auto schema = validator.compile(c.at("schema"));
        if (!BOOST_TEST(schema.has_value())) {
            continue;
        }
        for (const auto& t : c.at("tests").as_array()) {
            const auto outcome = schema->validate(t.at("data"), {.what = js::collect::everything});
            if (BOOST_TEST(outcome.has_value())) {
                checked += check_outputs(path, t.as_object(), *outcome, options);
            }
        }
    }
    return checked;
}

}  // namespace

int main() {
    const std::filesystem::path base =
        std::filesystem::path(WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE) / "output-tests/draft2020-12";
    js::registry registry;
    const boost::json::value output_schema =
        boost::json::parse(suite::read_file(base / "output-schema.json"));
    if (!BOOST_TEST(registry.add(output_schema.at("$id").as_string(), output_schema).has_value())) {
        return boost::report_errors();
    }
    const js::compile_options options{.registry = &registry};
    int checked = 0;
    for (const auto& entry : std::filesystem::directory_iterator(base / "content")) {
        checked += check_file(entry.path(), options);
    }
    BOOST_TEST(checked > 0);
    return boost::report_errors();
}
