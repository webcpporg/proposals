// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// json_schema's side of jsonschema-benchmark (github.com/sourcemeta-research/jsonschema-benchmark),
// to its contract: runner <schema.json> <instances.jsonl> prints one line of nanoseconds,
// `cold,warm,compile,parse`. `cold` is the first pass over every instance once the schema is
// compiled, `warm` one after at most 100 passes or 10 seconds of them, `compile` the schema's
// compilation, and `parse` the parsing of every instance from memory. An instance that is not
// valid fails the program, as does a schema that is refused. `runner --version` prints the
// compiler and the Boost that built it, for the page to name.

#include <webcpp/json_schema.hpp>

#include <boost/config.hpp>
#include <boost/json/parse.hpp>
#include <boost/version.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

using steady = std::chrono::steady_clock;

long long nanoseconds_since(steady::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(steady::now() - start).count();
}

std::string text_of(const char* path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::vector<std::string> lines_of(const char* path) {
    std::istringstream in(text_of(path));
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) {
        if (line.find_first_not_of(" \t\r") != std::string::npos) {  // run.py counts no blank line
            lines.push_back(std::move(line));
        }
    }
    return lines;
}

int failed(const std::string& why) {
    std::cerr << "runner: " << why << '\n';
    return 1;
}

int measure(const char* schema_path, const char* instances_path) {
    const std::vector<std::string> lines = lines_of(instances_path);
    if (lines.empty()) {
        return failed("no instance in " + std::string(instances_path));
    }
    std::vector<boost::json::value> instances;
    instances.reserve(lines.size());
    auto start = steady::now();
    for (const std::string& line : lines) {
        boost::system::error_code error;
        instances.push_back(boost::json::parse(line, error));
        if (error) {
            return failed("an instance does not parse: " + error.message());
        }
    }
    const long long parse = nanoseconds_since(start);

    const auto parsed = js::parse(text_of(schema_path));
    if (!parsed) {
        return failed("the schema does not parse: " + parsed.error().code.message());
    }
    const js::validator validator;
    start = steady::now();
    const auto schema = validator.compile(*parsed);
    const long long compile = nanoseconds_since(start);
    if (!schema) {
        return failed("the schema is refused: " + schema.error().code.message() + ", at " +
                      std::string(schema.error().where));
    }

    // A pass over every instance, timed, or nothing when one is not valid.
    const auto pass = [&]() -> std::optional<long long> {
        const auto begin = steady::now();
        const bool valid = std::ranges::all_of(
            instances, [&](const boost::json::value& i) { return schema->is_valid(i); });
        const long long took = nanoseconds_since(begin);
        return valid ? std::optional(took) : std::nullopt;
    };
    const auto cold = pass();
    if (!cold) {
        return failed("an instance is not valid");
    }
    start = steady::now();
    for (int i = 0; i < 100 && steady::now() - start < std::chrono::seconds(10); ++i) {
        (void)pass();
    }
    std::cout << *cold << ',' << *pass() << ',' << compile << ',' << parse << '\n';
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const std::vector<const char*> arguments(argv, argv + argc);
    if (arguments.size() == 2 && arguments[1] == std::string_view("--version")) {
        std::cout << BOOST_COMPILER << ", Boost " << BOOST_VERSION / 100000 << '.'
                  << BOOST_VERSION / 100 % 1000 << '.' << BOOST_VERSION % 100 << '\n';
        return 0;
    }
    if (arguments.size() != 3) {
        return failed("usage: runner <schema.json> <instances.jsonl>");
    }
    return measure(arguments[1], arguments[2]);
}
