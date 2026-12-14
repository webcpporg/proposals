// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The four output formats of 2020-12 (core, section 12.4): flag, basic, detailed and verbose,
// each a report in the storage given.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json.hpp>

#include <string_view>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;
const char* const schema = R"({"properties": {"a": {"type": "string"}}, "required": ["b"]})";

boost::json::value report(std::string_view schema_text, std::string_view instance,
                          js::output_format f, js::collect what = js::collect::errors) {
    const auto value = boost::json::parse(instance);
    const auto outcome =
        validator.compile(boost::json::parse(schema_text))->validate(value, {.what = what});
    const auto json = outcome->to_json(f);  // copies expected and received: value may die after
    return json ? *json : boost::json::value(json.error().code.message());
}

void flag_and_basic() {
    BOOST_TEST_EQ(report(schema, R"({"a": 1})", js::output_format::flag),
                  boost::json::parse(R"({"valid": false})"));
    BOOST_TEST_EQ(report(schema, R"({"a": 1})", js::output_format::basic), boost::json::parse(R"({
        "valid": false,
        "errors": [
            {
                "valid": false,
                "keywordLocation": "/properties/a/type",
                "absoluteKeywordLocation": "urn:webcpp:root#/properties/a/type",
                "instanceLocation": "/a",
                "error": "Expected string but found integer."
            },
            {
                "valid": false,
                "keywordLocation": "/properties",
                "absoluteKeywordLocation": "urn:webcpp:root#/properties",
                "instanceLocation": "",
                "error": "Properties \"a\" do not match their schemas."
            },
            {
                "valid": false,
                "keywordLocation": "/required",
                "absoluteKeywordLocation": "urn:webcpp:root#/required",
                "instanceLocation": "",
                "error": "Required properties \"b\" are missing."
            }
        ]
    })"));
    BOOST_TEST_EQ(report(schema, R"({"a": "x", "b": 1})", js::output_format::basic),
                  boost::json::parse(R"({"valid": true})"));
}

void detailed_collapses_single_children() {
    const auto expected = boost::json::parse(R"({
        "valid": false,
        "keywordLocation": "",
        "absoluteKeywordLocation": "urn:webcpp:root#",
        "instanceLocation": "",
        "errors": [
            {
                "valid": false,
                "keywordLocation": "/properties/a/type",
                "absoluteKeywordLocation": "urn:webcpp:root#/properties/a/type",
                "instanceLocation": "/a",
                "error": "Expected string but found integer."
            },
            {
                "valid": false,
                "keywordLocation": "/properties",
                "absoluteKeywordLocation": "urn:webcpp:root#/properties",
                "instanceLocation": "",
                "error": "Properties \"a\" do not match their schemas."
            }
        ]
    })");
    BOOST_TEST_EQ(report(schema, R"({"a": 1, "b": 2})", js::output_format::detailed), expected);
}

// A node's own error recorded before a child's comes first: minProperties stands before
// properties, whose child fails after it.
void detailed_keeps_evaluation_order() {
    const auto ordered = report(
        R"({"minProperties": 3, "properties": {"a": {"type": "string"}, "b": {"type": "string"}}})",
        R"({"a": 1, "b": 2})", js::output_format::detailed);
    const auto& errors = ordered.at("errors").as_array();
    if (!BOOST_TEST_EQ(errors.size(), 4U)) {
        return;
    }
    BOOST_TEST_EQ(errors[0].at("keywordLocation"), "/minProperties");
    BOOST_TEST_EQ(errors[1].at("keywordLocation"), "/properties/a/type");
    BOOST_TEST_EQ(errors[2].at("keywordLocation"), "/properties/b/type");
    BOOST_TEST_EQ(errors[3].at("keywordLocation"), "/properties");
}

void verbose_keeps_the_failed_branches() {
    BOOST_TEST_EQ(report(schema, "{}", js::output_format::verbose),
                  boost::json::value("the output format needs more than was collected"));
    const auto all = report(R"({"anyOf": [{"type": "string"}, {"type": "integer"}]})", "1",
                            js::output_format::verbose, js::collect::everything);
    BOOST_TEST_EQ(all, boost::json::parse(R"({
        "valid": true,
        "keywordLocation": "",
        "absoluteKeywordLocation": "urn:webcpp:root#",
        "instanceLocation": "",
        "annotations": [
            {
                "valid": false,
                "keywordLocation": "/anyOf/0",
                "absoluteKeywordLocation": "urn:webcpp:root#/anyOf/0",
                "instanceLocation": "",
                "errors": [
                    {
                        "valid": false,
                        "keywordLocation": "/anyOf/0/type",
                        "absoluteKeywordLocation": "urn:webcpp:root#/anyOf/0/type",
                        "instanceLocation": "",
                        "error": "Expected string but found integer."
                    }
                ]
            },
            {
                "valid": true,
                "keywordLocation": "/anyOf/1",
                "absoluteKeywordLocation": "urn:webcpp:root#/anyOf/1",
                "instanceLocation": ""
            }
        ]
    })"));
}

void a_report_lives_in_the_storage_given() {
    const auto value = boost::json::parse(R"({"a": 1})");
    const auto outcome = validator.compile(boost::json::parse(schema))->validate(value);
    const webcpp::test::counting_resource counted;
    boost::json::monotonic_resource monotonic;
    const auto json = outcome->to_json(js::output_format::basic, &monotonic);
    BOOST_TEST(json->storage().get() == boost::json::storage_ptr(&monotonic).get());
    (void)counted;
}

}  // namespace

int main() {
    flag_and_basic();
    detailed_collapses_single_children();
    detailed_keeps_evaluation_order();
    verbose_keeps_the_failed_branches();
    a_report_lives_in_the_storage_given();
    return boost::report_errors();
}
