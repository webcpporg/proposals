// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What the fuzz lane found once and must never find again: every file of fuzz/regressions, given to
// both fuzzers' bodies on every lane. A body that breaks one of its promises aborts.

#include "fuzz/bodies.hpp"
#include "suite/runner.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

namespace fuzz = webcpp::test::fuzz;

namespace {

// The bodies reach what they are for, or a replay would prove nothing.
void the_bodies_reach_the_library() {
    using namespace std::string_view_literals;
    BOOST_TEST(fuzz::load_one(R"(0{"$ref": "#/$defs/a", "$defs": {"a": true}})"sv));
    BOOST_TEST(fuzz::load_one(R"(4{"id": "#a", "maximum": 1, "exclusiveMaximum": true})"sv));
    BOOST_TEST(fuzz::load_one(R"(5{"type": "string", "nullable": true})"sv));
    BOOST_TEST(!fuzz::load_one(R"(5{"const": 1})"sv));
    const webcpp::json_schema::validator validator;
    BOOST_TEST(fuzz::load_inside_a_document(
        validator, boost::json::parse(R"({"not": {"$ref": "#/components/schemas/a"}})")));
    BOOST_TEST(!fuzz::load_inside_a_document(validator, boost::json::parse(R"({"const": 1})")));
    BOOST_TEST(!fuzz::load_one(""sv));
    BOOST_TEST(!fuzz::load_one("0{"sv));
    BOOST_TEST(
        fuzz::validate_one("0{\"minimum\": 1}\0"
                           "2"sv));
    BOOST_TEST(
        fuzz::validate_one("2{\"contains\": {\"pattern\": \"^a\"}}\0"
                           "[\"b\", 1]"sv));
    // Valid by the first branch, and the others have more annotations than the budget is for.
    BOOST_TEST(
        fuzz::validate_one("0{\"anyOf\": [true, {\"items\": {\"$ref\": \"#\"}}, "
                           "{\"items\": {\"$ref\": \"#\"}}]}\0"
                           "[[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]]]]"sv));
    BOOST_TEST(!fuzz::validate_one("0{\"minimum\": 1}"sv));
    BOOST_TEST(
        !fuzz::validate_one("0{\"minimum\": \"1\"}\0"
                            "2"sv));
}

void every_regression() {
    int replayed = 0;
    for (const auto& entry :
         std::filesystem::directory_iterator(WEBCPP_TEST_JSON_SCHEMA_REGRESSIONS)) {
        if (entry.path().filename() == ".gitattributes") {
            continue;
        }
        const std::string input = webcpp::test::suite::read_file(entry.path());
        fuzz::load_one(input);
        fuzz::validate_one(input);
        ++replayed;
    }
    std::cout << "replayed " << replayed << " regressions\n";
}

}  // namespace

int main() {
    the_bodies_reach_the_library();
    every_regression();
    return boost::report_errors();
}
