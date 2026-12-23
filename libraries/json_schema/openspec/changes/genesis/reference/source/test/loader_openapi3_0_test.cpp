// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// OpenAPI 3.0's Schema Object loaded: the keywords of draft 4 it keeps, `nullable`, its own
// annotations, and the refusal of every name it does not list; and what checks it, a definition of
// the schema of a whole OpenAPI document.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"
#include "loader_drafts.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <cstddef>
#include <memory_resource>
#include <string>
#include <string_view>
#include <variant>

namespace {

namespace test = webcpp::test;
namespace js = webcpp::json_schema;
namespace ir = js::ir;
using k = ir::keyword_kind;

constexpr js::dialect openapi = js::dialect::openapi3_0;

std::string shape(std::string_view keyword) {
    return test::refusal(js::errc::invalid_keyword_value, "/" + std::string(keyword), keyword);
}

std::string unknown(std::string_view where, std::string_view keyword) {
    return test::refusal(js::errc::unknown_keyword, where, keyword);
}

ir::type_set types_of(const ir::document& d) {
    return std::get<ir::types>(test::find(d, k::type)->data).set;
}

// `nullable: true` beside `type` adds null, in either order; alone, or `false`, it says nothing.
void nullable() {
    for (const std::string_view text :
         {R"({"type": "string", "nullable": true})", R"({"nullable": true, "type": "string"})"}) {
        const auto d = test::loaded(openapi, text);
        BOOST_TEST_EQ(types_of(d).bits, ir::type_set::null | ir::type_set::string);
        BOOST_TEST_EQ(test::name_of(d, k::ignored), "nullable");
    }
    const auto alone = test::loaded(openapi, R"({"nullable": true})");
    BOOST_TEST_EQ(alone.keywords(alone.root()).size(), 1U);
    BOOST_TEST_EQ(test::name_of(alone, k::ignored), "nullable");
    const auto off = test::loaded(openapi, R"({"type": "integer", "nullable": false})");
    BOOST_TEST_EQ(types_of(off).bits, ir::type_set::integer + 0);
    BOOST_TEST_EQ(test::refused(openapi, R"({"nullable": 1})"), shape("nullable"));
}

// One type, by its name, and never null.
void one_type() {
    BOOST_TEST_EQ(test::refused(openapi, R"({"type": ["string", "null"]})"), shape("type"));
    BOOST_TEST_EQ(test::refused(openapi, R"({"type": ["string"]})"), shape("type"));
    BOOST_TEST_EQ(test::refused(openapi, R"({"type": "null"})"), shape("type"));
    const auto d = test::loaded(openapi, R"({"type": "integer"})");
    BOOST_TEST(std::get<ir::types>(test::find(d, k::type)->data).integer_by_value);
}

void annotations_and_extensions() {
    const auto d = test::loaded(openapi, R"({"discriminator": {"propertyName": "k"}, "example": 1,
        "xml": {"name": "a"}, "externalDocs": {"url": "https://example.com"}, "x-mine": [1],
        "deprecated": true, "readOnly": true, "writeOnly": false})");
    for (const k kind : {
             k::discriminator,
             k::example,
             k::xml,
             k::external_docs,
             k::unknown,
             k::deprecated,
             k::read_only,
             k::write_only,
         }) {
        BOOST_TEST_EQ(test::count(d, kind), 1U);
    }
    BOOST_TEST_EQ(test::name_of(d, k::unknown), "x-mine");
    for (const std::string_view object : {"discriminator", "xml", "externalDocs"}) {
        BOOST_TEST_EQ(test::refused(openapi, R"({")" + std::string(object) + R"(": 1})"),
                      shape(object));
    }
}

// The Schema Object lists its keywords, and a name that is not one is refused, wherever it is and
// whatever JSON Schema makes of it, unless the options say otherwise.
void other_names_are_refused() {
    for (const char* name : {
             "const",
             "patternProperties",
             "$defs",
             "definitions",
             "if",
             "$id",
             "id",
             "$anchor",
             "examples",
             "$comment",
             "additionalItems",
             "foo",
         }) {
        const std::string text = R"({")" + std::string(name) + R"(": {}})";
        BOOST_TEST_EQ(test::refused(openapi, text), unknown("/" + std::string(name), name));
        BOOST_TEST_EQ(test::refused(openapi, R"({"not": )" + text + "}"),
                      unknown("/not/" + std::string(name), name));
    }
    // No URI names its dialect, so nothing inside a schema of it does.
    BOOST_TEST_EQ(test::refused(openapi, R"({"not": {"$schema": "urn:a"}})"),
                  unknown("/not/$schema", "$schema"));
    // It has no id, by any name.
    BOOST_TEST_EQ(test::refused(openapi, R"({"not": {"": "http://o/a"}})"), unknown("/not/", ""));
    for (const auto option : {js::unknown_keywords::annotate, js::unknown_keywords::ignore}) {
        const auto d = test::load_as(openapi, R"({"not": {"": "http://o/a"}, "const": 1})",
                                     {.unknown = option});
        if (BOOST_TEST(d.has_value())) {
            const bool annotates = option == js::unknown_keywords::annotate;
            BOOST_TEST_EQ(test::name_of(*d, annotates ? k::unknown : k::ignored), "const");
            BOOST_TEST_EQ(d->resources().size(), 1U);
        }
    }
}

void booleans_and_arrays() {
    BOOST_TEST_EQ(test::refused(openapi, "true"), test::refusal(js::errc::not_a_schema, "", ""));
    BOOST_TEST_EQ(test::refused(openapi, R"({"not": true})"),
                  test::refusal(js::errc::not_a_schema, "/not", ""));
    BOOST_TEST_EQ(test::refused(openapi, R"({"items": [{}]})"),
                  test::refusal(js::errc::not_a_schema, "/items", ""));
    const auto closed = test::loaded(openapi, R"({"additionalProperties": false})");
    const ir::node_id rest =
        std::get<ir::subschema>(test::find(closed, k::additional_properties)->data).schema;
    BOOST_TEST(closed.at(rest).kind == ir::node_kind::never_valid);
}

void draft_4s_readings() {
    const auto hidden = test::loaded(openapi, R"({"$ref": "#/x", "minimum": "a", "x": {}})");
    BOOST_TEST_EQ(test::count(hidden, k::ignored), 2U);
    const auto bound = test::loaded(openapi, R"({"maximum": 3, "exclusiveMaximum": true})");
    BOOST_TEST_EQ(test::name_of(bound, k::exclusive_maximum), "maximum");
    BOOST_TEST_EQ(test::name_of(bound, k::ignored), "exclusiveMaximum");
    BOOST_TEST_EQ(test::refused(openapi, R"({"required": []})"), shape("required"));
    BOOST_TEST_EQ(test::refused(openapi, R"({"minItems": 1.0})"), shape("minItems"));
    BOOST_TEST_EQ(js::detail::dialect_machinery<js::openapi3_0>::keywords().size(), 36U);
}

template <class Validator>
std::string compiled_by(const Validator& validator, std::string_view text,
                        const js::compile_options& options) {
    const auto schema = validator.compile(boost::json::parse(text), options);
    if (schema) {
        return "ok";
    }
    const js::diagnostic fault = schema.error();
    return test::refusal(static_cast<js::errc>(fault.code.value()), fault.where, fault.what);
}

std::string violation(std::string_view where, std::string_view keyword) {
    return test::refusal(js::errc::meta_schema_violation, where, keyword);
}

// What checks a Schema Object is one definition of the bundled document, which is written in draft
// 4: a validator without draft 4 checks with it too.
void its_meta_schema() {
    const js::validator_for<js::openapi3_0> alone;
    const auto answer = [&](std::string_view text) { return compiled_by(alone, text, {}); };
    BOOST_TEST_EQ(answer(R"({"type": "string", "nullable": true, "x-a": 1})"), "ok");
    BOOST_TEST_EQ(answer(R"({"maxLength": -1})"), violation("/maxLength", "minimum"));
    BOOST_TEST_EQ(answer(R"({"type": "null"})"), violation("/type", "enum"));
    BOOST_TEST_EQ(answer(R"({"const": 1})"), violation("/const", ""));  // a schema that is `false`
    BOOST_TEST_EQ(answer(R"({"not": {"maxLength": -1}})"), violation("/not/maxLength", "minimum"));
    BOOST_TEST_EQ(answer("true"), violation("", "type"));
    // a Reference Object, at the root and below it
    BOOST_TEST_EQ(answer(R"({"properties": {"a": {"$ref": "#"}}})"), "ok");
    BOOST_TEST_EQ(answer(R"({"$ref": "#/x-b", "x-b": {"type": "string"}, "maxLength": -1})"), "ok");
    BOOST_TEST_EQ(answer(R"({"$ref": 1})"), shape("$ref"));
}

// An OpenAPI document holds schemas and is none: a reference into one is refused with it, by its
// first name that is no keyword, checked or not.
void a_whole_document_is_no_schema() {
    js::registry registry;
    BOOST_TEST(registry
                   .add("urn:api", boost::json::parse(R"({"openapi": "3.0.3", "components":
                       {"schemas": {"a": {"type": "string"}}}})"))
                   .has_value());
    constexpr std::string_view into = R"({"$ref": "urn:api#/components/schemas/a"})";
    BOOST_TEST_EQ(
        compiled_by(test::drafts, into, {.registry = &registry, .default_dialect = openapi}),
        violation("urn:api#/openapi", ""));
    BOOST_TEST_EQ(
        compiled_by(test::drafts, into,
                    {.registry = &registry, .default_dialect = openapi, .validate_schema = false}),
        unknown("urn:api#/openapi", "openapi"));
}

// The registry keeps it as it does the others.
void the_registry_keeps_it() {
    webcpp::test::counting_resource memory;
    js::registry registry{std::pmr::polymorphic_allocator<std::byte>(&memory)};
    const js::compile_options options{.registry = &registry, .default_dialect = openapi};
    BOOST_TEST_EQ(compiled_by(test::drafts, R"({"type": "string"})", options), "ok");
    const std::size_t after_first = memory.allocations;
    BOOST_TEST(after_first > 0);
    BOOST_TEST_EQ(compiled_by(test::drafts, R"({"maxLength": -1})", options),
                  violation("/maxLength", "minimum"));
    BOOST_TEST_EQ(memory.allocations, after_first);
}

}  // namespace

int main() {
    nullable();
    one_type();
    annotations_and_extensions();
    other_names_are_refused();
    booleans_and_arrays();
    draft_4s_readings();
    its_meta_schema();
    a_whole_document_is_no_schema();
    the_registry_keeps_it();
    return boost::report_errors();
}
