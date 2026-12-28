// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// OpenAPI 3.0's Schema Object loaded: the keywords of draft 4 it keeps, `nullable`, its own
// annotations, and the refusal of every name it does not list; what checks it, a definition of the
// schema of a whole OpenAPI document; and the schemas that references reach in such a document.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"
#include "loader_drafts.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <array>
#include <cstddef>
#include <memory_resource>
#include <string>
#include <string_view>
#include <utility>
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
    // a boolean there is no schema, so that no reference may name it
    BOOST_TEST_EQ(test::refused(openapi, R"({"additionalProperties": false,
                                             "not": {"$ref": "#/additionalProperties"}})"),
                  test::refusal(js::errc::not_a_schema, "/additionalProperties", ""));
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

// A whole document whose components are `schemas`, a JSON object, and whose paths are no schema.
std::string api_of(std::string_view schemas) {
    return R"({"openapi": "3.0.3", "info": {"title": "T", "version": "1"},
        "paths": {"/a": {"get": {"responses": {"200": {"description": "", "content":
            {"application/json": {"schema": {"type": "string", "maxLength": 2}}}}}}}},
        "components": {"schemas": )" +
           std::string(schemas) + "}}";
}

// The registry's `urn:api`, with the exact numbers of its text.
js::registry holding(std::string_view document) {
    js::registry registry;
    const auto parsed = js::parse(document);
    test::require(BOOST_TEST(parsed.has_value()));
    BOOST_TEST(registry.add("urn:api", *parsed).has_value());
    return registry;
}

std::string referring_to(std::string_view uri) {
    return R"({"$ref": ")" + std::string(uri) + R"("})";
}

std::string into(std::string_view schema) {
    return referring_to("urn:api#/components/schemas/" + std::string(schema));
}

// What refuses `schema`, OpenAPI 3.0's, which refers into the whole document `document`: "ok" when
// nothing does.
std::string answer_with(std::string_view document, std::string_view schema, bool checked = true) {
    js::registry registry = holding(document);
    return compiled_by(
        test::drafts, schema,
        {.registry = &registry, .default_dialect = openapi, .validate_schema = checked});
}

js::schema compiled_with(js::registry& registry, std::string_view schema,
                         js::dialect dialect = openapi) {
    auto compiled = test::drafts.compile(
        boost::json::parse(schema),
        {.registry = &registry, .default_dialect = dialect, .validate_schema = false});
    test::require(BOOST_TEST(compiled.has_value()));
    return *std::move(compiled);
}

bool accepts(const js::schema& schema, std::string_view instance) {
    return schema.is_valid(boost::json::parse(instance));
}

// A pointer into a whole document names a Schema Object, whose own references resolve in it. The
// document is one resource, whose root says nothing.
void a_schema_of_a_whole_document() {
    const std::string document = api_of(R"({
        "a": {"type": "object", "properties": {"b": {"$ref": "#/components/schemas/b"}}},
        "b": {"type": "string", "nullable": true, "minLength": 2}})");
    BOOST_TEST_EQ(answer_with(document, into("a")), "ok");
    js::registry registry = holding(document);
    const js::schema schema = compiled_with(registry, into("a"));
    BOOST_TEST(accepts(schema, R"({"b": "xy"})"));
    BOOST_TEST(accepts(schema, R"({"b": null})"));
    BOOST_TEST(!accepts(schema, R"({"b": "x"})"));
    BOOST_TEST(!accepts(schema, "1"));

    const ir::document& d = schema.ir();
    BOOST_TEST(d.check().has_value());
    test::require(BOOST_TEST_EQ(d.resources().size(), 2U));
    const ir::resource& whole = d.resources()[1];
    BOOST_TEST_EQ(d.string(whole.uri), "urn:api");
    BOOST_TEST(whole.source_dialect == openapi);
    BOOST_TEST(d.keywords(whole.root).empty());
    std::string at;
    d.write_pointer(d.at(test::target_of(d)).pointer, at);
    BOOST_TEST_EQ(at, "/components/schemas/a");

    // any place of the document that holds one, spelled as a URI spells it
    const js::schema response =
        compiled_with(registry, referring_to("urn:api#/paths/~1a/get/responses/200/content/"
                                             "application~1json/schema"));
    BOOST_TEST(accepts(response, R"("ab")"));
    BOOST_TEST(!accepts(response, R"("abc")"));
    BOOST_TEST(accepts(compiled_with(registry, referring_to("urn:api#/components%2Fschemas/b")),
                       R"("xy")"));
}

// A Reference Object leads on, a cycle ends, and a schema two others share is read once.
void references_inside_a_whole_document() {
    const std::string document = api_of(R"({
        "alias": {"$ref": "#/components/schemas/again"},
        "again": {"$ref": "urn:api#/components/schemas/list"},
        "list": {"type": "object", "required": ["value"], "properties": {
            "value": {"$ref": "#/components/schemas/leaf"},
            "next": {"$ref": "#/components/schemas/alias"}}},
        "leaf": {"type": "integer"},
        "pair": {"type": "object", "properties": {
            "x": {"$ref": "#/components/schemas/leaf"},
            "y": {"$ref": "#/components/schemas/leaf"}}}})");
    BOOST_TEST_EQ(answer_with(document, into("alias")), "ok");
    js::registry registry = holding(document);
    const js::schema list = compiled_with(registry, into("alias"));
    BOOST_TEST(accepts(list, R"({"value": 1, "next": {"value": 2}})"));
    BOOST_TEST(!accepts(list, R"({"value": 1, "next": {"value": "2"}})"));
    BOOST_TEST(!accepts(list, R"({"value": 1, "next": {}})"));

    const js::schema shared =
        compiled_with(registry, R"({"allOf": [{"$ref": "urn:api#/components/schemas/pair"},
                                {"$ref": "urn:api#/components/schemas/leaf"},
                                {"$ref": "urn:api#/components/schemas/pair"}]})");
    // the root and its three, the document's root, `pair` and its two, and `leaf`
    const ir::document& read = shared.ir();
    BOOST_TEST_EQ(read.size(), 9U);
    BOOST_TEST_EQ(read.resources().size(), 2U);

    const std::string ring = api_of(R"({"a": {"$ref": "#/components/schemas/b"},
                   "b": {"$ref": "#/components/schemas/a"}})");
    BOOST_TEST(answer_with(ring, into("a"))
                   .starts_with(js::make_error_code(js::errc::reference_cycle).message()));
}

// A schema inside one that a reference reached, and the other way round.
void nested_schemas_of_a_whole_document() {
    const std::string document = api_of(R"({"a": {"type": "object", "properties": {
        "in": {"type": "string", "maxLength": 1}}}})");
    for (const std::string_view schema : {
             R"({"properties": {"p": {"$ref": "urn:api#/components/schemas/a"},
                                "q": {"$ref": "urn:api#/components/schemas/a/properties/in"}}})",
             R"({"properties": {"q": {"$ref": "urn:api#/components/schemas/a/properties/in"},
                                "p": {"$ref": "urn:api#/components/schemas/a"}}})",
         }) {
        BOOST_TEST_EQ(answer_with(document, schema), "ok");
        js::registry registry = holding(document);
        const js::schema both = compiled_with(registry, schema);
        const ir::document& read = both.ir();
        BOOST_TEST(read.check().has_value());
        BOOST_TEST(accepts(both, R"({"p": {"in": "x"}, "q": "x"})"));
        BOOST_TEST(!accepts(both, R"({"p": {"in": "xy"}})"));
        BOOST_TEST(!accepts(both, R"({"q": "xy"})"));
    }
}

// A fault is at its place in the document, whichever step finds it.
void faults_in_a_whole_document() {
    const std::string document = api_of(R"({
        "a": {"maxLength": -1},
        "b": {"not": {"$ref": "#/components/schemas/a"}},
        "c d": {"properties": {"x": {"type": "null"}}},
        "name": {"const": 1},
        "nothing": {"$ref": "#/components/schemas/none"},
        "text": "a",
        "pattern": {"pattern": "("},
        "deep": {"maximum": 1e999999999999}})");
    constexpr std::string_view a = "urn:api#/components/schemas/a/maxLength";
    BOOST_TEST_EQ(answer_with(document, into("a")), violation(a, "minimum"));
    BOOST_TEST_EQ(answer_with(document, into("b")), violation(a, "minimum"));
    BOOST_TEST_EQ(answer_with(document, into("a"), false),
                  test::refusal(js::errc::invalid_keyword_value, a, "maxLength"));
    BOOST_TEST_EQ(answer_with(document, into("c%20d")),
                  violation("urn:api#/components/schemas/c%20d/properties/x/type", "enum"));
    BOOST_TEST_EQ(answer_with(document, into("name")),
                  violation("urn:api#/components/schemas/name/const", ""));
    BOOST_TEST_EQ(answer_with(document, into("name"), false),
                  unknown("urn:api#/components/schemas/name/const", "const"));
    BOOST_TEST_EQ(answer_with(document, into("text")),
                  violation("urn:api#/components/schemas/text", "type"));
    BOOST_TEST_EQ(answer_with(document, into("text"), false),
                  test::refusal(js::errc::not_a_schema, "urn:api#/components/schemas/text", ""));
    BOOST_TEST_EQ(
        answer_with(document, into("pattern")),
        test::refusal(js::errc::invalid_regex, "urn:api#/components/schemas/pattern/pattern", "("));
    BOOST_TEST_EQ(answer_with(document, into("deep")),
                  test::refusal(js::errc::invalid_number,
                                "urn:api#/components/schemas/deep/maximum", "maximum"));
    // the check reads the numbers of the text, where the document has them
    const std::string numbers = api_of(R"({
        "tiny": {"properties": {"x": {"multipleOf": 1e-330}}},
        "vast": {"properties": {"x": {"multipleOf": 1e999999999999}}}})");
    BOOST_TEST_EQ(answer_with(numbers, into("tiny")), "ok");
    BOOST_TEST_EQ(
        answer_with(numbers, into("vast")),
        test::refusal(js::errc::invalid_number,
                      "urn:api#/components/schemas/vast/properties/x/multipleOf", "minimum"));
    // the map of the schemas is none
    BOOST_TEST_EQ(answer_with(document, referring_to("urn:api#/components/schemas"), false),
                  unknown("urn:api#/components/schemas/a", "a"));

    // a reference to nothing is the fault of what holds it
    BOOST_TEST_EQ(
        answer_with(document, into("none")),
        test::refusal(js::errc::invalid_json_pointer, "/$ref", "urn:api#/components/schemas/none"));
    BOOST_TEST_EQ(
        answer_with(document, into("nothing")),
        test::refusal(js::errc::invalid_json_pointer, "urn:api#/components/schemas/nothing/$ref",
                      "#/components/schemas/none"));
    BOOST_TEST_EQ(answer_with(document, referring_to("urn:api#a")),
                  test::refusal(js::errc::unresolvable_reference, "/$ref", "urn:api#a"));
}

// Each schema is checked when the first reference reaches it, and the document never is.
void each_schema_is_checked_once() {
    using traits = js::default_traits;
    js::registry registry = holding(api_of(R"({
        "a": {"not": {"$ref": "#/components/schemas/b"}},
        "b": {"items": {"$ref": "#/components/schemas/a"}, "not": {"type": "string"}},
        "c": {}})"));
    const js::compile_options options{.registry = &registry, .default_dialect = openapi};
    const std::array tables{js::detail::tables_of<js::openapi3_0>()};
    js::detail::dialect_finder<traits> finder(tables, options, {});
    std::string checked;
    const auto check = [&](const js::detail::checked_schema<traits>& schema) -> js::result<void> {
        checked += std::string(schema.uri) + '#' + std::string(schema.pointer) + ' ';
        return {};
    };
    const auto schema = boost::json::parse(
        R"({"allOf": [{"$ref": "urn:api#/components/schemas/a"},
                      {"$ref": "urn:api#/components/schemas/a"},
                      {"$ref": "urn:api#/components/schemas/b/not"},
                      {"$ref": "urn:api#/components/schemas/b"}]})");
    const auto document =
        js::detail::walker<traits>(finder, options, {}, js::detail::document_check<traits>(check))
            .run(schema, nullptr);
    BOOST_TEST(document.has_value());
    // `b/not` is reached before `b`, which `a` refers to and whose turn comes later
    BOOST_TEST_EQ(checked,
                  "# urn:api#/components/schemas/a urn:api#/components/schemas/b/not "
                  "urn:api#/components/schemas/b ");
}

// What no reference reaches is not read, whatever it holds.
void the_rest_of_a_whole_document() {
    const std::string document =
        api_of(R"({"a": {"type": "string"}, "b": {"maxLength": -1}, "c": {"$ref": "urn:none"}})");
    BOOST_TEST_EQ(answer_with(document, into("a")), "ok");
    BOOST_TEST_EQ(answer_with(document, into("a"), false), "ok");
}

// The document is no schema: neither a reference to its root nor a compile of it reads one.
void the_root_of_a_whole_document() {
    const std::string document = api_of(R"({"up": {"not": {"$ref": "#"}}})");
    for (const bool checked : {true, false}) {
        for (const std::string_view uri : {"urn:api", "urn:api#"}) {
            BOOST_TEST_EQ(answer_with(document, referring_to(uri), checked),
                          test::refusal(js::errc::not_a_schema, "/$ref", uri));
        }
        BOOST_TEST_EQ(
            answer_with(document, into("up"), checked),
            test::refusal(js::errc::not_a_schema, "urn:api#/components/schemas/up/not/$ref", "#"));
    }
    BOOST_TEST_EQ(answer_with(document, document), violation("/openapi", ""));
    BOOST_TEST_EQ(answer_with(document, document, false), unknown("/openapi", "openapi"));
}

// One the resolver answers is read the same, and asked for once; a relative reference is resolved
// against its URI.
void a_whole_document_of_the_resolver() {
    std::string asked;
    auto resolve =
        [&](std::string_view uri,
            const boost::json::storage_ptr& storage) -> boost::system::result<boost::json::value> {
        asked += std::string(uri) + ' ';
        std::string document = R"({"type": "boolean"})";
        if (uri == "http://o/v1/api.json") {
            document = api_of(R"({"b": {"type": "string"}, "a": {"properties": {
                "own": {"$ref": "#/components/schemas/b"},
                "far": {"$ref": "shared.json#/components/schemas/b"},
                "file": {"$ref": "b.json"}}}})");
        } else if (uri == "http://o/v1/shared.json") {
            document = api_of(R"({"b": {"type": "integer"}})");
        }
        return boost::json::parse(document, storage);
    };
    const auto schema = test::drafts.compile(
        boost::json::parse(referring_to("http://o/v1/api.json#/components/schemas/a")),
        {.resolver = js::resolver_ref(resolve), .default_dialect = openapi});
    test::require(BOOST_TEST(schema.has_value()));
    BOOST_TEST_EQ(asked, "http://o/v1/api.json http://o/v1/shared.json http://o/v1/b.json ");
    BOOST_TEST(accepts(*schema, R"({"own": "s", "far": 1, "file": true})"));
    BOOST_TEST(!accepts(*schema, R"({"own": 1})"));
    BOOST_TEST(!accepts(*schema, R"({"far": "s"})"));
    BOOST_TEST(!accepts(*schema, R"({"file": "s"})"));
}

// What the document says it is decides how its schemas are read, not the schema that refers to
// them; and a validator without OpenAPI 3.0 has no reading of them.
void a_whole_document_says_its_dialect() {
    js::registry registry =
        holding(api_of(R"({"a": {"type": "string", "nullable": true}, "b": {"const": 1}})"));
    const js::schema schema = compiled_with(registry, into("a"), js::dialect::draft2020_12);
    BOOST_TEST(accepts(schema, "null"));
    BOOST_TEST(schema.ir().resources()[0].source_dialect == js::dialect::draft2020_12);
    BOOST_TEST_EQ(compiled_by(test::drafts, into("b"),
                              {
                                  .registry = &registry,
                                  .default_dialect = js::dialect::draft7,
                                  .validate_schema = false,
                              }),
                  unknown("urn:api#/components/schemas/b/const", "const"));

    const js::validator_for<js::draft7> draft7_alone;
    BOOST_TEST_EQ(compiled_by(draft7_alone, into("a"), {.registry = &registry}),
                  test::refusal(js::errc::unknown_dialect, "urn:api#/openapi", "3.0.3"));
}

// `openapi` says what a document is only as `3.0.` and a patch: any other is a schema, which
// OpenAPI 3.0 refuses, and 2020-12, the dialect of OpenAPI 3.1's schemas, reads.
void other_documents_are_schemas() {
    for (const std::string_view version :
         {R"("3.1.0")", R"("3.0")", R"("3.00.1")", "3.0", "null"}) {
        const std::string document =
            R"({"openapi": )" + std::string(version) + R"(, "components": {"schemas": {"a": {}}}})";
        BOOST_TEST_EQ(answer_with(document, into("a")), violation("urn:api#/openapi", ""));
        BOOST_TEST_EQ(answer_with(document, into("a"), false),
                      unknown("urn:api#/openapi", "openapi"));
    }
    js::registry registry = holding(R"({"openapi": "3.1.0",
        "components": {"schemas": {"a": {"type": ["string", "null"]}}}})");
    const js::schema later = compiled_with(registry, into("a"), js::dialect::draft2020_12);
    BOOST_TEST(accepts(later, "null"));
    BOOST_TEST(!accepts(later, "1"));

    // Below a name that begins `x-`, a schema of any other document is only loaded, not checked.
    BOOST_TEST_EQ(
        answer_with("{}", R"({"properties": {"a": {"$ref": "#/x-b"}}, "x-b": {"const": 1}})"),
        unknown("/x-b/const", "const"));
    BOOST_TEST_EQ(answer_with(R"({"properties": {"openapi": {"type": "string"}}})",
                              referring_to("urn:api#/properties/openapi")),
                  "ok");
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
    a_schema_of_a_whole_document();
    references_inside_a_whole_document();
    nested_schemas_of_a_whole_document();
    faults_in_a_whole_document();
    each_schema_is_checked_once();
    the_rest_of_a_whole_document();
    the_root_of_a_whole_document();
    a_whole_document_of_the_resolver();
    a_whole_document_says_its_dialect();
    other_documents_are_schemas();
    the_registry_keeps_it();
    return boost::report_errors();
}
