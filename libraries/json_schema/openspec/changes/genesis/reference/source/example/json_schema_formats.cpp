// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A format as an annotation, as an assertion, and one of the program's own.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <array>
#include <iostream>
#include <string_view>

namespace js = webcpp::json_schema;

namespace {

bool has_even_length(std::string_view text) noexcept {
    return text.size() % 2 == 0;
}

}  // namespace

int main() {
    // tag::formats[]
    const js::validator validator;
    const auto date = boost::json::parse(R"({"format": "date"})");
    const auto february_30 = boost::json::parse(R"("2026-02-30")");
    const auto annotates = validator.compile(date);
    const auto asserts = validator.compile(date, {.format_assertion = true});
    std::cout << std::boolalpha << "annotating: " << annotates->is_valid(february_30) << '\n'
              << "asserting: " << asserts->is_valid(february_30) << '\n';

    const std::array own{js::format_entry{.name = "even-length", .check = has_even_length}};
    const auto even = validator.compile(boost::json::parse(R"({"format": "even-length"})"),
                                        {.format_assertion = true, .formats = own});
    std::cout << "four: " << even->is_valid(boost::json::parse(R"("four")")) << '\n'
              << "seven: " << even->is_valid(boost::json::parse(R"("seven")")) << '\n';
    // end::formats[]
}
