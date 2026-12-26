// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Draft 4 loaded: what it shares with drafts 6 and 7, and what is its own, `id`, no boolean schemas
// but in two keywords, bounds with a flag, and integers and counts by how they are written.

#include <webcpp/json_schema.hpp>

#include "loader_drafts.hpp"

#include <boost/core/lightweight_test.hpp>

#include <string>
#include <string_view>
#include <variant>

namespace {

namespace test = webcpp::test;
namespace js = webcpp::json_schema;
namespace ir = js::ir;
using k = ir::keyword_kind;

constexpr js::dialect draft4 = js::dialect::draft4;

ir::node_kind kind_of(const ir::document& d, k keyword) {
    return d.at(std::get<ir::subschema>(test::find(d, keyword)->data).schema).kind;
}

void booleans_are_no_schemas() {
    const auto no_schema = [](std::string_view where) {
        return test::refusal(js::errc::not_a_schema, where, "");
    };
    BOOST_TEST_EQ(test::refused(draft4, "true"), no_schema(""));
    BOOST_TEST_EQ(test::refused(draft4, R"({"not": false})"), no_schema("/not"));
    BOOST_TEST_EQ(test::refused(draft4, R"({"items": [true]})"), no_schema("/items/0"));
    BOOST_TEST_EQ(test::refused(draft4, R"({"properties": {"additionalProperties": true}})"),
                  no_schema("/properties/additionalProperties"));
    // A pointer into an unknown keyword reaches a schema as any other.
    BOOST_TEST_EQ(test::refused(draft4, R"({"allOf": [{"$ref": "#/x"}], "x": true})"),
                  no_schema("/x"));
}

// Its meta-schema has a boolean or a schema in these two.
void two_keywords_take_booleans() {
    const auto d = test::loaded(
        draft4, R"({"additionalProperties": false, "items": [{}], "additionalItems": true})");
    BOOST_TEST(kind_of(d, k::additional_properties) == ir::node_kind::never_valid);
    BOOST_TEST(kind_of(d, k::items) == ir::node_kind::always_valid);
    BOOST_TEST_EQ(test::name_of(d, k::items), "additionalItems");
    const auto schemas = test::loaded(draft4, R"({"additionalProperties": {"minimum": 1}})");
    BOOST_TEST(kind_of(schemas, k::additional_properties) == ir::node_kind::object);
    BOOST_TEST_EQ(test::refused(draft4, R"({"additionalProperties": 1})"),
                  test::refusal(js::errc::not_a_schema, "/additionalProperties", ""));
}

// They are no schemas for that: a reference to one is refused, whichever of the two is met first,
// and also where a `$ref` hides the keyword.
void a_reference_to_a_boolean() {
    for (const std::string_view text : {
             R"({"properties": {"a": {"$ref": "#/definitions/x/additionalProperties"},
                                "b": {"$ref": "#/definitions/x"}},
                 "definitions": {"x": {"additionalProperties": false}}})",
             R"({"properties": {"a": {"$ref": "#/definitions/x"},
                                "b": {"$ref": "#/definitions/x/additionalProperties"}},
                 "definitions": {"x": {"additionalProperties": false}}})",
             R"({"properties": {"a": {"$ref": "#/definitions/x/additionalProperties"},
                                "b": {"$ref": "#/definitions/x"}},
                 "definitions": {"x": {"additionalProperties": false, "$ref": "#/definitions/y"},
                                 "y": {}}})",
             R"({"properties": {"a": {"$ref": "#/definitions/x"},
                                "b": {"$ref": "#/definitions/x/additionalProperties"}},
                 "definitions": {"x": {"additionalProperties": false, "$ref": "#/definitions/y"},
                                 "y": {}}})",
         }) {
        BOOST_TEST_EQ(
            test::refused(draft4, text),
            test::refusal(js::errc::not_a_schema, "/definitions/x/additionalProperties", ""));
    }
    // what a `$ref` hides, whose schema a pointer reached first
    constexpr std::string_view hidden = R"({
        "properties": {"a": {"$ref": "#/definitions/p/properties/x"},
                       "b": {"$ref": "#/definitions/p/properties/x/additionalItems"}},
        "definitions": {"p": {"$ref": "#/definitions/y",
                              "properties": {"x": {"additionalItems": false}}},
                        "y": {}}
    })";
    BOOST_TEST_EQ(
        test::refused(draft4, hidden),
        test::refusal(js::errc::not_a_schema, "/definitions/p/properties/x/additionalItems", ""));
    BOOST_TEST_EQ(
        test::refused(draft4, R"({"additionalItems": true, "not": {"$ref": "#/additionalItems"}})"),
        test::refusal(js::errc::not_a_schema, "/additionalItems", ""));
    // `{"not": {}}` is the schema that says it
    const auto written = test::loaded(
        draft4,
        R"({"additionalProperties": {"not": {}}, "not": {"$ref": "#/additionalProperties"}})");
    BOOST_TEST_EQ(written.resources().size(), 1U);
}

// A bound with `"exclusiveMaximum": true` beside it is exclusive, in either order; the flag is
// inert.
void bounds_with_a_flag() {
    for (const std::string_view text : {
             R"({"maximum": 3, "exclusiveMaximum": true})",
             R"({"exclusiveMaximum": true, "maximum": 3})",
         }) {
        const auto d = test::loaded(draft4, text);
        BOOST_TEST_EQ(test::name_of(d, k::exclusive_maximum), "maximum");
        BOOST_TEST_EQ(test::name_of(d, k::maximum), "none");
        BOOST_TEST_EQ(test::name_of(d, k::ignored), "exclusiveMaximum");
    }
    const auto off = test::loaded(draft4, R"({"minimum": 3, "exclusiveMinimum": false})");
    BOOST_TEST_EQ(test::name_of(off, k::minimum), "minimum");
    BOOST_TEST_EQ(test::name_of(off, k::exclusive_minimum), "none");
    BOOST_TEST_EQ(test::name_of(off, k::ignored), "exclusiveMinimum");
    const auto on = test::loaded(draft4, R"({"minimum": 3, "exclusiveMinimum": true})");
    BOOST_TEST_EQ(test::name_of(on, k::exclusive_minimum), "minimum");
    const auto other = test::loaded(draft4, R"({"minimum": 3, "exclusiveMaximum": true})");
    BOOST_TEST_EQ(test::name_of(other, k::minimum), "minimum");
    BOOST_TEST_EQ(test::name_of(other, k::ignored), "exclusiveMaximum");
    BOOST_TEST_EQ(
        test::refused(draft4, R"({"exclusiveMaximum": 3})"),
        test::refusal(js::errc::invalid_keyword_value, "/exclusiveMaximum", "exclusiveMaximum"));
}

// `1.0` is no integer in draft 4, in an instance or in the schema's own counts.
void integers_as_written() {
    const auto d = test::loaded(draft4, R"({"type": "integer"})");
    BOOST_TEST(!std::get<ir::types>(test::find(d, k::type)->data).integer_by_value);
    // Without `integer` a type is the one every dialect has.
    const auto other = test::loaded(draft4, R"({"type": ["string", "number"]})");
    BOOST_TEST(std::get<ir::types>(test::find(other, k::type)->data).integer_by_value);
    BOOST_TEST_EQ(test::refused(draft4, R"({"maxLength": 2.0})"),
                  test::refusal(js::errc::invalid_keyword_value, "/maxLength", "maxLength"));
    BOOST_TEST_EQ(test::refused(draft4, R"({"maxLength": 2, "maxItems": 1e30})"), "ok");
}

// A list of names has one, as the draft's meta-schema asks.
void lists_of_names() {
    BOOST_TEST_EQ(test::refused(draft4, R"({"required": []})"),
                  test::refusal(js::errc::invalid_keyword_value, "/required", "required"));
    BOOST_TEST_EQ(test::refused(draft4, R"({"dependencies": {"a": []}})"),
                  test::refusal(js::errc::invalid_keyword_value, "/dependencies", "dependencies"));
    BOOST_TEST_EQ(test::refused(js::dialect::draft6, R"({"required": []})"), "ok");
}

void what_draft4_lacks() {
    for (const char* keyword :
         {"const", "contains", "propertyNames", "examples", "if", "$comment"}) {
        const auto d = test::loaded(draft4, std::string(R"({")") + keyword + R"(": "x"})");
        BOOST_TEST_EQ(test::name_of(d, k::ignored), keyword);
    }
    BOOST_TEST_EQ(js::detail::dialect_machinery<js::draft4>::keywords().size(), 32U);
}

// `$id` means nothing in draft 4: loaded without the shared cases' spelling, it opens no resource.
void a_later_id_is_inert() {
    const auto d = test::drafts.load(boost::json::parse(R"({"items": {"$id": "http://o/a"}})"),
                                     {.default_dialect = draft4});
    if (BOOST_TEST(d.has_value())) {
        BOOST_TEST_EQ(d->resources().size(), 1U);
        const ir::node_id items = std::get<ir::subschema>(test::find(*d, k::items)->data).schema;
        BOOST_TEST(d->find(items, k::ignored) != nullptr);
    }
}

}  // namespace

int main() {
    test::drafts_4_to_7(draft4);
    test::schema_uri_spellings(draft4, "http://json-schema.org/draft-04/schema",
                               "http://json-schema.org/draft-03/schema#");
    booleans_are_no_schemas();
    two_keywords_take_booleans();
    a_reference_to_a_boolean();
    bounds_with_a_flag();
    integers_as_written();
    lists_of_names();
    what_draft4_lacks();
    a_later_id_is_inert();
    return boost::report_errors();
}
