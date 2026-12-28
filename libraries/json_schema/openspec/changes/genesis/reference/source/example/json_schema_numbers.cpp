// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Numbers compared exactly: a decimal multipleOf, and a schema's bound read from its double or
// from its text, which js::parse keeps.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>

namespace js = webcpp::json_schema;

int main() {
    // tag::numbers[]
    const js::validator validator;
    const auto cents = validator.compile(boost::json::parse(R"({"multipleOf": 0.01})"));
    std::cout << std::boolalpha << cents->is_valid(boost::json::parse("0.07")) << ' '
              << cents->is_valid(boost::json::parse("0.075")) << '\n';
    const char* text = R"({"maximum": 9007199254740993.0})";
    const auto from_double = validator.compile(boost::json::parse(text));
    const auto from_lexeme = validator.compile(*js::parse(text));
    const auto instance = boost::json::parse("9007199254740993");
    std::cout << from_double->is_valid(instance) << ' ' << from_lexeme->is_valid(instance) << '\n';
    const auto most = validator.compile(boost::json::parse(R"({"maximum": 9007199254740992})"));
    const char* above = "9007199254740993.0";
    std::cout << most->is_valid(boost::json::parse(above)) << ' '
              << most->is_valid(*js::parse(above)) << '\n';
    // end::numbers[]
}
