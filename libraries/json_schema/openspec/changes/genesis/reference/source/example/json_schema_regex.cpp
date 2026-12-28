// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A regex policy of the program's own choice, through its traits, and what a compile answers for a
// pattern that the backend cannot run.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

namespace {

// tag::traits[]
struct copying_traits : js::default_traits {
    using regex_policy = js::per_thread_copy<js::boost_regex, 64>;
};

// end::traits[]

}  // namespace

int main() {
    // tag::regex[]
    const js::basic_validator<copying_traits, js::draft2020_12> validator;
    const auto capital = boost::json::parse(R"({"pattern": "^\\p{Lu}"})");
    const auto refused = validator.compile(capital);
    std::cout << "by default: " << refused.error().code.message() << '\n';

    const js::basic_compile_options<copying_traits> accepting{.accept_dangerous_regex =
                                                                  js::regex_danger::unsynchronised};
    const auto schema = validator.compile(capital, accepting);
    std::cout << std::boolalpha << "Berlin: " << schema->is_valid(boost::json::parse(R"("Berlin")"))
              << '\n'
              << "berlin: " << schema->is_valid(boost::json::parse(R"("berlin")")) << '\n';

    const auto behind = boost::json::parse(R"json({"pattern": "(a)(?<=\\1)"})json");
    const auto unsupported = validator.compile(behind, accepting);
    std::cout << "(a)(?<=\\1): " << unsupported.error().code.message() << '\n';
    // end::regex[]
}
