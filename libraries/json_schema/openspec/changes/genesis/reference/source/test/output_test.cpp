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
#include <utility>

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
            }
        ]
    })");
    BOOST_TEST_EQ(report(schema, R"({"a": 1, "b": 2})", js::output_format::detailed), expected);
}

// The earlier assertion precedes the applicator and its two failing branches.
void detailed_keeps_evaluation_order() {
    const auto ordered = report(
        R"({"minProperties": 3, "properties": {"a": {"type": "string"}, "b": {"type": "string"}}})",
        R"({"a": 1, "b": 2})", js::output_format::detailed);
    const auto& errors = ordered.at("errors").as_array();
    if (!BOOST_TEST_EQ(errors.size(), 2U)) {
        return;
    }
    BOOST_TEST_EQ(errors[0].at("keywordLocation"), "/minProperties");
    BOOST_TEST_EQ(errors[1].at("keywordLocation"), "/properties");
    const auto& properties = errors[1].at("errors").as_array();
    if (BOOST_TEST_EQ(properties.size(), 2U)) {
        BOOST_TEST_EQ(properties[0].at("keywordLocation"), "/properties/a/type");
        BOOST_TEST_EQ(properties[1].at("keywordLocation"), "/properties/b/type");
    }
}

void detailed_groups_failing_branches_by_applicator() {
    const auto expected = boost::json::parse(R"({
        "valid": false,
        "keywordLocation": "",
        "absoluteKeywordLocation": "urn:webcpp:root#",
        "instanceLocation": "",
        "errors": [
            {
                "valid": false,
                "keywordLocation": "/allOf",
                "absoluteKeywordLocation": "urn:webcpp:root#/allOf",
                "instanceLocation": "",
                "error": "Expected the value to match every allOf schema.",
                "errors": [
                    {
                        "valid": false,
                        "keywordLocation": "/allOf/0/type",
                        "absoluteKeywordLocation": "urn:webcpp:root#/allOf/0/type",
                        "instanceLocation": "",
                        "error": "Expected string but found integer."
                    },
                    {
                        "valid": false,
                        "keywordLocation": "/allOf/1/minimum",
                        "absoluteKeywordLocation": "urn:webcpp:root#/allOf/1/minimum",
                        "instanceLocation": "",
                        "error": "Expected at least 3 but found 1."
                    }
                ]
            }
        ]
    })");
    constexpr std::string_view all = R"({"allOf": [{"type": "string"}, {"minimum": 3}]})";
    BOOST_TEST_EQ(report(all, "1", js::output_format::detailed), expected);
    BOOST_TEST_EQ(report(all, "1", js::output_format::detailed, js::collect::everything), expected);
}

void verbose_keeps_passing_assertions() {
    const auto all = report(R"({"type": "integer", "minimum": 0})", "1", js::output_format::verbose,
                            js::collect::everything);
    BOOST_TEST_EQ(all, boost::json::parse(R"({
        "valid": true,
        "keywordLocation": "",
        "absoluteKeywordLocation": "urn:webcpp:root#",
        "instanceLocation": "",
        "annotations": [
            {
                "valid": true,
                "keywordLocation": "/type",
                "absoluteKeywordLocation": "urn:webcpp:root#/type",
                "instanceLocation": ""
            },
            {
                "valid": true,
                "keywordLocation": "/minimum",
                "absoluteKeywordLocation": "urn:webcpp:root#/minimum",
                "instanceLocation": ""
            }
        ]
    })"));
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
                "valid": true,
                "keywordLocation": "/anyOf",
                "absoluteKeywordLocation": "urn:webcpp:root#/anyOf",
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
                        "instanceLocation": "",
                        "annotations": [
                            {
                                "valid": true,
                                "keywordLocation": "/anyOf/1/type",
                                "absoluteKeywordLocation": "urn:webcpp:root#/anyOf/1/type",
                                "instanceLocation": ""
                            }
                        ]
                    }
                ]
            }
        ]
    })"));
}

void expect_verbose_locations(std::string_view schema_text, std::string_view instance,
                              std::string_view expected) {
    const auto verbose =
        report(schema_text, instance, js::output_format::verbose, js::collect::everything);
    boost::json::array locations;
    for (const auto& item : verbose.at("errors").as_array()) {
        locations.push_back(item.at("keywordLocation"));
    }
    BOOST_TEST_EQ(boost::json::value(std::move(locations)), boost::json::parse(expected));
}

void verbose_keeps_evaluation_order() {
    expect_verbose_locations(R"({"properties": {"x": true}, "required": ["z"]})", R"({"x": 1})",
                             R"(["/properties", "/required"])");
    // No properties child runs here, so the annotation and the error share a unit position.
    expect_verbose_locations(R"({"properties": {}, "required": ["z"]})", R"({"x": 1})",
                             R"(["/properties", "/required"])");
    expect_verbose_locations(R"({"type": "string", "title": "T"})", "1", R"(["/type", "/title"])");
    // The failing anyOf causes a second evaluation. The report follows that run's order.
    expect_verbose_locations(R"({"properties": {}, "required": ["z"], "anyOf": [false, false]})",
                             R"({"x": 1})", R"(["/properties", "/required", "/anyOf"])");
}

void expect_location(const boost::json::value& value, std::string_view pointer,
                     std::string_view expected) {
    boost::system::error_code ec;
    const auto* found = value.find_pointer(pointer, ec);
    if (BOOST_TEST(found != nullptr)) {
        BOOST_TEST_EQ(*found, boost::json::value(expected));
    }
}

void hierarchy_groups_interleaved_subschemas() {
    const auto detailed = report(R"({
        "properties": {
            "a": {"type": "string"},
            "b": {"type": "string"}
        },
        "patternProperties": {
            "^[ab]$": {"minimum": 2}
        }
    })",
                                 R"({"a": 1, "b": 1})", js::output_format::detailed);
    expect_location(detailed, "/errors/0/keywordLocation", "/properties");
    expect_location(detailed, "/errors/0/errors/0/instanceLocation", "/a");
    expect_location(detailed, "/errors/0/errors/1/instanceLocation", "/b");
    expect_location(detailed, "/errors/1/keywordLocation", "/patternProperties");
    expect_location(detailed, "/errors/1/errors/0/instanceLocation", "/a");
    expect_location(detailed, "/errors/1/errors/1/instanceLocation", "/b");
}

void verbose_keeps_reference_and_target_locations() {
    const auto verbose = report(R"({
        "$id": "https://example.com/root",
        "$defs": {
            "n": {
                "$id": "https://example.com/target",
                "type": "integer"
            }
        },
        "$ref": "https://example.com/target"
    })",
                                "1", js::output_format::verbose, js::collect::everything);
    expect_location(verbose, "/annotations/0/keywordLocation", "/$ref");
    expect_location(verbose, "/annotations/0/absoluteKeywordLocation",
                    "https://example.com/root#/$ref");
    expect_location(verbose, "/annotations/0/annotations/0/absoluteKeywordLocation",
                    "https://example.com/target#");
    expect_location(verbose, "/annotations/0/annotations/0/annotations/0/keywordLocation",
                    "/$ref/type");
    expect_location(verbose, "/annotations/0/annotations/0/annotations/0/absoluteKeywordLocation",
                    "https://example.com/target#/type");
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
    detailed_groups_failing_branches_by_applicator();
    verbose_keeps_passing_assertions();
    verbose_keeps_the_failed_branches();
    verbose_keeps_evaluation_order();
    hierarchy_groups_interleaved_subschemas();
    verbose_keeps_reference_and_target_locations();
    a_report_lives_in_the_storage_given();
    return boost::report_errors();
}
