// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What drafts 7 and 6 mean at run time where 2020-12 means something else: a verdict for each rule
// that the loader's tests pin as a form.

#include <webcpp/json_schema.hpp>

#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <string_view>

namespace js = webcpp::json_schema;

namespace {

constexpr js::dialect draft6 = js::dialect::draft6;
constexpr js::dialect draft7 = js::dialect::draft7;
constexpr js::dialect draft2020 = js::dialect::draft2020_12;

const js::validator validator;

bool valid(js::dialect d, std::string_view schema, std::string_view instance) {
    const auto compiled = validator.compile(boost::json::parse(schema), {.default_dialect = d});
    webcpp::test::require(BOOST_TEST(compiled.has_value()));
    return compiled->is_valid(boost::json::parse(instance));
}

// What stands beside a `$ref` asserts nothing.
void siblings_of_a_reference() {
    constexpr std::string_view schema = R"({"$ref": "#/definitions/a", "minimum": 5,
        "definitions": {"a": {"type": "integer"}}})";
    for (const js::dialect d : {draft7, draft6}) {
        BOOST_TEST(valid(d, schema, "1"));
        BOOST_TEST(!valid(d, schema, R"("a")"));
    }
    BOOST_TEST(!valid(draft2020, schema, "1"));
}

// An `$id` beside a `$ref` does not move its base: `foo.json` is the one under `base/`.
void an_id_beside_a_reference() {
    constexpr std::string_view schema = R"({
        "$id": "http://example.com/base/",
        "definitions": {
            "outer": {"$id": "http://example.com/foo.json", "type": "string"},
            "inner": {"$id": "foo.json", "type": "number"}
        },
        "allOf": [{"$id": "http://example.com/", "$ref": "foo.json"}]
    })";
    for (const js::dialect d : {draft7, draft6}) {
        BOOST_TEST(valid(d, schema, "1"));
        BOOST_TEST(!valid(d, schema, R"("a")"));
    }
    BOOST_TEST(!valid(draft2020, schema, "1"));
    BOOST_TEST(valid(draft2020, schema, R"("a")"));
}

// An `$id` that is a fragment names its schema.
void an_id_that_is_an_anchor() {
    constexpr std::string_view schema = R"({"allOf": [{"$ref": "#s"}],
        "definitions": {"a": {"$id": "#s", "type": "string"}}})";
    for (const js::dialect d : {draft7, draft6}) {
        BOOST_TEST(valid(d, schema, R"("a")"));
        BOOST_TEST(!valid(d, schema, "1"));
    }
}

// `dependencies` holds names and schemas together.
void dependencies() {
    constexpr std::string_view schema =
        R"({"dependencies": {"a": ["b"], "c": {"required": ["d"]}, "e": false}})";
    for (const js::dialect d : {draft7, draft6}) {
        BOOST_TEST(!valid(d, schema, R"({"a": 1})"));
        BOOST_TEST(!valid(d, schema, R"({"c": 1})"));
        BOOST_TEST(!valid(d, schema, R"({"e": 1})"));
        BOOST_TEST(valid(d, schema, R"({"a": 1, "b": 2, "c": 3, "d": 4})"));
        BOOST_TEST(valid(d, schema, R"({"b": 1})"));
    }
}

// An array `items` is a schema for each place, and `additionalItems` for the places after it; with
// a schema `items`, `additionalItems` says nothing.
void items_by_place() {
    constexpr std::string_view places =
        R"({"items": [{"type": "string"}], "additionalItems": {"type": "null"}})";
    constexpr std::string_view every = R"({"items": {"type": "string"}, "additionalItems": false})";
    for (const js::dialect d : {draft7, draft6}) {
        BOOST_TEST(valid(d, places, R"(["a", null])"));
        BOOST_TEST(!valid(d, places, R"([null])"));
        BOOST_TEST(!valid(d, places, R"(["a", "a"])"));
        BOOST_TEST(valid(d, every, R"(["a", "a"])"));
    }
}

// `1.0` is an integer, by its value.
void integers() {
    for (const js::dialect d : {draft7, draft6}) {
        BOOST_TEST(valid(d, R"({"type": "integer"})", "1.0"));
        BOOST_TEST(!valid(d, R"({"type": "integer"})", "1.5"));
    }
}

// `if` came with draft 7.
void conditions() {
    constexpr std::string_view schema = R"({"if": {"type": "string"}, "then": false})";
    BOOST_TEST(!valid(draft7, schema, R"("a")"));
    BOOST_TEST(valid(draft7, schema, "1"));
    BOOST_TEST(valid(draft6, schema, R"("a")"));
}

// What came with 2019-09 asserts nothing, and a `contains` is satisfied by one item.
void what_came_later() {
    for (const js::dialect d : {draft7, draft6}) {
        BOOST_TEST(valid(d, R"({"dependentRequired": {"a": ["b"]}})", R"({"a": 1})"));
        BOOST_TEST(valid(d, R"({"prefixItems": [false]})", "[1]"));
        BOOST_TEST(valid(d, R"({"unevaluatedProperties": false})", R"({"a": 1})"));
        BOOST_TEST(valid(d, R"({"contains": {"const": 1}, "minContains": 2})", "[1]"));
        BOOST_TEST(!valid(d, R"({"contains": {"const": 1}, "minContains": 0})", "[]"));
    }
}

}  // namespace

int main() {
    siblings_of_a_reference();
    an_id_beside_a_reference();
    an_id_that_is_an_anchor();
    dependencies();
    items_by_place();
    integers();
    conditions();
    what_came_later();
    return boost::report_errors();
}
