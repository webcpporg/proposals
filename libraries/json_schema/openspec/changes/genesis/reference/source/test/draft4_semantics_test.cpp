// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What draft 4 means at run time where every other dialect means something else: integers by how
// they are written, bounds with a flag, `id`, and no keyword that came with draft 6.

#include <webcpp/json_schema.hpp>

#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <string_view>

namespace js = webcpp::json_schema;

namespace {

const js::validator validator;

bool valid(std::string_view schema, std::string_view instance) {
    const auto compiled =
        validator.compile(boost::json::parse(schema), {.default_dialect = js::dialect::draft4});
    webcpp::test::require(BOOST_TEST(compiled.has_value()));
    return compiled->is_valid(boost::json::parse(instance));
}

// An integer is a number written as one, however many digits it has.
void integers() {
    constexpr std::string_view schema = R"({"type": "integer"})";
    BOOST_TEST(valid(schema, "1"));
    BOOST_TEST(!valid(schema, "1.0"));
    BOOST_TEST(!valid(schema, "1.5"));
    BOOST_TEST(valid(schema, "18446744073709551615"));
    BOOST_TEST(valid(schema, "18446744073709551616"));
    BOOST_TEST(valid(schema, "-9223372036854775808"));
    BOOST_TEST(valid(schema, "-9223372036854775809"));
    BOOST_TEST(valid(schema, "12345678910111213141516171819202122232425262728293031"));
    BOOST_TEST(valid(schema, "-12345678910111213141516171819202122232425262728293031"));
    BOOST_TEST(valid(R"({"type": "number"})", "1.0"));
}

// `1.0` is still the number 1 to every keyword that compares.
void numbers_compare_by_value() {
    BOOST_TEST(valid(R"({"enum": [1]})", "1.0"));
    BOOST_TEST(!valid(R"({"uniqueItems": true})", "[1, 1.0]"));
    BOOST_TEST(valid(R"({"multipleOf": 1})", "1.0"));
}

// A bound is exclusive when its flag is `true`. The meta-schema asks for the bound beside the flag.
void bounds_with_a_flag() {
    BOOST_TEST(!valid(R"({"maximum": 3, "exclusiveMaximum": true})", "3"));
    BOOST_TEST(valid(R"({"maximum": 3, "exclusiveMaximum": true})", "2.9"));
    BOOST_TEST(valid(R"({"maximum": 3, "exclusiveMaximum": false})", "3"));
    BOOST_TEST(!valid(R"({"minimum": 3, "exclusiveMinimum": true})", "3"));
    BOOST_TEST(valid(R"({"minimum": 3, "exclusiveMinimum": false})", "3"));
    const auto alone = validator.compile(boost::json::parse(R"({"exclusiveMaximum": true})"),
                                         {.default_dialect = js::dialect::draft4});
    BOOST_TEST(alone.has_error() && alone.error().code == js::errc::meta_schema_violation);
    constexpr std::string_view large =
        R"({"maximum": 9.727837981879871e+26, "exclusiveMaximum": true})";
    BOOST_TEST(!valid(large, "9.727837981879871e+26"));
    BOOST_TEST(valid(large, "9.727837981879870e+26"));
}

// `id` moves the base and names, beside no `$ref`, and `$id` does neither.
void ids() {
    constexpr std::string_view schema = R"({
        "id": "http://example.com/base/",
        "definitions": {
            "outer": {"id": "http://example.com/foo.json", "type": "string"},
            "inner": {"id": "foo.json", "type": "number"},
            "named": {"id": "#n", "type": "null"}
        },
        "anyOf": [{"id": "http://example.com/", "$ref": "foo.json"}, {"$ref": "#n"}]
    })";
    BOOST_TEST(valid(schema, "1"));
    BOOST_TEST(valid(schema, "null"));
    BOOST_TEST(!valid(schema, R"("a")"));
    BOOST_TEST(
        valid(R"({"$ref": "#/definitions/a", "minimum": 5, "definitions": {"a": {}}})", "1"));
}

// What came with draft 6 asserts nothing.
void what_came_later() {
    BOOST_TEST(valid(R"({"const": 1})", "2"));
    BOOST_TEST(valid(R"({"contains": {"enum": [1]}})", "[]"));
    BOOST_TEST(valid(R"({"propertyNames": {"maxLength": 1}})", R"({"long": 1})"));
}

// A boolean is a schema in these two keywords alone.
void additional_names_and_items() {
    BOOST_TEST(
        !valid(R"({"properties": {"a": {}}, "additionalProperties": false})", R"({"b": 1})"));
    BOOST_TEST(valid(R"({"properties": {"a": {}}, "additionalProperties": true})", R"({"b": 1})"));
    BOOST_TEST(!valid(R"({"items": [{}], "additionalItems": false})", "[1, 2]"));
}

}  // namespace

int main() {
    integers();
    numbers_compare_by_value();
    bounds_with_a_flag();
    ids();
    what_came_later();
    additional_names_and_items();
    return boost::report_errors();
}
