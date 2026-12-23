// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Every instruction's verdict, through is_valid: the assertions, the logical applicators, the
// five loops and the depth limit.

#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <string_view>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

bool valid(std::string_view schema, const boost::json::value& instance) {
    const auto compiled = validator.compile(boost::json::parse(schema));
    if (!BOOST_TEST(compiled.has_value())) {
        return false;
    }
    return compiled->is_valid(instance);
}

// A literal, not a std::string_view: a literal converts to boost::json::value as well.
bool valid(std::string_view schema, const char* instance) {
    return valid(schema, boost::json::parse(instance));
}

void assertions_on_values() {
    BOOST_TEST(valid(R"({"type": "integer"})", "1.0"));
    BOOST_TEST(!valid(R"({"type": "integer"})", "1.5"));
    BOOST_TEST(valid(R"({"type": ["string", "null"]})", "null"));
    BOOST_TEST(valid(R"({"const": 1})", "1.0"));
    BOOST_TEST(!valid(R"({"const": 0.3})", boost::json::value(0.1 + 0.2)));
    BOOST_TEST(valid(R"({"enum": [{"a": [1]}]})", R"({"a": [1.0]})"));
    BOOST_TEST(!valid(R"({"enum": [false]})", "0"));
    BOOST_TEST(valid(R"({"minimum": 0})", "-0.0"));
    BOOST_TEST(!valid(R"({"exclusiveMinimum": 0})", "0"));
    BOOST_TEST(!valid(R"({"exclusiveMinimum": 1.1})", "1.1"));
    BOOST_TEST(valid(R"({"maximum": 18446744073709551615})", "18446744073709551615"));
    // the double 2^64
    BOOST_TEST(!valid(R"({"maximum": 18446744073709551615})", "18446744073709551616"));
    BOOST_TEST(valid(R"({"multipleOf": 0.0001})", "1e308"));
    BOOST_TEST(valid(R"({"multipleOf": 0.0001})", "0.0075"));
}

void assertions_on_strings_arrays_objects() {
    BOOST_TEST(valid(R"({"maxLength": 2})", "\"\xF0\x9F\x90\xB2\xF0\x9F\x90\xB2\""));
    BOOST_TEST(!valid(R"({"minLength": 3})", "\"ab\""));
    BOOST_TEST(valid(R"({"minLength": 3})", "1"));  // other types pass
    BOOST_TEST(valid(R"({"pattern": "^a"})", "\"abc\""));
    BOOST_TEST(!valid(R"({"pattern": "^a"})", "\"bc\""));
    BOOST_TEST(!valid(R"({"pattern": "^(\\w+\\s?)*$"})",
                      "\"A long sentence of words that ends with something refused!\""));
    BOOST_TEST(!valid(R"({"uniqueItems": true})", "[1, 1.0]"));
    BOOST_TEST(valid(R"({"uniqueItems": true})", boost::json::array{0.1 + 0.2, 0.3}));
    BOOST_TEST(valid(R"({"uniqueItems": false})", "[1, 1]"));
    BOOST_TEST(!valid(R"({"required": ["a", "b"]})", R"({"a": 1})"));
    BOOST_TEST(!valid(R"({"dependentRequired": {"a": ["b"]}})", R"({"a": 1})"));
    BOOST_TEST(valid(R"({"maxProperties": 1})", R"({"a": 1})"));
    BOOST_TEST(!valid("false", "null"));
}

void logical_applicators() {
    BOOST_TEST(!valid(R"({"allOf": [{"type": "string"}, {"maxLength": 1}]})", "\"ab\""));
    BOOST_TEST(valid(R"({"anyOf": [{"type": "string"}, {"type": "null"}]})", "null"));
    BOOST_TEST(!valid(R"({"anyOf": [{"type": "string"}, {"type": "null"}]})", "1"));
    BOOST_TEST(!valid(R"({"oneOf": [{"type": "integer"}, {"minimum": 0}]})", "1"));
    BOOST_TEST(valid(R"({"oneOf": [{"type": "integer"}, {"minimum": 0}]})", "-1"));
    BOOST_TEST(valid(R"({"not": {"type": "null"}})", "1"));
    BOOST_TEST(
        valid(R"({"if": {"minimum": 0}, "then": {"maximum": 1}, "else": {"maximum": -5}})", "-9"));
    BOOST_TEST(!valid(R"({"if": {"minimum": 0}, "then": {"maximum": 1}})", "2"));
    BOOST_TEST(valid(R"({"then": false})", "1"));  // then without if compiles to nothing
}

void loops() {
    BOOST_TEST(!valid(R"({"properties": {"a/b": {"type": "string"}}})", R"({"a/b": 1})"));
    BOOST_TEST(!valid(R"({"patternProperties": {"^x": false}})", R"({"xy": 1})"));
    BOOST_TEST(
        !valid(R"({"properties": {"a": true}, "additionalProperties": false})", R"({"b": 1})"));
    BOOST_TEST(
        valid(R"({"properties": {"a": true}, "additionalProperties": false})", R"({"a": 1})"));
    BOOST_TEST(!valid(R"({"propertyNames": {"maxLength": 1}})", R"({"ab": 1})"));
    BOOST_TEST(!valid(R"({"dependentSchemas": {"a": {"required": ["b"]}}})", R"({"a": 1})"));
    BOOST_TEST(!valid(R"({"prefixItems": [{"type": "string"}], "items": false})", R"(["a", 1])"));
    BOOST_TEST(valid(R"({"prefixItems": [{"type": "string"}], "items": false})", R"(["a"])"));
    BOOST_TEST(!valid(R"({"contains": {"type": "null"}})", "[1, 2]"));
    BOOST_TEST(!valid(R"({"contains": true, "maxContains": 1})", "[1, 2]"));
    BOOST_TEST(valid(R"({"contains": false, "minContains": 0})", "[1]"));
}

void depth_is_limited() {
    const auto schema =
        validator.compile(boost::json::parse(R"({"items": {"items": {"items": {"items": {}}}}})"));
    const js::validate_options limited{.max_depth = 3};
    BOOST_TEST(schema->is_valid(boost::json::parse("[[[1]]]"), limited));
    BOOST_TEST(!schema->is_valid(boost::json::parse("[[[[1]]]]"), limited));
}

}  // namespace

int main() {
    assertions_on_values();
    assertions_on_strings_arrays_objects();
    logical_applicators();
    loops();
    depth_is_limited();
    return boost::report_errors();
}
