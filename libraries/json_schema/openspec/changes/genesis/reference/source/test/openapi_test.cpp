// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// OpenAPI 3.0's Schema Object compiled, checked against its definition and validated: `nullable`,
// integers by value, the flags of the bounds, what only annotates, and the place an error has in a
// whole document.

#include <webcpp/json_schema.hpp>

#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <string>
#include <string_view>

namespace {

namespace js = webcpp::json_schema;
namespace test = webcpp::test;

const js::validator validator;

// The verdict of a schema that compiles; "refused" for one that does not.
std::string_view verdict(std::string_view schema, std::string_view instance) {
    const auto compiled =
        validator.compile(boost::json::parse(schema), {.default_dialect = js::dialect::openapi3_0});
    if (!compiled) {
        return "refused";
    }
    return compiled->is_valid(boost::json::parse(instance)) ? "valid" : "invalid";
}

void schema_objects() {
    constexpr std::string_view nullable = R"({"type": "string", "nullable": true})";
    BOOST_TEST_EQ(verdict(nullable, "null"), "valid");
    BOOST_TEST_EQ(verdict(nullable, R"("s")"), "valid");
    BOOST_TEST_EQ(verdict(nullable, "1"), "invalid");
    BOOST_TEST_EQ(verdict(R"({"type": "string"})", "null"), "invalid");
    BOOST_TEST_EQ(verdict(R"({"type": "integer"})", "1.0"), "valid");
    BOOST_TEST_EQ(verdict(R"({"type": "integer"})", "1.5"), "invalid");
    constexpr std::string_view below = R"({"maximum": 3, "exclusiveMaximum": true})";
    BOOST_TEST_EQ(verdict(below, "2"), "valid");
    BOOST_TEST_EQ(verdict(below, "3"), "invalid");
    BOOST_TEST_EQ(verdict(R"({"maximum": 3, "exclusiveMaximum": false})", "3"), "valid");
    constexpr std::string_view closed =
        R"({"additionalProperties": false, "properties": {"a": {}}})";
    BOOST_TEST_EQ(verdict(closed, R"({"a": 1})"), "valid");
    BOOST_TEST_EQ(verdict(closed, R"({"b": 1})"), "invalid");
}

// A discriminator chooses nothing, and an extension asserts nothing.
void annotations() {
    constexpr std::string_view chosen =
        R"({"type": "object", "discriminator": {"propertyName": "k"}})";
    BOOST_TEST_EQ(verdict(chosen, "{}"), "valid");
    BOOST_TEST_EQ(verdict(chosen, "1"), "invalid");
    BOOST_TEST_EQ(verdict(R"({"type": "string", "x-note": {"any": "thing"}})", R"("s")"), "valid");
    BOOST_TEST_EQ(verdict(R"({"type": "string", "note": 1})", R"("s")"), "refused");
}

// An error in a schema of a whole document names the keyword by its place there.
void errors_in_a_whole_document() {
    js::registry registry;
    BOOST_TEST(registry
                   .add("https://example.com/api.json", boost::json::parse(R"({
                       "openapi": "3.0.4", "info": {"title": "T", "version": "1"}, "paths": {},
                       "components": {"schemas": {
                           "Pet": {"type": "object", "properties": {
                               "tag": {"$ref": "#/components/schemas/Tag"}}},
                           "Tag": {"type": "string", "maxLength": 2}}}})"))
                   .has_value());
    const auto schema = validator.compile(
        boost::json::parse(R"({"$ref": "https://example.com/api.json#/components/schemas/Pet"})"),
        {.registry = &registry, .default_dialect = js::dialect::openapi3_0});
    test::require(BOOST_TEST(schema.has_value()));
    const auto outcome = schema->validate(boost::json::parse(R"({"tag": "long"})"));
    test::require(BOOST_TEST(outcome.has_value()));
    BOOST_TEST(!outcome->valid());
    test::require(BOOST_TEST(!outcome->errors().empty()));
    const auto error = *outcome->errors().begin();
    BOOST_TEST_EQ(error.instance_location(), "/tag");
    BOOST_TEST_EQ(error.absolute_keyword_location(),
                  "https://example.com/api.json#/components/schemas/Tag/maxLength");
}

}  // namespace

int main() {
    schema_objects();
    annotations();
    errors_in_a_whole_document();
    return boost::report_errors();
}
