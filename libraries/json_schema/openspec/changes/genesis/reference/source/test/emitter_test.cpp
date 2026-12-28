// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The emitter: the forms of every keyword, the nodes it shares written once and referenced,
// cycles ended by references, the resources a schema reaches, the forms of each of the six
// dialects and the components of OpenAPI 3.0, what a target cannot express, a fixed order, and a
// round trip through the loader and ir::equivalent.

#include <webcpp/json_schema.hpp>

#include <webcpp/json_schema/detail/json/value_arena.hpp>

#include "counting_resource.hpp"
#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/monotonic_resource.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>
#include <boost/system/error_code.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace js = webcpp::json_schema;
namespace ir = js::ir;
using k = ir::keyword_kind;

namespace {

const js::validator_for<js::draft2020_12> validator;
const js::validator every_dialect;

// The options of a golden: no `$schema`, so that the text is the schema's alone.
const js::emit_options bare{.write_schema_keyword = false};

// The text of an emitted schema, "!" for a schema that cannot be written in the target, "error"
// for any other refusal.
std::string text_of(const js::result<js::emitted>& out) {
    if (!out) {
        return out.error().code == js::errc::unrepresentable ? "!" : "error";
    }
    return boost::json::serialize(out->schema);
}

std::string emitted_text(std::string_view source, const js::emit_options& options = bare) {
    const auto parsed = js::parse(source);
    if (!BOOST_TEST(parsed.has_value())) {
        return "parse failed";
    }
    const auto document = validator.load(*parsed);
    if (!BOOST_TEST(document.has_value())) {
        return "load failed";
    }
    return text_of(js::emit(*document, js::dialect::draft2020_12, options));
}

// A schema loaded, emitted, loaded again and compared: the round trip of the emitter and of
// ir::equivalent (spec 16.4), and the emitted text once more, which must not move.
void round_trips(std::string_view source) {
    const auto parsed = js::parse(source);
    if (!BOOST_TEST(parsed.has_value())) {
        return;
    }
    const auto document = validator.load(*parsed);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto first = js::emit(*document, js::dialect::draft2020_12);
    if (!BOOST_TEST(first.has_value())) {
        return;
    }
    const auto reloaded = validator.load(first->schema);
    if (!BOOST_TEST(reloaded.has_value())) {
        return;
    }
    BOOST_TEST(ir::equivalent(*document, document->root(), *reloaded, reloaded->root()));
    const auto second = js::emit(*reloaded, js::dialect::draft2020_12);
    BOOST_TEST_EQ(text_of(second), text_of(first));
}

// One 2020-12 schema each, written as it was.
constexpr auto forms = std::to_array<std::string_view>({
    R"({"prefixItems":[{"type":"string"}],"items":{"type":"integer"}})",
    R"({"exclusiveMaximum":3})",
    R"({"dependentRequired":{"a":["b"]},"dependentSchemas":{"c":{"required":["d"]}}})",
    R"({"type":["string","null"]})",
    R"({"type":"integer"})",
    R"({"type":["null","boolean","object","array","number","string","integer"]})",
    R"({"const":1})",
    R"({"unevaluatedProperties":false})",
    R"({"unevaluatedItems":{"type":"string"}})",
    R"({"properties":{"a":false,"b":true}})",
    R"({"if":{"type":"string"},"then":{"minLength":1},"else":{"maxLength":0}})",
    R"({"title":"T","x-note":1,"foo":2})",
    R"({"enum":[1,"a",null,{"k":[1,2]}]})",
    R"({"required":["b","a"],"minProperties":1,"maxProperties":3})",
    R"({"exclusiveMinimum":-2,"multipleOf":3})",
    R"({"maximum":18446744073709551615,"minimum":-9223372036854775808})",
    R"({"maxLength":3,"minLength":1,"pattern":"^a","format":"date"})",
    R"({"maxItems":3,"minItems":1,"uniqueItems":true})",
    R"({"contains":{},"minContains":0,"maxContains":2})",
    R"({"contentEncoding":"base64","contentMediaType":"image/png","contentSchema":{}})",
    R"({"$comment":"c","deprecated":true,"readOnly":true,"writeOnly":false})",
    R"({"examples":[1],"default":{"a":1},"description":"d"})",
    R"({"allOf":[true],"anyOf":[{},{}],"oneOf":[false],"not":{}})",
    R"({"patternProperties":{"^a":{"type":"string"}},"additionalProperties":false})",
    R"({"propertyNames":{"maxLength":2}})",
    "true",
    "false",
    "{}",
});

void keyword_forms() {
    for (const std::string_view form : forms) {
        BOOST_TEST_EQ(emitted_text(form), std::string(form));
        round_trips(form);
    }
}

// Boost.JSON writes a double its own way (0.5 as 5E-1), so a number is compared as a value.
void numbers_are_written_exactly() {
    const auto parsed = js::parse(R"({"minimum":0.5,"multipleOf":0.1,"maximum":1e300})");
    if (!BOOST_TEST(parsed.has_value())) {
        return;
    }
    const auto document = validator.load(*parsed);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out = js::emit(*document, js::dialect::draft2020_12, bare);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    BOOST_TEST(out->schema ==
               boost::json::parse(R"({"minimum":0.5,"multipleOf":0.1,"maximum":1e300})"));
    // the order of the keys is the document's
    const boost::json::object& written = out->schema.as_object();
    BOOST_TEST_EQ(written.begin()->key(), "minimum");
    // a number that no double holds is not written as one
    BOOST_TEST_EQ(emitted_text(R"({"minimum":1e350})"), "!");
    BOOST_TEST_EQ(emitted_text(R"({"minimum":4.940656458412465e-324})"), "!");
    round_trips(R"({"minimum":0.5,"multipleOf":0.1,"maximum":1e300})");
}

// A double that Boost.JSON's default parse reads one unit off the nearest is still written as
// the decimal its shortest text is, and reads back as the same schema.
void a_double_the_default_parse_misreads() {
    const boost::json::value source =
        boost::json::parse(R"({"exclusiveMaximum":972783798187987123879878123.18878137})");
    const auto document = validator.load(source);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out = js::emit(*document, js::dialect::draft2020_12, bare);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    BOOST_TEST_EQ(text_of(out), R"({"exclusiveMaximum":9.727837981879871E26})");
    const auto reloaded = validator.load(out->schema);
    if (!BOOST_TEST(reloaded.has_value())) {
        return;
    }
    BOOST_TEST(ir::equivalent(*document, document->root(), *reloaded, reloaded->root()));
}

void order_and_determinism() {
    BOOST_TEST_EQ(emitted_text(R"({"type":"object","$anchor":"a","$id":"urn:x"})"),
                  R"({"$id":"urn:x","$anchor":"a","type":"object"})");
    BOOST_TEST_EQ(emitted_text(R"({"type":"object","$dynamicAnchor":"a","$anchor":"b"})"),
                  R"({"$anchor":"b","$dynamicAnchor":"a","type":"object"})");
    const auto document = validator.load(boost::json::parse(R"({"type":"string"})"));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto once = js::emit(*document, js::dialect::draft2020_12);
    if (!BOOST_TEST(once.has_value())) {
        return;
    }
    const auto twice = js::emit(*document, js::dialect::draft2020_12);
    if (!BOOST_TEST(twice.has_value())) {
        return;
    }
    BOOST_TEST_EQ(boost::json::serialize(once->schema),
                  R"({"$schema":"https://json-schema.org/draft/2020-12/schema","type":"string"})");
    BOOST_TEST_EQ(boost::json::serialize(once->schema), boost::json::serialize(twice->schema));
    BOOST_TEST(once->components.empty());
}

constexpr std::string_view shared_property =
    R"({"properties":{"a":{"$ref":"#/properties/b"},"b":{"type":"integer"}}})";
constexpr std::string_view shared_property_emitted =
    R"({"properties":{"a":{"$ref":"#/$defs/__schema0"},"b":{"$ref":"#/$defs/__schema0"}},)"
    R"("$defs":{"__schema0":{"type":"integer"}}})";
constexpr std::string_view mutual =
    R"({"$defs":{"a":{"properties":{"b":{"$ref":"#/$defs/b"}}},)"
    R"("b":{"properties":{"a":{"$ref":"#/$defs/a"}}}},"$ref":"#/$defs/a"})";
constexpr std::string_view into_a_definition =
    R"({"items":{"$ref":"#/$defs/t/properties/p"},)"
    R"("$defs":{"t":{"properties":{"p":{"type":"string"}}}}})";
constexpr std::string_view into_a_definition_emitted =
    R"({"items":{"$ref":"#/$defs/__schema0"},)"
    R"("$defs":{"t":{"properties":{"p":{"$ref":"#/$defs/__schema0"}}},)"
    R"("__schema0":{"type":"string"}}})";
constexpr std::string_view nested_definition =
    R"({"properties":{"x":{"$defs":{"d":{"type":"string"}}},"y":{"$ref":"#/properties/x/$defs/d"}}})";
constexpr std::string_view odd_names =
    R"({"$defs":{"a b":{"type":"string"},"c/d":{"type":"integer"},"é":true},)"
    R"("properties":{"x":{"$ref":"#/$defs/a%20b"},"y":{"$ref":"#/$defs/c~1d"},)"
    R"("z":{"$ref":"#/$defs/%C3%A9"}}})";

void references_sharing_and_cycles() {
    constexpr std::string_view defined = R"({"$defs":{"a":{"type":"string"}},"$ref":"#/$defs/a"})";
    BOOST_TEST_EQ(emitted_text(defined), std::string(defined));
    BOOST_TEST_EQ(emitted_text(shared_property), std::string(shared_property_emitted));
    constexpr std::string_view self = R"({"properties":{"next":{"$ref":"#"}}})";
    BOOST_TEST_EQ(emitted_text(self), std::string(self));
    BOOST_TEST_EQ(emitted_text(R"({"$ref":"#"})"), R"({"$ref":"#"})");
    constexpr std::string_view dynamic = R"({"$dynamicAnchor":"n","items":{"$dynamicRef":"#n"}})";
    BOOST_TEST_EQ(emitted_text(dynamic), std::string(dynamic));
    BOOST_TEST_EQ(emitted_text(mutual), std::string(mutual));
    constexpr std::string_view chain =
        R"({"$defs":{"a":{"$ref":"#/$defs/b"},"b":{"type":"integer"}},"$ref":"#/$defs/a"})";
    BOOST_TEST_EQ(emitted_text(chain), std::string(chain));
    BOOST_TEST_EQ(emitted_text(into_a_definition), std::string(into_a_definition_emitted));
    BOOST_TEST_EQ(emitted_text(nested_definition), std::string(nested_definition));
    BOOST_TEST_EQ(emitted_text(odd_names), std::string(odd_names));
    // a name with a leading zero is another name than the number's
    BOOST_TEST_EQ(
        emitted_text(R"({"$defs":{"__schema00":true},"properties":{"a":{"$ref":"#/properties/b"},)"
                     R"("b":{"type":"integer"}}})"),
        R"({"$defs":{"__schema00":true,"__schema0":{"type":"integer"}},)"
        R"("properties":{"a":{"$ref":"#/$defs/__schema0"},"b":{"$ref":"#/$defs/__schema0"}}})");
    // a name the document has already is not taken twice
    BOOST_TEST_EQ(
        emitted_text(
            R"({"$defs":{"__schema0":true,"__schema2":true},"properties":{"a":{"$ref":"#/properties/b"},)"
            R"("b":{"type":"integer"},"c":{"$ref":"#/properties/d"},"d":{"type":"string"}}})"),
        R"({"$defs":{"__schema0":true,"__schema2":true,"__schema1":{"type":"integer"},)"
        R"("__schema3":{"type":"string"}},"properties":{"a":{"$ref":"#/$defs/__schema1"},)"
        R"("b":{"$ref":"#/$defs/__schema1"},"c":{"$ref":"#/$defs/__schema3"},)"
        R"("d":{"$ref":"#/$defs/__schema3"}}})");
    const auto sources = std::to_array<std::string_view>({
        defined,
        shared_property,
        self,
        dynamic,
        mutual,
        chain,
        into_a_definition,
        nested_definition,
        odd_names,
    });
    for (const std::string_view source : sources) {
        round_trips(source);
    }
}

[[nodiscard]] js::result<js::schema> compile_for_verdicts(const boost::json::value& source,
                                                          js::registry* registry = nullptr) {
    const js::compile_options options{
        .registry = registry,
#ifdef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS
        // The default regex policy refuses the bundled meta-schema's patterns in this build.
        .validate_schema = false,
#endif
    };
    return validator.compile(source, options);
}

void check_round_trip_verdict(const js::schema& original, const js::schema& reloaded,
                              std::string_view instance, bool expected) {
    const auto data = boost::json::parse(instance);
    for (const js::schema* schema : {&original, &reloaded}) {
        BOOST_TEST_EQ(schema->is_valid(data), expected);
        const auto outcome = schema->validate(data);
        if (BOOST_TEST(outcome.has_value())) {
            BOOST_TEST_EQ(outcome->valid(), expected);
        }
    }
}

void dynamic_reference_to_moved_subschema() {
    const auto source = boost::json::parse(R"({
        "properties": {
            "a": {"properties": {"nested /~": {"type": "string"}}},
            "b": {"$ref": "#/properties/a"},
            "c": {"$dynamicRef": "#/properties/a/properties/nested%20~1~0"}
        }
    })");
    const auto original = compile_for_verdicts(source);
    if (!BOOST_TEST(original.has_value())) {
        return;
    }
    const auto& document = original->ir();
    const auto written = js::emit(document, js::dialect::draft2020_12, bare);
    if (!BOOST_TEST(written.has_value())) {
        return;
    }
    const auto& schema = written->schema.as_object();
    const auto& properties = schema.at("properties").as_object();
    BOOST_TEST(
        properties.at("c") ==
        boost::json::parse(R"({"$dynamicRef":"#/$defs/__schema0/properties/nested%20~1~0"})"));
    const auto reloaded = compile_for_verdicts(written->schema);
    if (!BOOST_TEST(reloaded.has_value())) {
        return;
    }
    const auto& again = reloaded->ir();
    BOOST_TEST(ir::equivalent(document, document.root(), again, again.root()));
    check_round_trip_verdict(*original, *reloaded, R"({"c":"text"})", true);
    check_round_trip_verdict(*original, *reloaded, R"({"c":1})", false);
}

void dynamic_references_to_an_embedded_resource() {
    js::registry registry;
    const auto remote = boost::json::parse(R"({
        "$id": "urn:actual",
        "$defs": {
            "target": {
                "$anchor": "plain",
                "$dynamicAnchor": "n",
                "type": "string"
            }
        }
    })");
    if (!BOOST_TEST(registry.add("urn:alias", remote).has_value())) {
        return;
    }
    const auto source = boost::json::parse(R"({
        "$defs": {
            "override": {"$dynamicAnchor": "n", "type": "integer"},
            "other": {"$dynamicAnchor": "plain", "type": "integer"}
        },
        "properties": {
            "named": {"$dynamicRef": "urn:alias#%6E"},
            "pointer": {"$dynamicRef": "urn:alias#/$defs/target"},
            "plain": {"$dynamicRef": "urn:alias#plain"}
        }
    })");
    const auto original = compile_for_verdicts(source, &registry);
    if (!BOOST_TEST(original.has_value())) {
        return;
    }
    const auto& document = original->ir();
    const auto written = js::emit(document, js::dialect::draft2020_12, bare);
    if (!BOOST_TEST(written.has_value())) {
        return;
    }
    const auto& schema = written->schema.as_object();
    BOOST_TEST(schema.at("properties") == boost::json::parse(R"({
        "named": {"$dynamicRef": "urn:actual#n"},
        "pointer": {"$dynamicRef": "urn:actual#/$defs/target"},
        "plain": {"$dynamicRef": "urn:actual#plain"}
    })"));
    const auto reloaded = compile_for_verdicts(written->schema);
    if (!BOOST_TEST(reloaded.has_value())) {
        return;
    }
    const auto& again = reloaded->ir();
    BOOST_TEST(ir::equivalent(document, document.root(), again, again.root()));
    check_round_trip_verdict(*original, *reloaded, R"({"named":1,"pointer":"x","plain":"x"})",
                             true);
    check_round_trip_verdict(*original, *reloaded, R"({"named":"x"})", false);
    check_round_trip_verdict(*original, *reloaded, R"({"pointer":1})", false);
    check_round_trip_verdict(*original, *reloaded, R"({"plain":1})", false);
}

// A schema emitted into 2020-12 as `expected`: it loads again, without a registry, to the same
// graph, and keeps its verdicts on `accepted` and `rejected`.
void emits_and_reloads(const js::schema& original, std::string_view expected,
                       std::string_view accepted, std::string_view rejected) {
    const auto& document = original.ir();
    const auto written = js::emit(document, js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(text_of(written), expected);
    if (!written) {
        return;
    }
    const auto reloaded = compile_for_verdicts(written->schema);
    if (!BOOST_TEST(reloaded.has_value())) {
        return;
    }
    const auto& again = reloaded->ir();
    BOOST_TEST(ir::equivalent(document, document.root(), again, again.root()));
    check_round_trip_verdict(original, *reloaded, accepted, true);
    check_round_trip_verdict(original, *reloaded, rejected, false);
}

// A value inside an unknown keyword is written as a plain value, so what a reference reaches in it,
// by `$ref` or `$dynamicRef`, in the output's resource or in another, is written to a definition
// of the resource that holds it.
void references_into_an_unknown_keyword() {
    js::registry registry;
    const auto remote = boost::json::parse(R"({"x-hidden":{"type":"string"}})");
    if (!BOOST_TEST(registry.add("urn:r", remote).has_value())) {
        return;
    }
    const auto by_ref =
        compile_for_verdicts(boost::json::parse(R"({"$ref":"urn:r#/x-hidden"})"), &registry);
    if (BOOST_TEST(by_ref.has_value())) {
        emits_and_reloads(*by_ref,
                          R"({"$ref":"urn:r#/$defs/__schema0","$defs":{"__resource0":)"
                          R"({"$id":"urn:r","x-hidden":{"type":"string"},)"
                          R"("$defs":{"__schema0":{"type":"string"}}}}})",
                          R"("x")", "1");
        // OpenAPI 3.0 has it among the components
        const auto openapi = js::emit(by_ref->ir(), js::dialect::openapi3_0, bare);
        if (BOOST_TEST(openapi.has_value())) {
            BOOST_TEST_EQ(boost::json::serialize(openapi->schema),
                          R"({"$ref":"#/components/schemas/__schema0"})");
            BOOST_TEST_EQ(boost::json::serialize(openapi->components),
                          R"({"__schema0":{"type":"string"},)"
                          R"("__resource0":{"x-hidden":{"type":"string"}}})");
        }
    }
    const auto by_dynamic =
        compile_for_verdicts(boost::json::parse(R"({"$dynamicRef":"urn:r#/x-hidden"})"), &registry);
    if (BOOST_TEST(by_dynamic.has_value())) {
        emits_and_reloads(*by_dynamic,
                          R"({"$dynamicRef":"urn:r#/$defs/__schema0","$defs":{"__resource0":)"
                          R"({"$id":"urn:r","x-hidden":{"type":"string"},)"
                          R"("$defs":{"__schema0":{"type":"string"}}}}})",
                          R"("x")", "1");
    }
    // a resource nested in the same document
    const auto nested = compile_for_verdicts(
        boost::json::parse(R"({"properties":{"x":{"$id":"urn:b","x-hidden":{"type":"string"}}},)"
                           R"("$ref":"urn:b#/x-hidden"})"));
    if (BOOST_TEST(nested.has_value())) {
        emits_and_reloads(*nested,
                          R"({"properties":{"x":{"$id":"urn:b","x-hidden":{"type":"string"},)"
                          R"("$defs":{"__schema0":{"type":"string"}}}},)"
                          R"("$ref":"urn:b#/$defs/__schema0"})",
                          R"("x")", "1");
    }
    // the output's own resource
    const auto own = compile_for_verdicts(
        boost::json::parse(R"({"properties":{"a":{"x-hidden":{"type":"string"}},)"
                           R"("c":{"$ref":"#/properties/a/x-hidden"}}})"));
    if (BOOST_TEST(own.has_value())) {
        emits_and_reloads(*own,
                          R"({"properties":{"a":{"x-hidden":{"type":"string"}},)"
                          R"("c":{"$ref":"#/$defs/__schema0"}},)"
                          R"("$defs":{"__schema0":{"type":"string"}}})",
                          R"({"c":"x"})", R"({"c":1})");
    }
}

// A `$dynamicRef` into an unknown keyword reaches its schema by a JSON Pointer, never by an anchor,
// which a value there does not name: the schema is written as for a `$ref`, once, on its own.
void dynamic_reference_into_an_unknown_keyword() {
    const auto original = compile_for_verdicts(boost::json::parse(R"({
        "properties": {
            "a": {"x-hidden": {"type": "string"}},
            "b": {"$ref": "#/properties/a"},
            "c": {"$dynamicRef": "#/properties/a/x-hidden"}
        }
    })"));
    if (BOOST_TEST(original.has_value())) {
        emits_and_reloads(*original,
                          R"({"properties":{"a":{"$ref":"#/$defs/__schema0"},)"
                          R"("b":{"$ref":"#/$defs/__schema0"},)"
                          R"("c":{"$dynamicRef":"#/$defs/__schema1"}},)"
                          R"("$defs":{"__schema0":{"x-hidden":{"type":"string"}},)"
                          R"("__schema1":{"type":"string"}}})",
                          R"({"c":"x"})", R"({"c":1})");
    }
}

// What only a dynamic reference reaches is written to a definition, its own definitions with it,
// and a `$ref` into those follows it there, never to the root's of the same name; in either order
// of the two references.
void reference_into_what_only_a_dynamic_reference_reaches() {
    const auto dynamic_first = compile_for_verdicts(
        boost::json::parse(R"({"$defs":{"q":{"type":"integer"}},"properties":{)"
                           R"("a":{"x-hidden":{"$defs":{"q":{"type":"string"}}}},)"
                           R"("c":{"$dynamicRef":"#/properties/a/x-hidden"},)"
                           R"("d":{"$ref":"#/properties/a/x-hidden/$defs/q"}}})"));
    if (BOOST_TEST(dynamic_first.has_value())) {
        emits_and_reloads(*dynamic_first,
                          R"({"$defs":{"q":{"type":"integer"},)"
                          R"("__schema0":{"$defs":{"q":{"type":"string"}}}},"properties":{)"
                          R"("a":{"x-hidden":{"$defs":{"q":{"type":"string"}}}},)"
                          R"("c":{"$dynamicRef":"#/$defs/__schema0"},)"
                          R"("d":{"$ref":"#/$defs/__schema0/$defs/q"}}})",
                          R"({"c":1,"d":"x"})", R"({"d":1})");
    }
    const auto reference_first = compile_for_verdicts(
        boost::json::parse(R"({"$defs":{"q":{"type":"integer"}},"properties":{)"
                           R"("a":{"x-hidden":{"$defs":{"q":{"type":"string"}}}},)"
                           R"("d":{"$ref":"#/properties/a/x-hidden/$defs/q"},)"
                           R"("c":{"$dynamicRef":"#/properties/a/x-hidden"}}})"));
    if (BOOST_TEST(reference_first.has_value())) {
        emits_and_reloads(*reference_first,
                          R"({"$defs":{"q":{"type":"integer"},)"
                          R"("__schema0":{"$defs":{"q":{"type":"string"}}}},"properties":{)"
                          R"("a":{"x-hidden":{"$defs":{"q":{"type":"string"}}}},)"
                          R"("d":{"$ref":"#/$defs/__schema0/$defs/q"},)"
                          R"("c":{"$dynamicRef":"#/$defs/__schema0"}}})",
                          R"({"c":1,"d":"x"})", R"({"d":1})");
    }
}

constexpr std::string_view nested_resource =
    R"({"$id":"urn:a","properties":{"x":{"$id":"urn:b","type":"string"}}})";
constexpr std::string_view into_a_resource =
    R"({"$id":"urn:a","properties":{"x":{"$id":"urn:b","properties":{"p":{"type":"string"}}}},)"
    R"("items":{"$ref":"urn:b#/properties/p"}})";
constexpr std::string_view into_a_resource_emitted =
    R"({"$id":"urn:a","properties":{"x":{"$id":"urn:b",)"
    R"("properties":{"p":{"$ref":"#/$defs/__schema0"}},"$defs":{"__schema0":{"type":"string"}}}},)"
    R"("items":{"$ref":"urn:b#/$defs/__schema0"}})";

void shared_singleton_all_of() {
    constexpr std::string_view source =
        R"({"allOf":[{"type":"object"}],"properties":{"x":{"$ref":"#/allOf/0"}}})";
    BOOST_TEST_EQ(emitted_text(source), R"({"allOf":[{"$ref":"#/$defs/__schema0"}],)"
                                        R"("properties":{"x":{"$ref":"#/$defs/__schema0"}},)"
                                        R"("$defs":{"__schema0":{"type":"object"}}})");
    round_trips(source);
}

void boolean_definitions() {
    constexpr std::string_view source = R"({"properties":{"a":false,"b":{"$ref":"#/properties/a"},)"
                                        R"("c":true,"d":{"$ref":"#/properties/c"}}})";
    BOOST_TEST_EQ(
        emitted_text(source),
        R"({"properties":{"a":{"$ref":"#/$defs/__schema0"},)"
        R"("b":{"$ref":"#/$defs/__schema0"},"c":{"$ref":"#/$defs/__schema1"},)"
        R"("d":{"$ref":"#/$defs/__schema1"}},"$defs":{"__schema0":false,"__schema1":true}})");
    round_trips(source);
    const auto document = validator.load(boost::json::parse(source));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    BOOST_TEST_EQ(
        text_of(js::emit(*document, js::dialect::draft4, bare)),
        R"({"properties":{"a":{"$ref":"#/definitions/__schema0"},)"
        R"("b":{"$ref":"#/definitions/__schema0"},"c":{"$ref":"#/definitions/__schema1"},)"
        R"("d":{"$ref":"#/definitions/__schema1"}},"definitions":{"__schema0":{"not":{}},)"
        R"("__schema1":{}}})");
}

void embedded_boolean_resources() {
    js::registry registry;
    if (!BOOST_TEST(registry.add("urn:yes", boost::json::value(true)).has_value()) ||
        !BOOST_TEST(registry.add("urn:no", boost::json::value(false)).has_value())) {
        return;
    }
    const auto source =
        boost::json::parse(R"({"properties":{"a":{"$ref":"urn:yes"},"b":{"$ref":"urn:no"}}})");
    const auto original = compile_for_verdicts(source, &registry);
    if (BOOST_TEST(original.has_value())) {
        emits_and_reloads(*original,
                          R"({"properties":{"a":{"$ref":"urn:yes"},"b":{"$ref":"urn:no"}},)"
                          R"("$defs":{"__resource0":{"$id":"urn:yes","allOf":[true]},)"
                          R"("__resource1":{"$id":"urn:no","allOf":[false]}}})",
                          R"({"a":1})", R"({"b":1})");
    }
}

void resources() {
    BOOST_TEST_EQ(emitted_text(nested_resource), std::string(nested_resource));
    BOOST_TEST_EQ(emitted_text(into_a_resource), std::string(into_a_resource_emitted));
    round_trips(nested_resource);
    round_trips(into_a_resource);

    // Another document, reached through the registry, comes along under the definitions.
    js::registry registry;
    BOOST_TEST(registry.add("urn:ext", boost::json::parse(R"({"type":"integer"})")).has_value());
    BOOST_TEST(
        registry.add("urn:ext2", boost::json::parse(R"({"properties":{"p":{"type":"string"}}})"))
            .has_value());
    const js::compile_options with_registry{.registry = &registry};
    const auto whole = validator.load(boost::json::parse(R"({"$ref":"urn:ext"})"), with_registry);
    if (!BOOST_TEST(whole.has_value())) {
        return;
    }
    BOOST_TEST_EQ(
        text_of(js::emit(*whole, js::dialect::draft2020_12, bare)),
        R"({"$ref":"urn:ext","$defs":{"__resource0":{"$id":"urn:ext","type":"integer"}}})");
    const auto inside =
        validator.load(boost::json::parse(R"({"$ref":"urn:ext2#/properties/p"})"), with_registry);
    if (!BOOST_TEST(inside.has_value())) {
        return;
    }
    BOOST_TEST_EQ(text_of(js::emit(*inside, js::dialect::draft2020_12, bare)),
                  R"({"$ref":"urn:ext2#/$defs/__schema0","$defs":{"__resource0":{"$id":"urn:ext2",)"
                  R"("properties":{"p":{"$ref":"#/$defs/__schema0"}},)"
                  R"("$defs":{"__schema0":{"type":"string"}}}}})");
    // Each is numbered as it is first met; a dynamic reference brings its resource along too.
    BOOST_TEST(
        registry.add("urn:ext3", boost::json::parse(R"({"$dynamicAnchor":"n"})")).has_value());
    const auto several = validator.load(
        boost::json::parse(
            R"({"properties":{"a":{"$ref":"urn:ext"},"b":{"$ref":"urn:ext2#/properties/p"},)"
            R"("c":{"$dynamicRef":"urn:ext3#n"}}})"),
        with_registry);
    if (!BOOST_TEST(several.has_value())) {
        return;
    }
    BOOST_TEST_EQ(
        text_of(js::emit(*several, js::dialect::draft2020_12, bare)),
        R"({"properties":{"a":{"$ref":"urn:ext"},"b":{"$ref":"urn:ext2#/$defs/__schema0"},)"
        R"("c":{"$dynamicRef":"urn:ext3#n"}},"$defs":{"__resource0":{"$id":"urn:ext","type":"integer"},)"
        R"("__resource1":{"$id":"urn:ext2","properties":{"p":{"$ref":"#/$defs/__schema0"}},)"
        R"("$defs":{"__schema0":{"type":"string"}}},)"
        R"("__resource2":{"$id":"urn:ext3","$dynamicAnchor":"n"}}})");
    // What was embedded loads again, alone, to the same graph.
    const auto emitted_whole = js::emit(*whole, js::dialect::draft2020_12);
    if (!BOOST_TEST(emitted_whole.has_value())) {
        return;
    }
    const auto reloaded = validator.load(emitted_whole->schema);
    if (!BOOST_TEST(reloaded.has_value())) {
        return;
    }
    BOOST_TEST(ir::equivalent(*whole, whole->root(), *reloaded, reloaded->root()));
}

void generated_resource_names_skip_existing_definitions() {
    js::registry registry;
    if (!BOOST_TEST(
            registry.add("urn:first", boost::json::parse(R"({"type":"integer"})")).has_value()) ||
        !BOOST_TEST(
            registry.add("urn:second", boost::json::parse(R"({"type":"string"})")).has_value())) {
        return;
    }
    const auto source = boost::json::parse(R"({
        "$defs": {
            "__resource0": false,
            "__resource2": {"$defs": {"__resource1": true}, "type": "boolean"}
        },
        "properties": {
            "saved": {"$ref": "#/$defs/__resource0"},
            "first": {"$ref": "urn:first"},
            "second": {"$ref": "urn:second"}
        }
    })");
    const auto original = compile_for_verdicts(source, &registry);
    if (!BOOST_TEST(original.has_value())) {
        return;
    }
    emits_and_reloads(*original,
                      R"({"$defs":{"__resource0":false,)"
                      R"("__resource2":{"$defs":{"__resource1":true},"type":"boolean"},)"
                      R"("__resource1":{"$id":"urn:first","type":"integer"},)"
                      R"("__resource3":{"$id":"urn:second","type":"string"}},)"
                      R"("properties":{"saved":{"$ref":"#/$defs/__resource0"},)"
                      R"("first":{"$ref":"urn:first"},"second":{"$ref":"urn:second"}}})",
                      R"({"first":1,"second":"text"})", R"({"saved":1})");

    const auto api = js::emit(original->ir(), js::dialect::openapi3_0, bare);
    if (!BOOST_TEST(api.has_value())) {
        return;
    }
    BOOST_TEST_EQ(text_of(api),
                  R"({"properties":{"saved":{"$ref":"#/components/schemas/__resource0"},)"
                  R"("first":{"$ref":"#/components/schemas/__resource1"},)"
                  R"("second":{"$ref":"#/components/schemas/__resource3"}}})");
    BOOST_TEST_EQ(boost::json::serialize(api->components),
                  R"({"__resource0":{"not":{}},"__resource2":{"type":"boolean"},)"
                  R"("__resource1":{"type":"integer"},"__resource3":{"type":"string"}})");
}

// A document built in code: the nodes of a graph that no JSON text can write down.
ir::keyword make(ir::document& doc, k kind, std::string_view name, ir::payload data) {
    return {.kind = kind, .name = doc.intern(name), .source = ir::no_value, .data = data};
}

ir::resource_id root_resource(ir::document& doc, js::dialect source = js::dialect::draft2020_12) {
    return doc.add_resource({
        .uri = doc.intern("urn:webcpp:root"),
        .source_dialect = source,
        .root = ir::node_id{0},
        .parent = ir::resource_id{0},
        .vocabularies = 0,
        .recursive_anchor = false,
    });
}

ir::pointer_id member(ir::document& doc, ir::pointer_id parent, std::string_view name) {
    return doc.add_pointer(parent, doc.intern(name));
}

// What the one node S of `two_properties` is.
enum class shared_node : std::uint8_t {
    schema,
    boolean,
    resource_root,
    true_resource_root,
    false_resource_root,
};

// {"properties": {"a": S, "b": S}} with the one node S.
ir::document two_properties(shared_node form) {
    const bool own_resource = form == shared_node::resource_root ||
                              form == shared_node::true_resource_root ||
                              form == shared_node::false_resource_root;
    ir::document doc;
    const ir::resource_id resource = root_resource(doc);
    const ir::pointer_id properties = member(doc, ir::empty_pointer, "properties");
    const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
    ir::node_id s{};
    if (own_resource) {
        const ir::resource_id own = doc.add_resource({
            .uri = doc.intern("urn:s"),
            .source_dialect = js::dialect::draft2020_12,
            .root = ir::node_id{1},
            .parent = resource,
            .vocabularies = 0,
            .recursive_anchor = false,
        });
        s = doc.reserve(own, ir::empty_pointer);
    } else {
        s = doc.reserve(resource, member(doc, properties, "a"));
    }
    const std::array entries{
        ir::named_subschema{.name = doc.intern("a"), .schema = s},
        ir::named_subschema{.name = doc.intern("b"), .schema = s},
    };
    const std::array root_keywords{
        make(doc, k::properties, "properties",
             ir::named_subschemas{.entries = doc.add_entries(entries)}),
    };
    doc.define(root, ir::node_kind::object, root_keywords);
    if (form == shared_node::boolean || form == shared_node::true_resource_root) {
        doc.define(s, ir::node_kind::always_valid, {});
    } else if (form == shared_node::false_resource_root) {
        doc.define(s, ir::node_kind::never_valid, {});
    } else {
        const ir::keyword type =
            make(doc, k::type, "type", ir::types{.set = {.bits = ir::type_set::string}});
        doc.define(s, ir::node_kind::object, std::array{type});
    }
    doc.set_root(root);
    return doc;
}

// {"properties": {"x": N}} with N the root of the resource urn:n, which holds {"properties":
// {"p": S, "q": S}} and S a keyword the target cannot say: S is written in N's definitions.
ir::document nested_extracted() {
    ir::document doc;
    const ir::resource_id resource = root_resource(doc);
    const ir::resource_id own = doc.add_resource({
        .uri = doc.intern("urn:n"),
        .source_dialect = js::dialect::draft2020_12,
        .root = ir::node_id{1},
        .parent = resource,
        .vocabularies = 0,
        .recursive_anchor = false,
    });
    const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
    const ir::node_id n = doc.reserve(own, ir::empty_pointer);
    const ir::pointer_id properties = member(doc, ir::empty_pointer, "properties");
    const ir::node_id s = doc.reserve(own, member(doc, properties, "p"));
    const std::array in_root{ir::named_subschema{.name = doc.intern("x"), .schema = n}};
    const std::array in_n{
        ir::named_subschema{.name = doc.intern("p"), .schema = s},
        ir::named_subschema{.name = doc.intern("q"), .schema = s},
    };
    const std::array root_keywords{
        make(doc, k::properties, "properties",
             ir::named_subschemas{.entries = doc.add_entries(in_root)}),
    };
    const std::array n_keywords{
        make(doc, k::properties, "properties",
             ir::named_subschemas{.entries = doc.add_entries(in_n)}),
    };
    const std::array s_keywords{make(doc, k::user, "x-user", ir::user_payload{})};
    doc.define(root, ir::node_kind::object, root_keywords);
    doc.define(n, ir::node_kind::object, n_keywords);
    doc.define(s, ir::node_kind::object, s_keywords);
    doc.set_root(root);
    return doc;
}

// The root with the two plain anchors `a` and `b`, which a schema of 2020-12 cannot carry.
ir::document two_anchors() {
    ir::document doc;
    const ir::resource_id resource = root_resource(doc);
    const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
    doc.define(root, ir::node_kind::object, {});
    doc.set_root(root);
    for (const std::string_view name : {"a", "b"}) {
        doc.add_anchor(
            {.resource = resource, .name = doc.intern(name), .target = root, .dynamic = false});
    }
    return doc;
}

ir::node_id property_node(const ir::document& doc, std::string_view name) {
    const ir::keyword* properties = doc.find(doc.root(), k::properties);
    const auto* entries = std::get_if<ir::named_subschemas>(&properties->data);
    for (const ir::named_subschema& e : doc.entries(entries->entries)) {
        if (doc.string(e.name) == name) {
            return e.schema;
        }
    }
    return ir::no_node;
}

// The output's root need not be the document's: what a reference leads to from outside the
// subschema goes under its definitions, the document's root included.
void emitting_a_subschema() {
    const auto outside =
        js::parse(R"({"properties":{"a":{"$ref":"#/properties/b"},"b":{"type":"integer"}}})");
    if (!BOOST_TEST(outside.has_value())) {
        return;
    }
    const auto document = validator.load(*outside);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    BOOST_TEST_EQ(text_of(js::emit(*document, property_node(*document, "a"),
                                   js::dialect::draft2020_12, bare)),
                  R"({"$ref":"#/$defs/__schema0","$defs":{"__schema0":{"type":"integer"}}})");
    const auto identified = js::parse(R"({"$id":"urn:x","properties":{"a":{"$ref":"#"}}})");
    if (!BOOST_TEST(identified.has_value())) {
        return;
    }
    const auto whole = validator.load(*identified);
    if (!BOOST_TEST(whole.has_value())) {
        return;
    }
    BOOST_TEST_EQ(
        text_of(js::emit(*whole, property_node(*whole, "a"), js::dialect::draft2020_12, bare)),
        R"({"$ref":"#/$defs/__schema0","$defs":{"__schema0":)"
        R"({"properties":{"a":{"$ref":"#"}}}}})");
}

// So does what a `$dynamicRef` leads to, by a name or by a pointer; `a` leads back to the root,
// which is an object whose `a` is `a` again.
void emitting_a_subschema_with_a_dynamic_reference() {
    const auto by_name = validator.load(boost::json::parse(
        R"({"$dynamicAnchor":"meta","type":"object","properties":{"a":{"$dynamicRef":"#meta"}}})"));
    const auto by_pointer = validator.load(
        boost::json::parse(R"({"type":"object","properties":{"a":{"$dynamicRef":"#"}}})"));
    if (!BOOST_TEST(by_name.has_value()) || !BOOST_TEST(by_pointer.has_value())) {
        return;
    }
    const auto named_out =
        js::emit(*by_name, property_node(*by_name, "a"), js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(text_of(named_out), R"({"$dynamicRef":"#meta","$defs":{"__schema0":)"
                                      R"({"$dynamicAnchor":"meta","type":"object",)"
                                      R"("properties":{"a":{"$ref":"#"}}}}})");
    const auto pointer_out =
        js::emit(*by_pointer, property_node(*by_pointer, "a"), js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(text_of(pointer_out), R"({"$dynamicRef":"#/$defs/__schema0","$defs":)"
                                        R"({"__schema0":{"type":"object",)"
                                        R"("properties":{"a":{"$ref":"#"}}}}})");
    for (const auto* out : {&named_out, &pointer_out}) {
        if (!*out) {
            continue;
        }
        const auto reloaded = compile_for_verdicts((*out)->schema);
        if (BOOST_TEST(reloaded.has_value())) {
            BOOST_TEST(reloaded->is_valid(boost::json::parse(R"({"a":{"a":{}}})")));
            BOOST_TEST(!reloaded->is_valid(boost::json::parse(R"({"a":{"a":1}})")));
            BOOST_TEST(!reloaded->is_valid(boost::json::parse("1")));
        }
    }
}

// A graph of `not`: node i holds the `not` of the node `next[i]`, node 0 is the root; a node
// with no successor is `{"type": "string"}`.
ir::document nots(std::span<const std::optional<std::uint32_t>> next) {
    ir::document doc;
    const ir::resource_id resource = root_resource(doc);
    std::pmr::vector<ir::node_id> nodes;
    for (std::size_t i = 0; i < next.size(); ++i) {
        const ir::pointer_id at = i == 0 ? ir::empty_pointer : member(doc, ir::empty_pointer, "x");
        nodes.push_back(doc.reserve(resource, at));
    }
    for (std::size_t i = 0; i < next.size(); ++i) {
        const std::optional<std::uint32_t> after = next[i];
        const ir::payload successor =
            after ? ir::payload{ir::subschema{.schema = nodes[*after]}}
                  : ir::payload{ir::types{.set = {.bits = ir::type_set::string}}};
        const ir::keyword held =
            make(doc, after ? k::not_ : k::type, after ? "not" : "type", successor);
        doc.define(nodes[i], ir::node_kind::object, std::array{held});
    }
    doc.set_root(nodes[0]);
    return doc;
}

// {"properties": {"x": D}, "$defs": {"a": D}}: a definition that a subschema is too.
ir::document defined_and_used() {
    ir::document doc;
    const ir::resource_id resource = root_resource(doc);
    const ir::pointer_id defs = member(doc, ir::empty_pointer, "$defs");
    const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
    const ir::node_id d = doc.reserve(resource, member(doc, defs, "a"));
    const std::array use{ir::named_subschema{.name = doc.intern("x"), .schema = d}};
    const std::array definition{ir::named_subschema{.name = doc.intern("a"), .schema = d}};
    const std::array root_keywords{
        make(doc, k::properties, "properties",
             ir::named_subschemas{.entries = doc.add_entries(use)}),
        make(doc, k::defs, "$defs", ir::named_subschemas{.entries = doc.add_entries(definition)}),
    };
    doc.define(root, ir::node_kind::object, root_keywords);
    const ir::keyword type =
        make(doc, k::type, "type", ir::types{.set = {.bits = ir::type_set::string}});
    doc.define(d, ir::node_kind::object, std::array{type});
    doc.set_root(root);
    return doc;
}

void a_graph_built_in_code() {
    const ir::document shared = two_properties(shared_node::schema);
    BOOST_TEST_EQ(text_of(js::emit(shared, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"$ref":"#/$defs/__schema0"},)"
                  R"("b":{"$ref":"#/$defs/__schema0"}},"$defs":{"__schema0":{"type":"string"}}})");
    // a boolean is as short as the reference to it
    ir::document flag = two_properties(shared_node::boolean);
    BOOST_TEST_EQ(text_of(js::emit(flag, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":true,"b":true}})");
    const auto anchored = property_node(flag, "a");
    flag.add_anchor({
        .resource = flag.at(anchored).resource,
        .name = flag.intern("flag"),
        .target = anchored,
        .dynamic = false,
    });
    BOOST_TEST_EQ(text_of(js::emit(flag, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"$anchor":"flag","allOf":[true]},)"
                  R"("b":{"$ref":"#/properties/a"}}})");
    BOOST_TEST_EQ(text_of(js::emit(flag, anchored, js::dialect::draft2020_12, bare)),
                  R"({"$anchor":"flag","allOf":[true]})");
    // a definition keeps its name and its place, whichever edge reaches it first
    const ir::document defined = defined_and_used();
    BOOST_TEST(defined.check().has_value());
    BOOST_TEST_EQ(text_of(js::emit(defined, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"x":{"$ref":"#/$defs/a"}},"$defs":{"a":{"type":"string"}}})");
    // a resource whose root is a boolean can only say so with an `$id`
    const ir::document yes = two_properties(shared_node::true_resource_root);
    BOOST_TEST_EQ(text_of(js::emit(yes, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"$id":"urn:s","allOf":[true]},"b":{"$ref":"urn:s"}}})");
    const ir::document no = two_properties(shared_node::false_resource_root);
    BOOST_TEST_EQ(text_of(js::emit(no, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"$id":"urn:s","allOf":[false]},"b":{"$ref":"urn:s"}}})");
    // the root of a resource is written where it first is, and referred to by its URI after
    const ir::document nested_root = two_properties(shared_node::resource_root);
    BOOST_TEST(nested_root.check().has_value());
    BOOST_TEST_EQ(text_of(js::emit(nested_root, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"$id":"urn:s","type":"string"},"b":{"$ref":"urn:s"}}})");
    // a cycle through the root, and one that does not reach it
    const std::array<std::optional<std::uint32_t>, 2> through_the_root{1, 0};
    const ir::document ring = nots(through_the_root);
    BOOST_TEST_EQ(text_of(js::emit(ring, js::dialect::draft2020_12, bare)),
                  R"({"not":{"not":{"$ref":"#"}}})");
    const auto component_ring = js::emit(ring, js::dialect::openapi3_0, bare);
    if (BOOST_TEST(component_ring.has_value())) {
        BOOST_TEST_EQ(text_of(component_ring), R"({"$ref":"#/components/schemas/__schema0"})");
        BOOST_TEST_EQ(boost::json::serialize(component_ring->components),
                      R"({"__schema0":{"not":{"not":{"$ref":"#/components/schemas/__schema0"}}}})");
    }
    const std::array<std::optional<std::uint32_t>, 4> beside_the_root{1, 2, 3, 2};
    const ir::document loop = nots(beside_the_root);
    BOOST_TEST_EQ(text_of(js::emit(loop, js::dialect::draft2020_12, bare)),
                  R"({"not":{"not":{"$ref":"#/$defs/__schema0"}},"$defs":{"__schema0":{"not":)"
                  R"({"not":{"$ref":"#/$defs/__schema0"}}}}})");
    // a subschema as the root of the output
    BOOST_TEST_EQ(text_of(js::emit(ring, ir::node_id{1}, js::dialect::draft2020_12, bare)),
                  R"({"not":{"not":{"$ref":"#"}}})");
}

// A document of one node holding `kind`, at the root or in the property `a`.
ir::document holding(k kind, std::string_view name, ir::payload data, bool in_a_property,
                     ir::value_id* source = nullptr) {
    ir::document doc;
    const ir::resource_id resource = root_resource(doc);
    const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
    const ir::pointer_id at = member(doc, member(doc, ir::empty_pointer, "properties"), "a");
    const ir::node_id inner = in_a_property ? doc.reserve(resource, at) : root;
    ir::keyword held = make(doc, kind, name, data);
    if (source != nullptr) {
        held.source = doc.add_value(boost::json::parse(R"({"a":1})"));
        *source = held.source;
    }
    const std::array held_keywords{held};
    if (in_a_property) {
        const std::array entries{ir::named_subschema{.name = doc.intern("a"), .schema = inner}};
        const std::array root_keywords{
            make(doc, k::properties, "properties",
                 ir::named_subschemas{.entries = doc.add_entries(entries)}),
        };
        doc.define(root, ir::node_kind::object, root_keywords);
    }
    doc.define(inner, ir::node_kind::object, held_keywords);
    doc.set_root(root);
    return doc;
}

// A keyword the options ignore is written back only into the dialect it was read in.
void ignored_keywords_stay_in_their_dialect() {
    const auto parsed = js::parse(R"({"type":"string","foo":1})");
    if (!BOOST_TEST(parsed.has_value())) {
        return;
    }
    const js::compile_options ignoring{.unknown = js::unknown_keywords::ignore};
    const auto ignored = validator.load(*parsed, ignoring);
    if (!BOOST_TEST(ignored.has_value())) {
        return;
    }
    BOOST_TEST_EQ(text_of(js::emit(*ignored, js::dialect::draft2020_12, bare)),
                  R"({"type":"string","foo":1})");
    BOOST_TEST_EQ(text_of(js::emit(*ignored, js::dialect::draft7, bare)), R"({"type":"string"})");
    const auto annotated = validator.load(*parsed);
    if (!BOOST_TEST(annotated.has_value())) {
        return;
    }
    BOOST_TEST_EQ(text_of(js::emit(*annotated, js::dialect::draft2020_12, bare)),
                  R"({"type":"string","foo":1})");
}

void what_2020_12_cannot_say() {
    const js::emit_options drop{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    const ir::payload user = ir::user_payload{.vocabulary = 1, .keyword = 2};
    const ir::document at_the_root = holding(k::user, "x-user", user, false);
    BOOST_TEST_EQ(text_of(js::emit(at_the_root, js::dialect::draft2020_12, bare)), "!");
    const auto refused = js::emit(at_the_root, js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(std::string_view(refused.error().where), "");
    BOOST_TEST_EQ(std::string_view(refused.error().what), "x-user");
    BOOST_TEST_EQ(text_of(js::emit(at_the_root, js::dialect::draft2020_12, drop)),
                  R"({"x-webcpp-dropped":["x-user"]})");
    // a user keyword that was written down is written again
    ir::value_id written = ir::no_value;
    const ir::document known = holding(k::user, "x-user", user, true, &written);
    BOOST_TEST_EQ(text_of(js::emit(known, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"x-user":{"a":1}}}})");

    // a set of types built in code, which no text was read for: one name, or the names in order
    constexpr auto string_or_null =
        static_cast<std::uint8_t>(ir::type_set::string | ir::type_set::null);
    const ir::document several =
        holding(k::type, "type", ir::types{.set = {.bits = string_or_null}}, false);
    BOOST_TEST_EQ(text_of(js::emit(several, js::dialect::draft2020_12, bare)),
                  R"({"type":["null","string"]})");
    const ir::document one =
        holding(k::type, "type", ir::types{.set = {.bits = ir::type_set::string}}, false);
    BOOST_TEST_EQ(text_of(js::emit(one, js::dialect::draft2020_12, bare)), R"({"type":"string"})");

    // the path of a node written in the definitions of a resource of its own
    const ir::document inside = nested_extracted();
    BOOST_TEST(inside.check().has_value());
    const auto within = js::emit(inside, js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(text_of(within), "!");
    BOOST_TEST_EQ(std::string_view(within.error().where), "/properties/x/$defs/__schema0");
    BOOST_TEST_EQ(
        text_of(js::emit(inside, js::dialect::draft2020_12, drop)),
        R"({"properties":{"x":{"$id":"urn:n","properties":{"p":{"$ref":"#/$defs/__schema0"},)"
        R"("q":{"$ref":"#/$defs/__schema0"}},"$defs":{"__schema0":)"
        R"({"x-webcpp-dropped":["x-user"]}}}}})");

    // two anchors of one kind on a node
    const ir::document anchored = two_anchors();
    BOOST_TEST(anchored.check().has_value());
    const auto twice = js::emit(anchored, js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(text_of(twice), "!");
    BOOST_TEST_EQ(std::string_view(twice.error().what), "$anchor");
    BOOST_TEST_EQ(text_of(js::emit(anchored, js::dialect::draft2020_12, drop)),
                  R"({"$anchor":"a","x-webcpp-dropped":["$anchor"]})");

    // draft 4's `integer`, which is not a number with no fraction, where the error says where
    const ir::payload old_integer =
        ir::types{.set = {.bits = ir::type_set::integer}, .integer_by_value = false};
    const ir::document nested = holding(k::type, "type", old_integer, true);
    const auto where = js::emit(nested, js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(text_of(where), "!");
    BOOST_TEST_EQ(std::string_view(where.error().where), "/properties/a");
    BOOST_TEST_EQ(std::string_view(where.error().what), "type");
    BOOST_TEST_EQ(text_of(js::emit(nested, js::dialect::draft2020_12, drop)),
                  R"({"properties":{"a":{"x-webcpp-dropped":["type"]}}})");

    // 2019-09's `$recursiveRef`, which 2020-12 has no form for
    const ir::payload recursive = ir::dynamic_reference{
        .initial_target = ir::node_id{0},
        .uri = ir::string_id{},
        .anchor = ir::string_id{},
        .form = ir::dynamic_form::recursive,
        .bookended = true,
    };
    const ir::document recursion = holding(k::dynamic_ref, "$recursiveRef", recursive, false);
    BOOST_TEST_EQ(text_of(js::emit(recursion, js::dialect::draft2020_12, bare)), "!");
}

// One schema and one target, and what is written: "!" for a schema the target cannot say.
struct form_cell {
    std::string_view source;
    js::dialect target;
    std::string_view expected;
};

using d = js::dialect;

constexpr std::string_view defs_ref = R"({"$defs":{"a":{"type":"string"}},"$ref":"#/$defs/a"})";
constexpr std::string_view prefix_and_items =
    R"({"prefixItems":[{"type":"string"}],"items":{"type":"number"}})";
constexpr std::string_view dynamic_ref_source =
    R"({"$dynamicAnchor":"n","items":{"$dynamicRef":"#n"}})";
constexpr std::string_view dependent_both =
    R"({"dependentRequired":{"a":["b"]},"dependentSchemas":{"c":{"required":["d"]}}})";
constexpr std::string_view dependencies_both =
    R"({"dependencies":{"a":["b"],"c":{"required":["d"]}}})";
constexpr std::string_view booleans = R"({"properties":{"a":false,"b":true}})";
constexpr std::string_view if_then = R"({"if":{"type":"string"},"then":{"minLength":1}})";
constexpr std::string_view contains_string = R"({"contains":{"type":"string"}})";
constexpr std::string_view contains_bounds = R"({"contains":{},"minContains":0,"maxContains":2})";
constexpr std::string_view unevaluated = R"({"unevaluatedProperties":false})";
constexpr std::string_view max_flag = R"({"maximum":3,"exclusiveMaximum":true})";
constexpr std::string_view as_definitions =
    R"({"definitions":{"a":{"type":"string"}},"$ref":"#/definitions/a"})";
constexpr std::string_view not_empty = R"({"properties":{"a":{"not":{}},"b":{}}})";

constexpr auto other_forms = std::to_array<form_cell>({
    // defs
    {.source = defs_ref, .target = d::draft2019_09, .expected = defs_ref},
    {.source = defs_ref, .target = d::draft7, .expected = as_definitions},
    {
        .source = R"({"$defs":{"a":{"type":"string"}},"$ref":"#/$defs/a","minimum":5})",
        .target = d::draft7,
        .expected =
            R"({"definitions":{"a":{"type":"string"}},"allOf":[{"$ref":"#/definitions/a"}],)"
            R"("minimum":5})",
    },
    {.source = defs_ref, .target = d::draft4, .expected = as_definitions},
    {
        .source = defs_ref,
        .target = d::openapi3_0,
        .expected = R"({"$ref":"#/components/schemas/a"})",
    },
    // prefix_items and items
    {
        .source = prefix_and_items,
        .target = d::draft2019_09,
        .expected = R"({"items":[{"type":"string"}],"additionalItems":{"type":"number"}})",
    },
    {
        .source = prefix_and_items,
        .target = d::draft6,
        .expected = R"({"items":[{"type":"string"}],"additionalItems":{"type":"number"}})",
    },
    {
        .source = prefix_and_items,
        .target = d::draft4,
        .expected = R"({"items":[{"type":"string"}],"additionalItems":{"type":"number"}})",
    },
    {.source = R"({"prefixItems":[{"type":"string"}]})", .target = d::openapi3_0, .expected = "!"},
    {.source = prefix_and_items, .target = d::openapi3_0, .expected = "!"},
    {
        .source = R"({"prefixItems":[{"type":"string"}]})",
        .target = d::draft7,
        .expected = R"({"items":[{"type":"string"}]})",
    },
    {
        .source = R"({"items":{"type":"integer"}})",
        .target = d::openapi3_0,
        .expected = R"({"items":{"type":"integer"}})",
    },
    // exclusive_maximum
    {
        .source = R"({"exclusiveMaximum":3})",
        .target = d::draft7,
        .expected = R"({"exclusiveMaximum":3})",
    },
    {.source = R"({"exclusiveMaximum":3})", .target = d::draft4, .expected = max_flag},
    {.source = R"({"exclusiveMaximum":3})", .target = d::openapi3_0, .expected = max_flag},
    {
        .source = R"({"exclusiveMinimum":3})",
        .target = d::draft4,
        .expected = R"({"minimum":3,"exclusiveMinimum":true})",
    },
    {.source = R"({"maximum":4,"exclusiveMaximum":3})", .target = d::draft4, .expected = "!"},
    {
        .source = R"({"maximum":4,"exclusiveMaximum":3})",
        .target = d::draft6,
        .expected = R"({"maximum":4,"exclusiveMaximum":3})",
    },
    // dynamic_ref
    {.source = dynamic_ref_source, .target = d::draft2019_09, .expected = "!"},
    {.source = dynamic_ref_source, .target = d::draft7, .expected = "!"},
    {.source = dynamic_ref_source, .target = d::draft4, .expected = "!"},
    {.source = dynamic_ref_source, .target = d::openapi3_0, .expected = "!"},
    // dependent_*
    {.source = dependent_both, .target = d::draft2019_09, .expected = dependent_both},
    {.source = dependent_both, .target = d::draft7, .expected = dependencies_both},
    {.source = dependent_both, .target = d::draft4, .expected = dependencies_both},
    {.source = R"({"dependentRequired":{"a":["b"]}})", .target = d::openapi3_0, .expected = "!"},
    {
        .source = R"({"dependentSchemas":{"c":{}}})",
        .target = d::draft6,
        .expected = R"({"dependencies":{"c":{}}})",
    },
    {.source = R"({"required":[]})", .target = d::draft4, .expected = "{}"},
    {.source = R"({"required":[]})", .target = d::draft6, .expected = R"({"required":[]})"},
    {.source = R"({"required":[]})", .target = d::openapi3_0, .expected = "{}"},
    {.source = R"({"dependentRequired":{"a":[]}})", .target = d::draft4, .expected = "{}"},
    {
        .source = R"({"dependentRequired":{"a":[]}})",
        .target = d::draft7,
        .expected = R"({"dependencies":{"a":[]}})",
    },
    {
        .source =
            R"({"dependentRequired":{"a":[],"b":["c"]},"dependentSchemas":{"a":{"required":["b"]}}})",
        .target = d::draft4,
        .expected = R"({"dependencies":{"b":["c"],"a":{"required":["b"]}}})",
    },
    // type
    {
        .source = R"({"type":["string","null"]})",
        .target = d::draft4,
        .expected = R"({"type":["string","null"]})",
    },
    {.source = R"({"type":"integer"})", .target = d::draft4, .expected = "!"},
    {.source = R"({"type":"integer"})", .target = d::draft7, .expected = R"({"type":"integer"})"},
    {
        .source = R"({"type":["string"]})",
        .target = d::openapi3_0,
        .expected = R"({"type":"string"})",
    },
    {
        .source = R"({"type":"array"})",
        .target = d::openapi3_0,
        .expected = R"({"type":"array","items":{}})",
    },
    {
        .source = R"({"type":["array","null"]})",
        .target = d::openapi3_0,
        .expected = R"({"type":"array","nullable":true,"items":{}})",
    },
    {
        .source = R"({"type":["string","array"],"items":{"type":"integer"}})",
        .target = d::openapi3_0,
        .expected =
            R"({"anyOf":[{"type":"array","items":{}},{"type":"string"}],"items":{"type":"integer"}})",
    },
    {
        .source = R"({"type":["array"],"items":false})",
        .target = d::openapi3_0,
        .expected = R"({"type":"array","items":{"not":{}}})",
    },
    {
        .source = R"({"type":["string","null"]})",
        .target = d::openapi3_0,
        .expected = R"({"type":"string","nullable":true})",
    },
    {
        .source = R"({"type":["string","integer"]})",
        .target = d::openapi3_0,
        .expected = R"({"anyOf":[{"type":"string"},{"type":"integer"}]})",
    },
    {
        .source = R"({"type":["string","integer"],"anyOf":[true]})",
        .target = d::openapi3_0,
        .expected = "!",
    },
    {.source = R"({"type":["string","integer","null"]})", .target = d::openapi3_0, .expected = "!"},
    {.source = R"({"type":"object"})", .target = d::openapi3_0, .expected = R"({"type":"object"})"},
    {.source = R"({"type":"null"})", .target = d::openapi3_0, .expected = "!"},
    // const
    {.source = R"({"const":1})", .target = d::draft6, .expected = R"({"const":1})"},
    {.source = R"({"const":1})", .target = d::draft4, .expected = R"({"enum":[1]})"},
    {.source = R"({"const":1})", .target = d::openapi3_0, .expected = R"({"enum":[1]})"},
    {
        .source = R"({"$defs":{"base":{}},"$ref":"#/$defs/base","enum":[],"allOf":[true]})",
        .target = d::openapi3_0,
        .expected = R"({"allOf":[{"$ref":"#/components/schemas/base"},{},{"not":{}}]})",
    },
    {.source = R"({"const":1,"enum":[1,2]})", .target = d::draft4, .expected = "!"},
    {
        .source = R"({"const":1,"enum":[]})",
        .target = d::draft4,
        .expected = R"({"enum":[1],"allOf":[{"not":{}}]})",
    },
    // unevaluated
    {.source = unevaluated, .target = d::draft2019_09, .expected = unevaluated},
    {.source = unevaluated, .target = d::draft7, .expected = "!"},
    {.source = unevaluated, .target = d::draft4, .expected = "!"},
    {.source = unevaluated, .target = d::openapi3_0, .expected = "!"},
    // boolean nodes
    {.source = booleans, .target = d::draft6, .expected = booleans},
    {.source = booleans, .target = d::draft4, .expected = not_empty},
    {.source = booleans, .target = d::openapi3_0, .expected = not_empty},
    {.source = "true", .target = d::draft4, .expected = "{}"},
    {.source = "false", .target = d::openapi3_0, .expected = R"({"not":{}})"},
    {.source = "false", .target = d::draft7, .expected = "false"},
    // contains, if, propertyNames
    {.source = contains_string, .target = d::draft6, .expected = contains_string},
    {.source = contains_string, .target = d::draft7, .expected = contains_string},
    {.source = contains_bounds, .target = d::draft2019_09, .expected = contains_bounds},
    {.source = contains_bounds, .target = d::draft2020_12, .expected = contains_bounds},
    {.source = contains_string, .target = d::draft4, .expected = "!"},
    {.source = contains_string, .target = d::openapi3_0, .expected = "!"},
    {.source = if_then, .target = d::draft7, .expected = if_then},
    {.source = if_then, .target = d::draft6, .expected = "!"},
    {.source = if_then, .target = d::draft4, .expected = "!"},
    {.source = if_then, .target = d::openapi3_0, .expected = "!"},
    {
        .source = R"({"propertyNames":{"maxLength":3}})",
        .target = d::draft6,
        .expected = R"({"propertyNames":{"maxLength":3}})",
    },
    {.source = R"({"propertyNames":{"maxLength":3}})", .target = d::draft4, .expected = "!"},
    {.source = R"({"propertyNames":{"maxLength":3}})", .target = d::openapi3_0, .expected = "!"},
    // resource keywords
    {
        .source = R"({"$id":"urn:x","$anchor":"a","type":"string"})",
        .target = d::draft7,
        .expected = "!",
    },
    {
        .source = R"({"$id":"urn:x","$anchor":"a","type":"string"})",
        .target = d::draft2019_09,
        .expected = R"({"$id":"urn:x","$anchor":"a","type":"string"})",
    },
    {
        .source = R"({"$id":"urn:x","type":"string"})",
        .target = d::draft4,
        .expected = R"({"id":"urn:x","type":"string"})",
    },
    {.source = R"({"$id":"urn:x","type":"string"})", .target = d::openapi3_0, .expected = "!"},
    {
        .source = R"({"$anchor":"a","type":"string"})",
        .target = d::draft7,
        .expected = R"({"$id":"#a","type":"string"})",
    },
    {
        .source = R"({"$anchor":"a","type":"string"})",
        .target = d::draft4,
        .expected = R"({"id":"#a","type":"string"})",
    },
    {.source = R"({"$anchor":"a","type":"string"})", .target = d::openapi3_0, .expected = "!"},
    {.source = R"({"$dynamicAnchor":"a"})", .target = d::draft2019_09, .expected = "!"},
    // annotations and unknown keywords
    {.source = R"({"title":"T","x-note":1,"foo":2})", .target = d::openapi3_0, .expected = "!"},
    {
        .source = R"({"title":"T","x-note":1})",
        .target = d::openapi3_0,
        .expected = R"({"title":"T","x-note":1})",
    },
    {
        .source = R"({"title":"T","foo":2})",
        .target = d::draft7,
        .expected = R"({"title":"T","foo":2})",
    },
    {.source = R"({"examples":[1]})", .target = d::openapi3_0, .expected = "!"},
    {.source = R"({"$comment":"c"})", .target = d::openapi3_0, .expected = "!"},
    {.source = R"({"$comment":"c"})", .target = d::draft4, .expected = R"({"$comment":"c"})"},
    // a $ref whose siblings the target ignores
    {
        .source = defs_ref,
        .target = d::openapi3_0,
        .expected = R"({"$ref":"#/components/schemas/a"})",
    },
    {
        .source = R"({"$defs":{"a":true},"$ref":"#/$defs/a","title":"T","allOf":[{"minimum":1}]})",
        .target = d::draft4,
        .expected = R"({"definitions":{"a":{}},"allOf":[{"$ref":"#/definitions/a"},{"minimum":1}],)"
                    R"("title":"T"})",
    },
    {
        .source =
            R"({"$defs":{"a":true},"allOf":[{"minimum":1}],"$ref":"#/$defs/a","maxLength":3})",
        .target = d::draft6,
        .expected =
            R"({"definitions":{"a":true},"allOf":[{"$ref":"#/definitions/a"},{"minimum":1}],)"
            R"("maxLength":3})",
    },
    {
        .source = R"({"$defs":{"a":true},"$ref":"#/$defs/a","maxLength":3})",
        .target = d::draft2019_09,
        .expected = R"({"$defs":{"a":true},"$ref":"#/$defs/a","maxLength":3})",
    },
    {
        .source = R"({"$defs":{"a":true},"$ref":"#/$defs/a","$comment":"c"})",
        .target = d::draft7,
        .expected = R"({"definitions":{"a":true},"$ref":"#/definitions/a","$comment":"c"})",
    },
    {
        .source = R"({"$defs":{"a":{"type":"string"}},"$ref":"#/$defs/a","minimum":5})",
        .target = d::openapi3_0,
        .expected = R"({"allOf":[{"$ref":"#/components/schemas/a"}],"minimum":5})",
    },
    {
        .source = R"({"dependentRequired":{"a":["b"]},"dependentSchemas":{"a":{}}})",
        .target = d::draft7,
        .expected = "!",
    },
    {
        .source = R"({"prefixItems":[true],"items":{"$defs":{"n":true}},)"
                  R"("properties":{"x":{"$ref":"#/items/$defs/n"}}})",
        .target = d::draft7,
        .expected = R"({"items":[true],"additionalItems":{"definitions":{"n":true}},)"
                    R"("properties":{"x":{"$ref":"#/additionalItems/definitions/n"}}})",
    },
    // shared nodes and where a reference into one points
    {
        .source = shared_property,
        .target = d::draft7,
        .expected = R"({"properties":{"a":{"$ref":"#/definitions/__schema0"},)"
                    R"("b":{"$ref":"#/definitions/__schema0"}},)"
                    R"("definitions":{"__schema0":{"type":"integer"}}})",
    },
    {
        .source = R"({"dependentSchemas":{"c":{"$defs":{"n":true}}},)"
                  R"("items":{"$ref":"#/dependentSchemas/c/$defs/n"}})",
        .target = d::draft7,
        .expected = R"({"dependencies":{"c":{"definitions":{"n":true}}},)"
                    R"("items":{"$ref":"#/dependencies/c/definitions/n"}})",
    },
    {
        .source =
            R"({"prefixItems":[{"$defs":{"n":true}}],"items":{"$ref":"#/prefixItems/0/$defs/n"}})",
        .target = d::draft2019_09,
        .expected = R"({"items":[{"$defs":{"n":true}}],)"
                    R"("additionalItems":{"$ref":"#/items/0/$defs/n"}})",
    },
    {
        .source = shared_property,
        .target = d::openapi3_0,
        .expected = R"({"properties":{"a":{"$ref":"#/components/schemas/__schema0"},)"
                    R"("b":{"$ref":"#/components/schemas/__schema0"}}})",
    },
});

void every_form() {
    for (const form_cell& c : other_forms) {
        const auto parsed = js::parse(c.source);
        if (!BOOST_TEST(parsed.has_value())) {
            continue;
        }
        const auto document = validator.load(*parsed);
        if (!BOOST_TEST(document.has_value())) {
            continue;
        }
        BOOST_TEST_EQ(text_of(js::emit(*document, c.target, bare)), std::string(c.expected));
    }
}

void legacy_enums() {
    constexpr std::string_view empty_enum = R"({"enum":[]})";
    constexpr std::string_view repeated_values =
        R"({"enum":[1,true,1.0,{"a":1,"b":2},{"b":2,"a":1},[1,true],[1,true],0]})";
    constexpr std::string_view distinct_values = R"({"enum":[1,true,{"a":1,"b":2},[1,true],0]})";
    const auto empty = validator.load(boost::json::parse(empty_enum));
    const auto repeated = validator.load(boost::json::parse(repeated_values));
    if (!BOOST_TEST(empty.has_value()) || !BOOST_TEST(repeated.has_value())) {
        return;
    }
    for (const d target : {d::draft4, d::draft6, d::draft7}) {
        const std::string_view expected_empty =
            target == d::draft4 ? R"({"allOf":[{"not":{}}]})" : R"({"allOf":[false]})";
        BOOST_TEST_EQ(text_of(js::emit(*empty, target, bare)), expected_empty);
        BOOST_TEST_EQ(text_of(js::emit(*repeated, target, bare)), distinct_values);
    }
    round_trips(empty_enum);
    round_trips(repeated_values);
}

// The failing clause follows both the prepended reference and the original allOf children.
void empty_enum_beside_a_reference() {
    constexpr std::string_view source =
        R"({"$defs":{"base":{}},"$ref":"#/$defs/base","enum":[],)"
        R"("allOf":[{"$defs":{"a":{"type":"number"}}}],"not":{"type":"string"},)"
        R"("properties":{"p":{"$ref":"#/allOf/0/$defs/a"}}})";
    constexpr std::string_view expected =
        R"({"definitions":{"base":{}},"allOf":[{"$ref":"#/definitions/base"},)"
        R"({"definitions":{"a":{"type":"number"}}},{"not":{}}],"not":{"type":"string"},)"
        R"("properties":{"p":{"$ref":"#/allOf/1/definitions/a"}}})";
    const auto document = validator.load(boost::json::parse(source));
    if (BOOST_TEST(document.has_value())) {
        BOOST_TEST_EQ(text_of(js::emit(*document, d::draft4, bare)), expected);
    }
}

void references_into_wrapped_all_of() {
    // A named definition stays inside its `allOf` entry, so a stale index can name its neighbour.
    constexpr auto sources = std::to_array<std::string_view>({
        R"({"$defs":{"p":{}},"$ref":"#/$defs/p",)"
        R"("allOf":[{"$defs":{"n":{"type":"string"}}},{"$defs":{"n":{"type":"number"}}}],)"
        R"("properties":{"x":{"$ref":"#/allOf/0/$defs/n"},"y":{"$ref":"#/allOf/1/$defs/n"}}})",
        R"({"$defs":{"p":{}},)"
        R"("allOf":[{"$defs":{"n":{"type":"string"}}},{"$defs":{"n":{"type":"number"}}}],)"
        R"("$ref":"#/$defs/p",)"
        R"("properties":{"x":{"$ref":"#/allOf/0/$defs/n"},"y":{"$ref":"#/allOf/1/$defs/n"}}})",
    });
    constexpr std::string_view expected =
        R"({"definitions":{"p":{}},"allOf":[{"$ref":"#/definitions/p"},)"
        R"({"definitions":{"n":{"type":"string"}}},{"definitions":{"n":{"type":"number"}}}],)"
        R"("properties":{"x":{"$ref":"#/allOf/1/definitions/n"},)"
        R"("y":{"$ref":"#/allOf/2/definitions/n"}}})";
    for (const std::string_view source : sources) {
        const auto document = validator.load(boost::json::parse(source));
        if (!BOOST_TEST(document.has_value())) {
            continue;
        }
        for (const d target : {d::draft4, d::draft6, d::draft7}) {
            BOOST_TEST_EQ(text_of(js::emit(*document, target, bare)), expected);
        }
    }
}

// A target without count bounds must not silently change what `contains` accepts.
void contains_bounds_are_refused() {
    for (const std::string_view name : {"minContains", "maxContains"}) {
        boost::json::object items;
        items.emplace(name, 2);
        items.emplace("contains", boost::json::object{});
        const auto document = validator.load(boost::json::object{{"items", std::move(items)}});
        if (!BOOST_TEST(document.has_value())) {
            return;
        }
        for (const d target : {d::draft4, d::draft6, d::draft7, d::openapi3_0}) {
            const auto out = js::emit(*document, target, bare);
            if (BOOST_TEST(!out.has_value())) {
                BOOST_TEST(out.error().code == js::errc::unrepresentable);
                BOOST_TEST_EQ(std::string_view(out.error().where), "/items");
                BOOST_TEST_EQ(std::string_view(out.error().what), name);
            }
        }
    }
}

// Every target writes its own `$schema`, but OpenAPI 3.0, which has none.
void schema_keywords_by_target() {
    const auto document = validator.load(boost::json::parse(R"({"type":"string"})"));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto written = [&document](js::dialect target) {
        return text_of(js::emit(*document, target));
    };
    BOOST_TEST_EQ(written(d::draft4),
                  R"({"$schema":"http://json-schema.org/draft-04/schema#","type":"string"})");
    BOOST_TEST_EQ(written(d::draft6),
                  R"({"$schema":"http://json-schema.org/draft-06/schema#","type":"string"})");
    BOOST_TEST_EQ(written(d::draft7),
                  R"({"$schema":"http://json-schema.org/draft-07/schema#","type":"string"})");
    BOOST_TEST_EQ(written(d::draft2019_09),
                  R"({"$schema":"https://json-schema.org/draft/2019-09/schema","type":"string"})");
    BOOST_TEST_EQ(written(d::openapi3_0), R"({"type":"string"})");
    BOOST_TEST_EQ(written(static_cast<d>(0)), "!");
    BOOST_TEST_EQ(written(static_cast<d>(7)), "!");
}

// What a target cannot say is dropped, and named, when the options say so.
void dropping_in_every_target() {
    const js::emit_options drop{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    const auto dropped = [&drop](std::string_view source, js::dialect target) {
        const auto parsed = js::parse(source);
        if (!BOOST_TEST(parsed.has_value())) {
            return std::string("refused");
        }
        const auto document = validator.load(*parsed);
        if (!BOOST_TEST(document.has_value())) {
            return std::string("refused");
        }
        return text_of(js::emit(*document, target, drop));
    };
    BOOST_TEST_EQ(dropped(R"({"title":"T","x-note":1,"foo":2})", d::openapi3_0),
                  R"({"title":"T","x-note":1,"x-webcpp-dropped":["foo"]})");
    BOOST_TEST_EQ(dropped(R"({"type":"object","unevaluatedProperties":false})", d::draft7),
                  R"({"type":"object","x-webcpp-dropped":["unevaluatedProperties"]})");
    BOOST_TEST_EQ(dropped(R"({"examples":[1],"$comment":"c"})", d::openapi3_0),
                  R"({"x-webcpp-dropped":["examples","$comment"]})");
    BOOST_TEST_EQ(dropped(R"({"$anchor":"a","contains":{}})", d::draft4),
                  R"({"id":"#a","x-webcpp-dropped":["contains"]})");
    BOOST_TEST_EQ(dropped(R"({"$id":"urn:x","$anchor":"a"})", d::draft7),
                  R"({"$id":"urn:x","x-webcpp-dropped":["$anchor"]})");
    BOOST_TEST_EQ(dropped(R"({"$id":"urn:x","type":"string"})", d::openapi3_0),
                  R"({"type":"string","x-webcpp-dropped":["$id"]})");
    BOOST_TEST_EQ(dropped(R"({"type":"integer","minimum":1})", d::draft4),
                  R"({"minimum":1,"x-webcpp-dropped":["type"]})");
    BOOST_TEST_EQ(dropped(prefix_and_items, d::openapi3_0),
                  R"({"x-webcpp-dropped":["prefixItems","items"]})");
    for (const d target : {d::draft6, d::draft7}) {
        BOOST_TEST_EQ(dropped(contains_bounds, target),
                      R"({"contains":{},"x-webcpp-dropped":["minContains","maxContains"]})");
    }
    for (const d target : {d::draft4, d::openapi3_0}) {
        BOOST_TEST_EQ(dropped(contains_bounds, target),
                      R"({"x-webcpp-dropped":["contains","minContains","maxContains"]})");
    }
    BOOST_TEST_EQ(
        dropped(R"({"dependentRequired":{"a":["b"]},"dependentSchemas":{"a":{}}})", d::draft7),
        R"({"dependencies":{"a":["b"]},"x-webcpp-dropped":["dependentSchemas"]})");
    BOOST_TEST_EQ(
        dropped(R"({"x-webcpp-dropped":["previous"],"unevaluatedProperties":false})", d::draft7),
        R"({"x-webcpp-dropped":["previous","unevaluatedProperties"]})");
    BOOST_TEST_EQ(
        dropped(R"({"unevaluatedProperties":false,"x-webcpp-dropped":["previous",1]})", d::draft7),
        R"({"x-webcpp-dropped":["unevaluatedProperties","x-webcpp-dropped"]})");
    BOOST_TEST_EQ(dropped(R"({"x-webcpp-dropped":{"note":1}})", d::draft7),
                  R"({"x-webcpp-dropped":{"note":1}})");
    BOOST_TEST_EQ(
        dropped(R"({"x-webcpp-dropped":["root"],)"
                R"("properties":{"a":{"x-webcpp-dropped":["child"],"unevaluatedProperties":false},)"
                R"("b":{"unevaluatedItems":false}}})",
                d::draft7),
        R"({"x-webcpp-dropped":["root"],)"
        R"("properties":{"a":{"x-webcpp-dropped":["child","unevaluatedProperties"]},)"
        R"("b":{"x-webcpp-dropped":["unevaluatedItems"]}}})");
}

// Drafts 4 to 7 read nothing beside a `$ref`: neither the node's id or anchor, nor the ids inside
// its definitions. The reference goes into an `allOf`, so that what the node declares is read.
void what_a_reference_would_hide() {
    struct cell {
        std::string_view source;
        std::string_view expected;
    };

    constexpr auto cells = std::to_array<cell>({
        // the id of an embedded resource, and a pointer inside it
        {
            .source =
                R"({"$id":"http://x/root","$defs":{"b":{"$id":"http://y/b","$ref":"#/$defs/c",)"
                R"("$defs":{"c":{"type":"string"}}}},"properties":{"p":{"$ref":"http://y/b"}}})",
            .expected = R"({"$id":"http://x/root","definitions":{"b":{"$id":"http://y/b",)"
                        R"("allOf":[{"$ref":"#/definitions/c"}],)"
                        R"("definitions":{"c":{"type":"string"}}}},)"
                        R"("properties":{"p":{"$ref":"http://y/b"}}})",
        },
        // an anchor
        {
            .source =
                R"({"$defs":{"b":{"$anchor":"foo","$ref":"#/$defs/c"},"c":{"type":"string"}},)"
                R"("properties":{"p":{"$ref":"#foo"}}})",
            .expected =
                R"({"definitions":{"b":{"$id":"#foo","allOf":[{"$ref":"#/definitions/c"}]},)"
                R"("c":{"type":"string"}},"properties":{"p":{"$ref":"#/definitions/b"}}})",
        },
        // a resource inside the root's definitions
        {
            .source = R"({"$ref":"http://y/b","$defs":{"b":{"$id":"http://y/b","type":"string"}}})",
            .expected = R"({"allOf":[{"$ref":"http://y/b"}],)"
                        R"("definitions":{"b":{"$id":"http://y/b","type":"string"}}})",
        },
        // annotations, and definitions that declare nothing, stay beside the reference
        {
            .source = R"({"$ref":"#/$defs/a","title":"T","$defs":{"a":{"type":"string"}}})",
            .expected = R"({"$ref":"#/definitions/a","title":"T",)"
                        R"("definitions":{"a":{"type":"string"}}})",
        },
    });
    for (const cell& c : cells) {
        const auto document = validator.load(boost::json::parse(c.source));
        if (!BOOST_TEST(document.has_value())) {
            continue;
        }
        for (const js::dialect target : {d::draft7, d::draft6}) {
            BOOST_TEST_EQ(text_of(js::emit(*document, target, bare)), c.expected);
        }
        // the dialects that read a reference's siblings keep it as it was
        BOOST_TEST_EQ(text_of(js::emit(*document, d::draft2020_12, bare)).find(R"("allOf")"),
                      std::string::npos);
    }
}

// The root of a document that a base URI alone names writes it, and a reference with it.
void a_reference_beside_a_base_uri() {
    const auto document =
        validator.load(boost::json::parse(R"({"$ref":"#/$defs/a","$defs":{"a":{}}})"),
                       {.base_uri = "http://x/root"});
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    BOOST_TEST_EQ(text_of(js::emit(*document, d::draft4, bare)),
                  R"({"id":"http://x/root","allOf":[{"$ref":"#/definitions/a"}],)"
                  R"("definitions":{"a":{}}})");
}

// OpenAPI 3.0 has no id, so a URI of a schema written in it is that of the options, and nothing the
// output loses; the `$id` of another dialect is.
void openapi_leaves_the_base_uri_out() {
    const js::validator_for<js::openapi3_0> openapi;
    const auto document =
        openapi.load(boost::json::parse(R"({"type":"object","properties":{"a":{"$ref":"#"}}})"),
                     {.base_uri = "http://x/root"});
    if (BOOST_TEST(document.has_value())) {
        const auto out = js::emit(*document, d::openapi3_0, bare);
        const auto without = openapi.load(
            boost::json::parse(R"({"type":"object","properties":{"a":{"$ref":"#"}}})"));
        BOOST_TEST_EQ(text_of(out), text_of(js::emit(*without, d::openapi3_0, bare)));
        BOOST_TEST(out.has_value());
        // another target says it
        BOOST_TEST(
            text_of(js::emit(*document, d::draft2020_12, bare)).find(R"("$id":"http://x/root")") !=
            std::string::npos);
    }
    const auto named = validator.load(boost::json::parse(R"({"$id":"http://x/root"})"));
    const auto refused = js::emit(*named, d::openapi3_0, bare);
    BOOST_TEST(refused.has_error() && refused.error().code == js::errc::unrepresentable);
}

// A subschema emitted alone keeps the URI of its resource when a document it embeds refers back
// into that resource, whose schemas are now the output's.
void a_subschema_referred_back_to() {
    const auto document = validator.load(
        boost::json::parse(R"({"$id":"http://x/root","$defs":{"b":{"$id":"http://y/b",)"
                           R"("items":{"$ref":"http://x/root#/$defs/c"}},"c":{"type":"string"}},)"
                           R"("properties":{"p":{"$ref":"http://y/b"}}})"));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out =
        js::emit(*document, property_node(*document, "p"), js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(text_of(out),
                  R"({"$id":"http://x/root","$ref":"http://y/b","$defs":{)"
                  R"("__schema0":{"type":"string"},"__resource0":{"$id":"http://y/b",)"
                  R"("items":{"$ref":"http://x/root#/$defs/__schema0"}}}})");
    if (!out) {
        return;
    }
    const auto reloaded = compile_for_verdicts(out->schema);
    if (BOOST_TEST(reloaded.has_value())) {
        BOOST_TEST(reloaded->is_valid(boost::json::parse(R"(["a"])")));
        BOOST_TEST(!reloaded->is_valid(boost::json::parse("[1]")));
    }
}

// OpenAPI 3.0 has no `$defs`: the definitions are the components the caller places, and every
// reference is to one of them.
void components_of_openapi() {
    const auto parsed = js::parse(defs_ref);
    if (!BOOST_TEST(parsed.has_value())) {
        return;
    }
    const auto document = validator.load(*parsed);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out = js::emit(*document, d::openapi3_0, bare);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    BOOST_TEST_EQ(boost::json::serialize(out->components), R"({"a":{"type":"string"}})");
    BOOST_TEST_EQ(boost::json::serialize(out->schema), R"({"$ref":"#/components/schemas/a"})");

    // the other targets leave them null
    const auto plain = js::emit(*document, d::draft7, bare);
    if (!BOOST_TEST(plain.has_value())) {
        return;
    }
    BOOST_TEST(plain->components.empty());
}

// The nodes shared, the definitions and the resources of another document are all in them.
void components_from_another_document() {
    js::registry registry;
    BOOST_TEST(registry.add("urn:ext", boost::json::parse(R"({"type":"integer"})")).has_value());
    const js::compile_options with_registry{.registry = &registry};
    const auto big =
        js::parse(R"({"$defs":{"d":{"type":"string"}},"properties":{"a":{"$ref":"#/properties/b"},)"
                  R"("b":{"type":"boolean"},"c":{"$ref":"urn:ext"},"e":{"$ref":"#/$defs/d"}}})");
    if (!BOOST_TEST(big.has_value())) {
        return;
    }
    const auto document_with = validator.load(*big, with_registry);
    if (!BOOST_TEST(document_with.has_value())) {
        return;
    }
    const auto all = js::emit(*document_with, d::openapi3_0, bare);
    if (!BOOST_TEST(all.has_value())) {
        return;
    }
    BOOST_TEST_EQ(boost::json::serialize(all->schema),
                  R"({"properties":{"a":{"$ref":"#/components/schemas/__schema0"},)"
                  R"("b":{"$ref":"#/components/schemas/__schema0"},)"
                  R"("c":{"$ref":"#/components/schemas/__resource0"},)"
                  R"("e":{"$ref":"#/components/schemas/d"}}})");
    BOOST_TEST_EQ(boost::json::serialize(all->components),
                  R"({"d":{"type":"string"},"__schema0":{"type":"boolean"},)"
                  R"("__resource0":{"type":"integer"}})");
}

// A node inside a resource of another document is a component too, wherever it is.
void components_inside_another_document() {
    js::registry inner;
    BOOST_TEST(inner.add("urn:in", boost::json::parse(R"({"properties":{"a":{"type":"integer"}}})"))
                   .has_value());
    const js::compile_options with_inner{.registry = &inner};
    const auto into =
        js::parse(R"({"properties":{"p":{"$ref":"urn:in#/properties/a"},"q":{"$ref":"urn:in"}}})");
    if (!BOOST_TEST(into.has_value())) {
        return;
    }
    const auto document_into = validator.load(*into, with_inner);
    if (!BOOST_TEST(document_into.has_value())) {
        return;
    }
    const auto both = js::emit(*document_into, d::openapi3_0, bare);
    if (!BOOST_TEST(both.has_value())) {
        return;
    }
    BOOST_TEST_EQ(boost::json::serialize(both->schema),
                  R"({"properties":{"p":{"$ref":"#/components/schemas/__schema0"},)"
                  R"("q":{"$ref":"#/components/schemas/__resource0"}}})");
    BOOST_TEST_EQ(boost::json::serialize(both->components),
                  R"({"__schema0":{"type":"integer"},"__resource0":{"properties":{"a":)"
                  R"({"$ref":"#/components/schemas/__schema0"}}}})");
}

// A definition of such a resource is one too, which has no name there.
void components_from_definitions_of_another_document() {
    js::registry defining;
    BOOST_TEST(defining.add("urn:d", boost::json::parse(R"({"$defs":{"x":{"type":"string"}}})"))
                   .has_value());
    const js::compile_options with_defining{.registry = &defining};
    const auto into_definitions = js::parse(R"({"$ref":"urn:d#/$defs/x"})");
    if (!BOOST_TEST(into_definitions.has_value())) {
        return;
    }
    const auto document_definitions = validator.load(*into_definitions, with_defining);
    if (BOOST_TEST(document_definitions.has_value())) {
        const auto defined = js::emit(*document_definitions, d::openapi3_0, bare);
        if (BOOST_TEST(defined.has_value())) {
            BOOST_TEST_EQ(boost::json::serialize(defined->schema),
                          R"({"$ref":"#/components/schemas/__schema0"})");
            BOOST_TEST_EQ(boost::json::serialize(defined->components),
                          R"({"__schema0":{"type":"string"},"__resource0":{}})");
        }
    }
}

// A resource nested in the schema keeps its place unless something refers to it, and then it is a
// component, without the `$id` that OpenAPI 3.0 has no word for.
void nested_resource_in_openapi() {
    const js::emit_options drop{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    const auto parsed =
        js::parse(R"({"properties":{"x":{"$id":"urn:n","type":"string"},"y":{"$ref":"urn:n"}}})");
    if (!BOOST_TEST(parsed.has_value())) {
        return;
    }
    const auto document = validator.load(*parsed);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    BOOST_TEST_EQ(text_of(js::emit(*document, d::openapi3_0, bare)), "!");
    const auto out = js::emit(*document, d::openapi3_0, drop);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    BOOST_TEST_EQ(boost::json::serialize(out->schema),
                  R"({"properties":{"x":{"$ref":"#/components/schemas/__schema0"},)"
                  R"("y":{"$ref":"#/components/schemas/__schema0"}}})");
    BOOST_TEST_EQ(boost::json::serialize(out->components),
                  R"({"__schema0":{"type":"string","x-webcpp-dropped":["$id"]}})");
}

// A definition below the root is not a component: it has no name there, and what refers to
// it is written under one.
void nested_definitions_in_openapi() {
    const auto parsed = js::parse(
        R"({"properties":{"x":{"$defs":{"n":{"type":"string"}}},"y":{"$ref":"#/properties/x/$defs/n"}}})");
    if (!BOOST_TEST(parsed.has_value())) {
        return;
    }
    const auto document = validator.load(*parsed);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out = js::emit(*document, d::openapi3_0, bare);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    BOOST_TEST_EQ(boost::json::serialize(out->schema),
                  R"({"properties":{"x":{},"y":{"$ref":"#/components/schemas/__schema0"}}})");
    BOOST_TEST_EQ(boost::json::serialize(out->components), R"({"__schema0":{"type":"string"}})");
}

void unrepresentable_openapi_keywords() {
    for (const std::string_view name :
         {"patternProperties", "contentEncoding", "contentMediaType", "contentSchema"}) {
        boost::json::object schema;
        if (name == "patternProperties") {
            schema.emplace(name, boost::json::parse(R"({"^x":true})"));
        } else if (name == "contentSchema") {
            schema.emplace(name, boost::json::object{});
        } else {
            schema.emplace(name, "text/plain");
        }
        const auto document = validator.load(boost::json::object{{"properties", {{"a", schema}}}});
        if (!BOOST_TEST(document.has_value())) {
            continue;
        }
        const auto out = js::emit(*document, d::openapi3_0, bare);
        if (BOOST_TEST(!out)) {
            BOOST_TEST(out.error().code == js::errc::unrepresentable);
            BOOST_TEST_EQ(std::string_view(out.error().where), "/properties/a");
            BOOST_TEST_EQ(std::string_view(out.error().what), name);
        }
    }

    const ir::payload user = ir::user_payload{.vocabulary = 1, .keyword = 2};
    ir::value_id source = ir::no_value;
    const auto extension = holding(k::user, "x-user", user, false, &source);
    BOOST_TEST_EQ(text_of(js::emit(extension, d::openapi3_0, bare)), R"({"x-user":{"a":1}})");
    const auto custom = holding(k::user, "user-rule", user, false, &source);
    BOOST_TEST_EQ(text_of(js::emit(custom, d::openapi3_0, bare)), "!");

    const js::emit_options drop{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    BOOST_TEST_EQ(text_of(js::emit(custom, d::openapi3_0, drop)),
                  R"({"x-webcpp-dropped":["user-rule"]})");
    const auto content = validator.load(boost::json::parse(
        R"({"contentEncoding":"base64","contentMediaType":"text/plain","contentSchema":{}})"));
    if (BOOST_TEST(content.has_value())) {
        BOOST_TEST_EQ(
            text_of(js::emit(*content, d::openapi3_0, drop)),
            R"({"x-webcpp-dropped":["contentEncoding","contentMediaType","contentSchema"]})");
    }
}

void openapi_drops_applicators() {
    const js::emit_options drop{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    // A retained reference can still reach a dropped keyword's child. The other child's
    // reference to the root has no place in the output.
    const auto document = validator.load(boost::json::parse(R"({
        "patternProperties": {"^a": {"type": "string"}, "^b": {"$ref": "#"}},
        "additionalProperties": false,
        "properties": {"a": {"$ref": "#/patternProperties/%5Ea"}}
    })"));
    if (BOOST_TEST(document.has_value())) {
        const auto out = js::emit(*document, d::openapi3_0, drop);
        if (BOOST_TEST(out.has_value())) {
            BOOST_TEST_EQ(text_of(out),
                          R"({"properties":{"a":{"$ref":"#/components/schemas/__schema0"}},)"
                          R"("x-webcpp-dropped":["patternProperties","additionalProperties"]})");
            BOOST_TEST_EQ(boost::json::serialize(out->components),
                          R"({"__schema0":{"type":"string"}})");
        }
    }

    const auto tuple = validator.load(
        boost::json::parse(R"({"type":"array","prefixItems":[{"type":"integer"}],"items":false})"));
    if (BOOST_TEST(tuple.has_value())) {
        BOOST_TEST_EQ(text_of(js::emit(*tuple, d::openapi3_0, drop)),
                      R"({"type":"array","items":{},"x-webcpp-dropped":["prefixItems","items"]})");
    }
    const auto vacuous = validator.load(
        boost::json::parse(R"({"patternProperties":{"^a":false},"additionalProperties":true})"));
    if (BOOST_TEST(vacuous.has_value())) {
        BOOST_TEST_EQ(text_of(js::emit(*vacuous, d::openapi3_0, drop)),
                      R"({"additionalProperties":true,"x-webcpp-dropped":["patternProperties"]})");
    }
}

void openapi_reference_siblings() {
    const auto annotated = validator.load(boost::json::parse(
        R"({"$defs":{"a":{}},"$ref":"#/$defs/a","description":"A","x-note":1})"));
    if (BOOST_TEST(annotated.has_value())) {
        BOOST_TEST_EQ(
            text_of(js::emit(*annotated, d::openapi3_0, bare)),
            R"({"allOf":[{"$ref":"#/components/schemas/a"}],"description":"A","x-note":1})");
    }

    const js::emit_options drop{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    const auto reported = validator.load(boost::json::parse(
        R"({"$defs":{"a":{}},"$ref":"#/$defs/a","x-webcpp-dropped":["old"],"foo":1})"));
    if (BOOST_TEST(reported.has_value())) {
        BOOST_TEST_EQ(
            text_of(js::emit(*reported, d::openapi3_0, drop)),
            R"({"allOf":[{"$ref":"#/components/schemas/a"}],"x-webcpp-dropped":["old","foo"]})");
    }
    const auto identified = validator.load(
        boost::json::parse(R"({"$id":"urn:identified","$defs":{"a":{}},"$ref":"#/$defs/a"})"));
    if (BOOST_TEST(identified.has_value())) {
        BOOST_TEST_EQ(
            text_of(js::emit(*identified, d::openapi3_0, drop)),
            R"({"allOf":[{"$ref":"#/components/schemas/a"}],"x-webcpp-dropped":["$id"]})");
    }
}

void openapi_recursive_root() {
    const auto source = boost::json::parse(R"({
        "type": "object",
        "required": ["name"],
        "$defs": {
            "__schema0": {"type": "string"},
            "next/part~": {
                "type": "object",
                "required": ["parent"],
                "properties": {"parent": {"$ref": "#"}}
            }
        },
        "properties": {
            "name": {"$ref": "#/$defs/__schema0"},
            "child": {"$ref": "#"},
            "next": {"$ref": "#/$defs/next~1part~0"}
        }
    })");
    const auto original = compile_for_verdicts(source);
    if (!BOOST_TEST(original.has_value())) {
        return;
    }
    const auto out = js::emit(original->ir(), d::openapi3_0, bare);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    if (!BOOST_TEST(text_of(out) == R"({"$ref":"#/components/schemas/__schema2"})")) {
        return;
    }
    BOOST_TEST_EQ(
        boost::json::serialize(out->components),
        R"({"__schema0":{"type":"string"},)"
        R"("__schema1":{"type":"object","required":["parent"],)"
        R"("properties":{"parent":{"$ref":"#/components/schemas/__schema2"}}},)"
        R"("__schema2":{"type":"object","required":["name"],)"
        R"("properties":{"name":{"$ref":"#/components/schemas/__schema0"},)"
        R"("child":{"$ref":"#/components/schemas/__schema2"},"next":{"$ref":"#/components/schemas/__schema1"}}}})");

    // Install the emitted result at the addresses it names, then resolve from that document.
    boost::json::object schemas = out->components;
    schemas.emplace("Entry", out->schema);
    const boost::json::value api = boost::json::object{
        {"openapi", "3.0.4"},
        {"info", {{"title", "Recursive schema"}, {"version", "1"}}},
        {"paths", boost::json::object{}},
        {"components", {{"schemas", std::move(schemas)}}},
    };
    boost::system::error_code ec;
    const auto& address = out->schema.at("$ref").as_string();
    const auto* destination = api.find_pointer(std::string_view(address).substr(1), ec);
    if (!BOOST_TEST(destination != nullptr)) {
        return;
    }
    BOOST_TEST(*destination == out->components.at("__schema2"));

    js::registry registry;
    if (!BOOST_TEST(registry.add("urn:api", api).has_value())) {
        return;
    }
    const auto reloaded =
        every_dialect.compile(boost::json::parse(R"({"$ref":"urn:api#/components/schemas/Entry"})"),
                              {.registry = &registry, .default_dialect = js::dialect::openapi3_0});
    if (BOOST_TEST(reloaded.has_value())) {
        check_round_trip_verdict(
            *original, *reloaded,
            R"({"name":"a","child":{"name":"b"},"next":{"parent":{"name":"c"}}})", true);
        check_round_trip_verdict(*original, *reloaded, R"({"name":"a","child":{"name":1}})", false);
        check_round_trip_verdict(*original, *reloaded, R"({"name":"a","next":{"parent":{}}})",
                                 false);
    }
}

void openapi_recursive_subschema() {
    const auto document = validator.load(
        boost::json::parse(R"({"$defs":{"sub":{"type":"array","items":{"$ref":"#/$defs/sub"}}}})"));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto& definitions = *document->find(document->root(), k::defs);
    const auto root =
        document->entries(std::get<ir::named_subschemas>(definitions.data).entries).front().schema;
    const auto out = js::emit(*document, root, d::openapi3_0, bare);
    if (BOOST_TEST(out.has_value())) {
        BOOST_TEST_EQ(text_of(out), R"({"$ref":"#/components/schemas/__schema0"})");
        BOOST_TEST_EQ(
            boost::json::serialize(out->components),
            R"({"__schema0":{"type":"array","items":{"$ref":"#/components/schemas/__schema0"}}})");
    }
}

// A registry with a whole OpenAPI 3.0 document of the `schemas` under each of `uris`.
js::registry with_whole_documents(std::string_view schemas,
                                  std::initializer_list<std::string_view> uris = {"urn:api"}) {
    js::registry registry;
    const std::string document = R"({"openapi":"3.0.3","info":{"title":"T","version":"1"},)"
                                 R"("paths":{},"components":{"schemas":)" +
                                 std::string(schemas) + "}}";
    for (const std::string_view uri : uris) {
        BOOST_TEST(registry.add(uri, boost::json::parse(document)).has_value());
    }
    return registry;
}

js::result<ir::document> load_beside(js::registry& registry, std::string_view schema,
                                     js::dialect dialect = js::dialect::openapi3_0) {
    return every_dialect.load(boost::json::parse(schema),
                              {.registry = &registry, .default_dialect = dialect});
}

// The schema, then its components, of `schema` written in OpenAPI 3.0.
std::string components_text(js::registry& registry, std::string_view schema,
                            js::dialect dialect = js::dialect::openapi3_0) {
    const auto document = load_beside(registry, schema, dialect);
    if (!BOOST_TEST(document.has_value())) {
        return "load failed";
    }
    const auto out = js::emit(*document, d::openapi3_0, bare);
    return out ? text_of(out) + ' ' + boost::json::serialize(out->components) : text_of(out);
}

// A schema of a whole document is a component of the output, under the name it had there; the
// document itself, which is no schema, is none.
void components_of_a_whole_document() {
    js::registry registry = with_whole_documents(
        R"({"Pet":{"type":"object","properties":{"tag":{"$ref":"#/components/schemas/Tag"},)"
        R"("name":{"type":"string","nullable":true},"next":{"$ref":"#/components/schemas/Pet"}}},)"
        R"("Tag":{"type":"string"},"Other":{"type":"integer"}})");
    constexpr std::string_view source =
        R"({"type":"object","properties":{"a":{"$ref":"urn:api#/components/schemas/Pet"},)"
        R"("b":{"$ref":"urn:api#/components/schemas/Pet"}}})";
    const auto document = load_beside(registry, source);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out = js::emit(*document, d::openapi3_0, bare);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    BOOST_TEST_EQ(boost::json::serialize(out->schema),
                  R"({"type":"object","properties":{"a":{"$ref":"#/components/schemas/Pet"},)"
                  R"("b":{"$ref":"#/components/schemas/Pet"}}})");
    BOOST_TEST_EQ(
        boost::json::serialize(out->components),
        R"({"Pet":{"type":"object","properties":{"tag":{"$ref":"#/components/schemas/Tag"},)"
        R"("name":{"type":"string","nullable":true},"next":{"$ref":"#/components/schemas/Pet"}}},)"
        R"("Tag":{"type":"string"}})");

    // `Pet` alone, which refers to itself, is its own component.
    const ir::keyword* properties = document->find(document->root(), k::properties);
    const ir::node_id a =
        document->entries(std::get<ir::named_subschemas>(properties->data).entries)[0].schema;
    const ir::node_id pet = std::get<ir::reference>(document->find(a, k::ref)->data).target;
    const auto alone = js::emit(*document, pet, d::openapi3_0, bare);
    if (BOOST_TEST(alone.has_value())) {
        BOOST_TEST_EQ(text_of(alone), R"({"$ref":"#/components/schemas/Pet"})");
        BOOST_TEST(alone->components == out->components);
    }

    // Placed in a whole document again, they are read as the same schema, and written the same.
    boost::json::object schemas = out->components;
    schemas.emplace("Entry", out->schema);
    js::registry placed = with_whole_documents(boost::json::serialize(schemas));
    const auto again = load_beside(placed, R"({"$ref":"urn:api#/components/schemas/Entry"})");
    if (!BOOST_TEST(again.has_value())) {
        return;
    }
    const auto* entry = std::get_if<ir::reference>(&again->find(again->root(), k::ref)->data);
    BOOST_TEST(ir::equivalent(*document, document->root(), *again, entry->target));
    const auto rewritten = js::emit(*again, entry->target, d::openapi3_0, bare);
    if (BOOST_TEST(rewritten.has_value())) {
        BOOST_TEST(rewritten->schema == out->schema);
        BOOST_TEST(rewritten->components == out->components);
    }
}

// A name is kept when OpenAPI 3.0 allows it and nothing before it has it; a generated one skips
// those kept.
void names_of_a_whole_document() {
    js::registry two = with_whole_documents(
        R"({"Pet":{"type":"string"},"a b":{"type":"integer"},"Cat":{"properties":)"
        R"({"in":{"type":"boolean"}}},"__schema0":{"type":"number"},"__resource0":{}})",
        {"urn:one", "urn:two"});
    BOOST_TEST(two.add("urn:plain", boost::json::parse(R"({"type":"array","items":{}})")));
    BOOST_TEST_EQ(components_text(two, R"({"properties":{)"
                                       R"("a":{"$ref":"urn:one#/components/schemas/Pet"},)"
                                       R"("b":{"$ref":"urn:two#/components/schemas/Pet"},)"
                                       R"("c":{"$ref":"urn:one#/components/schemas/a%20b"},)"
                                       R"("d":{"$ref":"urn:two#/components/schemas/__schema0"},)"
                                       R"("e":{"$ref":"urn:one#/components/schemas/__resource0"},)"
                                       R"("f":{"$ref":"urn:plain"}}})"),
                  R"({"properties":{"a":{"$ref":"#/components/schemas/Pet"},)"
                  R"("b":{"$ref":"#/components/schemas/__schema1"},)"
                  R"("c":{"$ref":"#/components/schemas/__schema2"},)"
                  R"("d":{"$ref":"#/components/schemas/__schema0"},)"
                  R"("e":{"$ref":"#/components/schemas/__resource0"},)"
                  R"("f":{"$ref":"#/components/schemas/__resource1"}}} )"
                  R"({"Pet":{"type":"string"},"__schema1":{"type":"string"},)"
                  R"("__schema2":{"type":"integer"},"__schema0":{"type":"number"},)"
                  R"("__resource0":{},"__resource1":{"type":"array","items":{}}})");
    // a schema inside a component has no name of its own there
    BOOST_TEST_EQ(
        components_text(two, R"({"$ref":"urn:one#/components/schemas/Cat/properties/in"})"),
        R"({"$ref":"#/components/schemas/__schema0"} {"__schema0":{"type":"boolean"}})");
    // the root's definitions come first
    BOOST_TEST_EQ(components_text(two,
                                  R"({"$defs":{"Pet":{"type":"null"},"x":{"type":"object"}},)"
                                  R"("$ref":"urn:one#/components/schemas/Pet"})",
                                  js::dialect::draft2020_12),
                  "!");
    BOOST_TEST_EQ(components_text(two,
                                  R"({"$defs":{"Pet":{"type":"object"}},)"
                                  R"("$ref":"urn:one#/components/schemas/Pet"})",
                                  js::dialect::draft2020_12),
                  R"({"$ref":"#/components/schemas/__schema0"} )"
                  R"({"Pet":{"type":"object"},"__schema0":{"type":"string"}})");
}

// Only a member of `/components/schemas` has a name there: one of the same three steps elsewhere
// has none, and a document that is an empty schema is a component when a reference names it.
void schemas_outside_the_components() {
    js::registry registry;
    BOOST_TEST(registry
                   .add("urn:api", boost::json::parse(R"({"openapi":"3.0.3",)"
                                                      R"("components":{"x-more":{"Pet":{}}},)"
                                                      R"("x-lib":{"schemas":{"Pet":{}},)"
                                                      R"("components":{"schemas":{"Pet":{}}}}})"))
                   .has_value());
    BOOST_TEST(registry.add("urn:empty", boost::json::parse("{}")).has_value());
    for (const std::string_view uri : {
             "urn:api#/components/x-more/Pet",
             "urn:api#/x-lib/schemas/Pet",
             "urn:api#/x-lib/components/schemas/Pet",
         }) {
        BOOST_TEST_EQ(components_text(registry, R"({"$ref":")" + std::string(uri) + R"("})"),
                      R"({"$ref":"#/components/schemas/__schema0"} {"__schema0":{}})");
    }
    BOOST_TEST_EQ(components_text(registry, R"({"$ref":"urn:empty"})"),
                  R"({"$ref":"#/components/schemas/__resource0"} {"__resource0":{}})");
}

// A schema another file refers back to is emitted alone: OpenAPI 3.0 names its component, and needs
// no URI for it, which JSON Schema does.
void a_component_another_file_refers_to() {
    js::registry registry;
    BOOST_TEST(registry
                   .add("http://o/api.json",
                        boost::json::parse(R"({"openapi":"3.0.3","components":{"schemas":{)"
                                           R"("Pet":{"properties":{"owner":)"
                                           R"({"$ref":"owner.json"}}}}}})"))
                   .has_value());
    BOOST_TEST(registry
                   .add("http://o/owner.json",
                        boost::json::parse(R"({"properties":{"pet":)"
                                           R"({"$ref":"api.json#/components/schemas/Pet"}}})"))
                   .has_value());
    const auto document =
        load_beside(registry, R"({"$ref":"http://o/api.json#/components/schemas/Pet"})");
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto* pet = std::get_if<ir::reference>(&document->find(document->root(), k::ref)->data);
    const auto out = js::emit(*document, pet->target, d::openapi3_0, bare);
    BOOST_TEST_EQ(text_of(out), R"({"$ref":"#/components/schemas/Pet"})");
    if (out) {
        BOOST_TEST_EQ(
            boost::json::serialize(out->components),
            R"({"Pet":{"properties":{"owner":{"$ref":"#/components/schemas/__resource0"}}},)"
            R"("__resource0":{"properties":{"pet":{"$ref":"#/components/schemas/Pet"}}}})");
    }
    const auto alone = js::emit(*document, pet->target, d::draft2020_12);
    if (BOOST_TEST(alone.has_value())) {
        BOOST_TEST_EQ(alone->schema.at("$id").as_string(), "http://o/api.json");
        const auto again = every_dialect.load(alone->schema);
        BOOST_TEST(again.has_value() &&
                   ir::equivalent(*document, pet->target, *again, again->root()));
    }
}

// JSON Schema has the document as a resource whose definitions are the schemas, in every dialect.
void a_whole_document_in_json_schema() {
    js::registry registry = with_whole_documents(
        R"({"a":{"type":"object","properties":{"b":{"$ref":"#/components/schemas/b"}}},)"
        R"("b":{"type":"string","nullable":true}})");
    const auto document =
        load_beside(registry, R"({"not":{"$ref":"urn:api#/components/schemas/a"}})");
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    BOOST_TEST_EQ(
        text_of(js::emit(*document, d::draft2020_12, bare)),
        R"({"not":{"$ref":"urn:api#/$defs/__schema0"},"$defs":{"__resource0":{"$id":"urn:api",)"
        R"("$defs":{"__schema0":{"type":"object","properties":{"b":{"$ref":"#/$defs/__schema1"}}},)"
        R"("__schema1":{"type":["null","string"]}}}}})");
    for (const js::dialect target :
         {d::draft2020_12, d::draft2019_09, d::draft7, d::draft6, d::draft4}) {
        const auto out = js::emit(*document, target);
        if (!BOOST_TEST(out.has_value())) {
            continue;
        }
        const auto again = every_dialect.load(out->schema);
        BOOST_TEST(again.has_value() &&
                   ir::equivalent(*document, document->root(), *again, again->root()));
    }
}

// An ignored keyword in a document read in `source`.
ir::document ignoring(js::dialect source) {
    ir::document doc;
    const ir::resource_id resource = root_resource(doc, source);
    const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
    const ir::value_id value = doc.add_value(boost::json::parse("1"));
    const std::array keywords{make(doc, k::ignored, "foo", ir::constant{.value = value})};
    doc.define(root, ir::node_kind::object, keywords);
    doc.set_root(root);
    return doc;
}

// A `format` its vocabulary makes assert: no official meta-schema has one assert, so the schema
// written would accept what this one refuses.
void a_format_that_asserts() {
    const js::emit_options drop{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    const auto of = [](bool assertion) {
        ir::document doc;
        const ir::resource_id resource = root_resource(doc);
        const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
        const std::array keywords{
            make(doc, k::format, "format",
                 ir::format_payload{.name = doc.intern("date"), .assertion = assertion}),
        };
        doc.define(root, ir::node_kind::object, keywords);
        doc.set_root(root);
        return doc;
    };
    for (const js::dialect target : js::validator::dialects) {
        BOOST_TEST_EQ(text_of(js::emit(of(false), target, bare)), R"({"format":"date"})");
        BOOST_TEST_EQ(text_of(js::emit(of(true), target, bare)), "!");
        BOOST_TEST_EQ(text_of(js::emit(of(true), target, drop)),
                      R"({"x-webcpp-dropped":["format"]})");
    }
}

// A keyword that was only an annotation in the schema's own vocabularies, because a custom
// meta-schema switched its vocabulary off, is not written under a name the target reads as its
// own: the schema would then mean something else.
void unknown_keywords_the_target_reads() {
    const js::emit_options drop{
        .on_unrepresentable = js::unrepresentable::drop,
        .write_schema_keyword = false,
    };
    const auto named = [](std::string_view name) {
        ir::document doc;
        const ir::resource_id resource = root_resource(doc);
        const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
        const ir::value_id value = doc.add_value(boost::json::parse("10"));
        const std::array keywords{make(doc, k::unknown, name, ir::constant{.value = value})};
        doc.define(root, ir::node_kind::object, keywords);
        doc.set_root(root);
        return doc;
    };
    const ir::document minimum = named("minimum");
    BOOST_TEST_EQ(text_of(js::emit(minimum, d::draft2020_12, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(minimum, d::draft7, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(minimum, d::draft2020_12, drop)),
                  R"({"x-webcpp-dropped":["minimum"]})");
    BOOST_TEST_EQ(text_of(js::emit(named("x-minimum"), d::draft7, bare)), R"({"x-minimum":10})");
    // 2019-09 and 2020-12 read the older names of their keywords too, by default
    for (const std::string_view name : {"definitions", "dependencies"}) {
        for (const js::dialect target : {d::draft2020_12, d::draft2019_09}) {
            BOOST_TEST_EQ(text_of(js::emit(named(name), target, bare)), "!");
        }
    }
    BOOST_TEST_EQ(text_of(js::emit(named("definitions"), d::draft7, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(named("additionalItems"), d::draft2019_09, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(named("$recursiveRef"), d::draft2019_09, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(named("$recursiveRef"), d::draft2020_12, bare)),
                  R"({"$recursiveRef":10})");
    BOOST_TEST_EQ(text_of(js::emit(named("$id"), d::draft7, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(named("id"), d::draft7, bare)), R"({"id":10})");
    BOOST_TEST_EQ(text_of(js::emit(named("id"), d::draft4, bare)), "!");
    // an empty name is a name like any other; a keyword the target has no form for is only a name
    BOOST_TEST_EQ(text_of(js::emit(named(""), d::draft2020_12, bare)), R"({"":10})");
    BOOST_TEST_EQ(text_of(js::emit(named("unevaluatedItems"), d::draft2020_12, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(named("unevaluatedItems"), d::draft7, bare)),
                  R"({"unevaluatedItems":10})");
    BOOST_TEST_EQ(text_of(js::emit(named("$schema"), d::draft7, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(named("$anchor"), d::draft2020_12, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(named("$anchor"), d::draft7, bare)), R"({"$anchor":10})");
    BOOST_TEST_EQ(text_of(js::emit(named("$dynamicAnchor"), d::draft2020_12, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(named("$dynamicAnchor"), d::draft2019_09, bare)),
                  R"({"$dynamicAnchor":10})");
}

void openapi_names_in_json_schema() {
    constexpr auto sources = std::to_array<std::string_view>({
        R"({"example":1})",
        R"({"xml":{"name":"object"}})",
        R"({"discriminator":{"propertyName":"type"}})",
        R"({"externalDocs":{"url":"https://example.org"}})",
    });
    for (const std::string_view source : sources) {
        BOOST_TEST_EQ(emitted_text(source), source);
        round_trips(source);
    }
}

// JSON Schema targets can copy their ignored keywords. OpenAPI 3.0 omits them.
void ignored_keywords_in_every_dialect() {
    for (const js::dialect source : {d::draft4, d::draft7, d::draft2019_09, d::openapi3_0}) {
        const ir::document doc = ignoring(source);
        BOOST_TEST(doc.check().has_value());
        for (const js::dialect target : {d::draft4, d::draft7, d::draft2019_09, d::openapi3_0}) {
            const bool retained = target == source && target != d::openapi3_0;
            BOOST_TEST_EQ(text_of(js::emit(doc, target, bare)), retained ? R"({"foo":1})" : "{}");
        }
    }
}

// `source`, read as `from`, written in `target` without `$schema`; read again there, with the same
// options, it is the same schema.
std::string emitted_from(js::dialect from, std::string_view source, js::dialect target,
                         js::compile_options options = {}) {
    options.default_dialect = from;
    const auto document = every_dialect.load(boost::json::parse(source), options);
    if (!BOOST_TEST(document.has_value())) {
        return "load failed";
    }
    const auto out = js::emit(*document, target, bare);
    if (out) {
        options.default_dialect = target;
        const auto reloaded = every_dialect.load(out->schema, options);
        if (BOOST_TEST(reloaded.has_value())) {
            const bool same =
                ir::equivalent(*document, document->root(), *reloaded, reloaded->root());
            if (!BOOST_TEST(same)) {
                BOOST_LIGHTWEIGHT_TEST_OSTREAM << source << " became " << text_of(out) << '\n';
            }
        }
    }
    return text_of(out);
}

// What draft 7 does not read beside a `$ref` is written there again, but where the output needs its
// place, or wraps the reference, which would wake it.
void what_a_reference_hid() {
    constexpr std::string_view root =
        R"({"$ref":"#/definitions/a","minimum":5,"definitions":{"a":{"type":"string"},"b":1}})";
    for (const js::dialect old : {d::draft7, d::draft6}) {
        BOOST_TEST_EQ(emitted_from(old, root, old),
                      R"({"$ref":"#/definitions/__schema0","minimum":5,)"
                      R"("definitions":{"__schema0":{"type":"string"}}})");
        BOOST_TEST_EQ(emitted_from(old, root, old, {.base_uri = "http://x/root"}),
                      R"({"$id":"http://x/root","allOf":[{"$ref":"#/definitions/__schema0"}],)"
                      R"("definitions":{"__schema0":{"type":"string"}}})");
        BOOST_TEST_EQ(emitted_from(old, root, d::draft2020_12),
                      R"({"$ref":"#/$defs/__schema0","$defs":{"__schema0":{"type":"string"}}})");
        constexpr std::string_view inside =
            R"({"items":{"$ref":"#","$id":"http://y/","definitions":{"b":1},"minimum":"x"}})";
        BOOST_TEST_EQ(emitted_from(old, inside, old), inside);
    }
}

// An ignored keyword is not written again under a name the target reads by default, but where it
// means nothing.
void ignored_names_the_target_reads() {
    const js::compile_options ignoring{
        .unknown = js::unknown_keywords::ignore,
        .compatibility_keywords = false,
    };
    BOOST_TEST_EQ(emitted_from(d::draft2020_12, R"({"definitions":5,"foo":1,"dependencies":{}})",
                               d::draft2020_12, ignoring),
                  R"({"foo":1,"dependencies":{}})");
    for (const std::string_view inert : {
             R"({"additionalItems":false})",
             R"({"items":{},"additionalItems":{"minimum":1}})",
             R"({"dependencies":{},"foo":{"$ref":1}})",
         }) {
        BOOST_TEST_EQ(emitted_from(d::draft7, inert, d::draft7), inert);
    }
}

// Draft 4 and OpenAPI 3.0 have no boolean schemas, but a boolean in `additionalProperties`, and
// draft 4 in `additionalItems`.
void booleans_of_draft_4() {
    constexpr std::string_view closed = R"({"properties":{"a":{}},"additionalProperties":false})";
    constexpr std::string_view open = R"({"additionalProperties":true})";
    for (const js::dialect target : {d::draft4, d::openapi3_0}) {
        for (const std::string_view text : {closed, open}) {
            BOOST_TEST_EQ(emitted_from(target, text, target), text);
            BOOST_TEST_EQ(
                emitted_from(target, text, d::draft7),
                text == closed ? R"({"properties":{"a":{}},"additionalProperties":false})" : text);
        }
        BOOST_TEST_EQ(emitted_from(d::draft2020_12, open, target), open);
        // not a property of the name
        BOOST_TEST_EQ(text_of(js::emit(*every_dialect.load(boost::json::parse(
                                           R"({"properties":{"additionalProperties":false}})")),
                                       target, bare)),
                      R"({"properties":{"additionalProperties":{"not":{}}}})");
    }
    constexpr std::string_view tuple = R"({"items":[{"type":"string"}],"additionalItems":false})";
    BOOST_TEST_EQ(emitted_from(d::draft4, tuple, d::draft4), tuple);
    BOOST_TEST_EQ(emitted_from(d::draft7, tuple, d::draft4), tuple);
    BOOST_TEST_EQ(emitted_from(d::draft4, tuple, d::draft2020_12),
                  R"({"prefixItems":[{"type":"string"}],"items":false})");
}

// Draft 4's flags are written with their bound, and one that says nothing is written back where it
// says nothing again.
void flags_of_draft_4() {
    constexpr std::string_view flagged =
        R"({"maximum":3,"exclusiveMaximum":true,"minimum":1,"exclusiveMinimum":true})";
    BOOST_TEST_EQ(emitted_from(d::draft4, flagged, d::draft4), flagged);
    BOOST_TEST_EQ(emitted_from(d::openapi3_0, flagged, d::openapi3_0), flagged);
    BOOST_TEST_EQ(emitted_from(d::draft4, R"({"exclusiveMaximum":true,"maximum":3})", d::draft4),
                  R"({"maximum":3,"exclusiveMaximum":true})");
    BOOST_TEST_EQ(emitted_from(d::draft4, flagged, d::draft7),
                  R"({"exclusiveMaximum":3,"exclusiveMinimum":1})");
    for (const std::string_view inert : {
             R"({"maximum":3,"exclusiveMaximum":false})",
             R"({"exclusiveMinimum":true})",
             R"({"maximum":3,"exclusiveMinimum":true})",
         }) {
        BOOST_TEST_EQ(emitted_from(d::draft4, inert, d::draft4), inert);
    }
    BOOST_TEST_EQ(emitted_from(d::draft4, R"({"maximum":3,"exclusiveMaximum":false})", d::draft7),
                  R"({"maximum":3})");
}

// What OpenAPI 3.0 has of its own, read, written and read again; and its nullable type elsewhere.
void openapi_forms() {
    constexpr std::string_view own = R"({"type":"string","nullable":true,"example":"a",)"
                                     R"("xml":{"name":"b"},"x-c":1})";
    BOOST_TEST_EQ(emitted_from(d::openapi3_0, own, d::openapi3_0), own);
    BOOST_TEST_EQ(emitted_from(d::openapi3_0, R"({"type":"string","nullable":true})", d::draft7),
                  R"({"type":["null","string"]})");
    // `nullable` alone says nothing, and an ignored keyword is not written there.
    BOOST_TEST_EQ(emitted_from(d::openapi3_0, R"({"nullable":true})", d::openapi3_0), "{}");
}

// 2020-12 counts what `contains` matches as evaluated and 2019-09 does not, so with an
// `unevaluatedItems` to tell, neither says the other's.
void contains_that_evaluates() {
    constexpr std::string_view told = R"({"contains":{"type":"string"},"unevaluatedItems":false})";
    constexpr std::string_view alone = R"({"contains":{"type":"string"}})";
    BOOST_TEST_EQ(emitted_from(d::draft2020_12, told, d::draft2020_12), told);
    BOOST_TEST_EQ(emitted_from(d::draft2019_09, told, d::draft2019_09), told);
    BOOST_TEST_EQ(emitted_from(d::draft2020_12, told, d::draft2019_09), "!");
    BOOST_TEST_EQ(emitted_from(d::draft2019_09, told, d::draft2020_12), "!");
    for (const js::dialect target : {d::draft2020_12, d::draft2019_09, d::draft7}) {
        for (const js::dialect from : {d::draft2020_12, d::draft2019_09, d::draft7}) {
            const auto document =
                every_dialect.load(boost::json::parse(alone), {.default_dialect = from});
            BOOST_TEST_EQ(text_of(js::emit(*document, target, bare)), alone);
        }
    }
}

// 2020-12 has no `:` in an anchor's name, and 2019-09 no `_` before the rest.
void anchor_names_of_the_target() {
    constexpr std::string_view colon = R"({"$anchor":"a:b"})";
    constexpr std::string_view underscore = R"({"$anchor":"_a"})";
    BOOST_TEST_EQ(emitted_from(d::draft2019_09, colon, d::draft2019_09), colon);
    BOOST_TEST_EQ(emitted_from(d::draft2019_09, colon, d::draft7), R"({"$id":"#a:b"})");
    BOOST_TEST_EQ(emitted_from(d::draft2019_09, colon, d::draft2020_12), "!");
    BOOST_TEST_EQ(emitted_from(d::draft2020_12, underscore, d::draft2020_12), underscore);
    BOOST_TEST_EQ(emitted_from(d::draft2020_12, underscore, d::draft7), R"({"$id":"#_a"})");
    BOOST_TEST_EQ(emitted_from(d::draft2020_12, underscore, d::draft2019_09), "!");
}

// Draft 4's `integer` is its own, written only there; the others' is a number with no fraction.
void integer_in_draft_4() {
    const ir::payload old_integer =
        ir::types{.set = {.bits = ir::type_set::integer}, .integer_by_value = false};
    const ir::document doc = holding(k::type, "type", old_integer, false);
    BOOST_TEST_EQ(text_of(js::emit(doc, d::draft4, bare)), R"({"type":"integer"})");
    for (const js::dialect target : {d::draft6, d::draft7, d::draft2019_09, d::openapi3_0}) {
        BOOST_TEST_EQ(text_of(js::emit(doc, target, bare)), "!");
    }
}

// 2019-09's recursive reference and anchor, which only 2019-09 has a form for.
void recursive_forms_of_2019() {
    const ir::payload recursive = ir::dynamic_reference{
        .initial_target = ir::node_id{0},
        .uri = ir::string_id{},
        .anchor = ir::string_id{},
        .form = ir::dynamic_form::recursive,
        .bookended = true,
    };
    const ir::document reference = holding(k::dynamic_ref, "$recursiveRef", recursive, false);
    BOOST_TEST(
        text_of(js::emit(reference, d::draft2019_09, bare)).starts_with(R"({"$recursiveRef":)"));
    for (const js::dialect target : {d::draft4, d::draft7, d::draft2020_12, d::openapi3_0}) {
        BOOST_TEST_EQ(text_of(js::emit(reference, target, bare)), "!");
    }

    ir::document doc;
    const ir::resource_id resource = root_resource(doc);
    const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
    doc.define(root, ir::node_kind::object, {});
    doc.set_root(root);
    doc.add_anchor({.resource = resource, .name = doc.intern(""), .target = root, .dynamic = true});
    BOOST_TEST_EQ(text_of(js::emit(doc, d::draft2019_09, bare)), R"({"$recursiveAnchor":true})");
    BOOST_TEST_EQ(text_of(js::emit(doc, d::draft2020_12, bare)), "!");
    BOOST_TEST_EQ(text_of(js::emit(doc, d::draft7, bare)), "!");
}

// `$recursiveRef` is written from where its target now is. One that is looked up needs the root of
// a resource there, which a subschema emitted alone may leave behind.
void recursive_references() {
    constexpr std::string_view whole =
        R"({"$recursiveAnchor":true,"type":"object","additionalProperties":{"$recursiveRef":"#"}})";
    BOOST_TEST_EQ(emitted_from(d::draft2019_09, whole, d::draft2019_09), whole);
    for (const js::dialect target : {d::draft2020_12, d::draft7, d::draft4, d::openapi3_0}) {
        const auto document =
            every_dialect.load(boost::json::parse(whole), {.default_dialect = d::draft2019_09});
        BOOST_TEST_EQ(text_of(js::emit(*document, target, bare)), "!");
    }

    // the subschema `p`, whose reference leads back to the root it is no longer in
    const auto part = [](std::string_view anchor) {
        const auto document = every_dialect.load(
            boost::json::parse(
                R"({"$recursiveAnchor":)" + std::string(anchor) +
                R"(,"type":"object","properties":{"p":{"items":{"$recursiveRef":"#"}}}})"),
            {.default_dialect = d::draft2019_09});
        webcpp::test::require(BOOST_TEST(document.has_value()));
        return text_of(js::emit(*document, property_node(*document, "p"), d::draft2019_09, bare));
    };
    BOOST_TEST_EQ(part("false"),
                  R"({"items":{"$recursiveRef":"#/$defs/__schema0"},"$defs":{"__schema0":)"
                  R"({"type":"object","properties":{"p":{"$ref":"#"}}}}})");
    BOOST_TEST_EQ(part("true"), "!");
}

/** `{"not": {"not": ... leaf}}`, `depth` levels, in `storage`. */
boost::json::value nested(boost::json::monotonic_resource& storage, std::size_t depth,
                          std::string_view leaf) {
    boost::json::value v = boost::json::parse(leaf, &storage);
    for (std::size_t i = 0; i < depth; ++i) {
        boost::json::object outer(&storage);
        outer["not"] = std::move(v);
        v = std::move(outer);
    }
    return v;
}

/** A root that refers to `d1`, a chain of `length` definitions each of which refers to the next. */
boost::json::value chain(boost::json::monotonic_resource& storage, std::size_t length) {
    boost::json::object defs(&storage);
    for (std::size_t i = 1; i < length; ++i) {
        defs["d" + std::to_string(i)] =
            boost::json::object{{"$ref", "#/$defs/d" + std::to_string(i + 1)}};
    }
    defs["d" + std::to_string(length)] = boost::json::parse(R"({"type":"integer"})", &storage);
    boost::json::object schema(&storage);
    schema["$defs"] = std::move(defs);
    schema["$ref"] = "#/$defs/d1";
    return schema;
}

// The depth of a chain of `not`, counted without recursion, and the value that ends it.
std::size_t depth_of_nots(const boost::json::value& schema, const boost::json::value*& leaf) {
    std::size_t depth = 0;
    leaf = &schema;
    while (const boost::json::object* o = leaf->if_object()) {
        const boost::json::value* inner = o->if_contains("not");
        if (inner == nullptr) {
            break;
        }
        leaf = inner;
        ++depth;
    }
    return depth;
}

// A deep schema is written whole, into storage that frees nothing, and loads again to the same
// graph. (Boost.JSON's serializer recurses, so the text of a value this deep is never made.)
void emitted_into_an_arena_matches(const boost::json::value& source) {
    const js::compile_options deep{.max_schema_depth = 200000};
    js::detail::arena_resource arena(*std::pmr::new_delete_resource());
    const js::emit_options into_arena{
        .write_schema_keyword = false,
        .storage = boost::json::storage_ptr(&arena),
    };
    const auto document = validator.load(source, deep);
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out = js::emit(*document, js::dialect::draft2020_12, into_arena);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    BOOST_TEST(out->schema.storage().get() == &arena);
    const auto reloaded = validator.load(out->schema, deep);
    if (BOOST_TEST(reloaded.has_value())) {
        BOOST_TEST(ir::equivalent(*document, document->root(), *reloaded, reloaded->root()));
    }
}

// A deep schema and a long chain of references are written on a stack of the heap.
void deep_schemas_never_reach_the_stack() {
    boost::json::monotonic_resource storage;
    const boost::json::value deep_nots = nested(storage, 50000, R"({"type":"string"})");
    emitted_into_an_arena_matches(deep_nots);
    emitted_into_an_arena_matches(chain(storage, 20000));

    js::detail::arena_resource arena(*std::pmr::new_delete_resource());
    const auto document =
        validator.load(deep_nots, js::compile_options{.max_schema_depth = 200000});
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out =
        js::emit(*document, js::dialect::draft2020_12,
                 {.write_schema_keyword = false, .storage = boost::json::storage_ptr(&arena)});
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    const boost::json::value* leaf = nullptr;
    BOOST_TEST_EQ(depth_of_nots(out->schema, leaf), 50000U);
    BOOST_TEST(*leaf == boost::json::parse(R"({"type":"string"})"));
}

// A constant `depth` levels deep, which no limit on the depth of a schema bounds, in a root that
// only a dialect with `unevaluatedProperties` can say.
ir::document deep_constant(std::size_t depth) {
    boost::json::monotonic_resource storage;
    boost::json::object source(&storage);
    source.emplace("const", nested(storage, depth, "{}"));
    source.emplace("unevaluatedProperties", false);
    auto document = validator.load(boost::json::value(std::move(source)));
    webcpp::test::require(BOOST_TEST(document.has_value()));
    return std::move(*document);
}

constexpr std::size_t hostile_depth = 200000;

// The depth of the constant of an emitted schema.
std::size_t depth_of_constant(const js::emitted& out) {
    const boost::json::value* leaf = nullptr;
    return depth_of_nots(out.schema.at("const"), leaf);
}

// The output of the default options is destroyed without recursion.
void a_deep_output_dies_in_default_storage() {
    const ir::document document = deep_constant(hostile_depth);
    const auto out = js::emit(document, d::draft2020_12);
    if (BOOST_TEST(out.has_value())) {
        BOOST_TEST_EQ(depth_of_constant(*out), hostile_depth);
    }
}

// What was written before a refusal is destroyed inside `emit`, without recursion too, in the
// default storage and in an arena of the caller's.
void a_deep_refusal_dies_without_recursion() {
    const ir::document document = deep_constant(hostile_depth);
    BOOST_TEST_EQ(text_of(js::emit(document, d::draft7)), "!");
    js::detail::arena_resource arena(*std::pmr::new_delete_resource());
    BOOST_TEST_EQ(
        text_of(js::emit(document, d::draft7, {.storage = boost::json::storage_ptr(&arena)})), "!");
}

// An output outlives the result it came in, and an assignment frees the one it replaces.
void a_deep_output_moves() {
    static_assert(std::is_nothrow_move_constructible_v<js::emitted>);
    static_assert(std::is_nothrow_move_assignable_v<js::emitted>);
    const ir::document document = deep_constant(hostile_depth);
    js::emitted kept;
    for (int i = 0; i < 2; ++i) {
        auto out = js::emit(document, d::draft2020_12);
        if (BOOST_TEST(out.has_value())) {
            kept = std::move(*out);
        }
    }
    BOOST_TEST_EQ(depth_of_constant(kept), hostile_depth);
    const js::emitted last = std::move(kept);
    BOOST_TEST_EQ(depth_of_constant(last), hostile_depth);
}

// The components move with the schema, whose arena holds both.
void components_move_with_the_schema() {
    const auto document = validator.load(
        boost::json::parse(R"({"$defs":{"a":{"type":"string"}},"$ref":"#/$defs/a"})"));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    js::emitted kept;
    {
        auto out = js::emit(*document, d::openapi3_0);
        if (BOOST_TEST(out.has_value())) {
            kept = std::move(*out);
        }
    }
    BOOST_TEST_EQ(boost::json::serialize(kept.schema), R"({"$ref":"#/components/schemas/a"})");
    BOOST_TEST_EQ(boost::json::serialize(kept.components), R"({"a":{"type":"string"}})");
}

// The output does not depend on the scratch, which may die before it.
void the_output_outlives_the_scratch() {
    const auto document = validator.load(boost::json::parse(shared_property));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const std::string expected = text_of(js::emit(*document, d::draft2020_12));
    webcpp::test::counting_resource scratch;
    const auto out = js::emit(*document, d::draft2020_12, {.scratch = &scratch});
    BOOST_TEST_GT(scratch.allocations, 0U);
    BOOST_TEST_EQ(scratch.live, 0U);
    BOOST_TEST_EQ(text_of(out), expected);
}

// A malformed report can hold arbitrarily deep annotation data.
void replacing_a_deep_drop_report() {
    boost::json::monotonic_resource storage;
    boost::json::object source(&storage);
    source.emplace("x-webcpp-dropped", nested(storage, 50000, "{}"));
    source.emplace("unevaluatedProperties", false);
    const auto document = validator.load(boost::json::value(std::move(source)));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    const auto out =
        js::emit(*document, d::draft7,
                 {.on_unrepresentable = js::unrepresentable::drop, .write_schema_keyword = false});
    if (BOOST_TEST(out.has_value())) {
        const auto* report = out->schema.as_object().if_contains("x-webcpp-dropped");
        if (BOOST_TEST(report != nullptr) && BOOST_TEST(report->is_array())) {
            BOOST_TEST_EQ(boost::json::serialize(*report),
                          R"(["unevaluatedProperties","x-webcpp-dropped"])");
        }
    }
}

// The output lives in the storage it is given, the walk's tables in the scratch it is given, which
// takes them all back; a program that gives neither uses the default resources.
void allocation_is_the_callers() {
    const auto document = validator.load(boost::json::parse(shared_property));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    js::detail::arena_resource arena(*std::pmr::new_delete_resource());
    webcpp::test::counting_resource scratch;
    const js::emit_options options{
        .write_schema_keyword = false,
        .storage = boost::json::storage_ptr(&arena),
        .scratch = &scratch,
    };
    const auto out = js::emit(*document, js::dialect::draft2020_12, options);
    if (!BOOST_TEST(out.has_value())) {
        return;
    }
    BOOST_TEST(out->schema.storage().get() == &arena);
    BOOST_TEST_GT(scratch.allocations, 0U);
    BOOST_TEST_EQ(scratch.live, 0U);
    // a refusal takes the walk's tables back too
    const ir::payload user_keyword = ir::user_payload{.vocabulary = 0, .keyword = 0};
    const ir::document refused = holding(k::user, "x-user", user_keyword, false);
    webcpp::test::counting_resource failing_scratch;
    const js::emit_options failing{.scratch = &failing_scratch};
    BOOST_TEST(!js::emit(refused, js::dialect::draft2020_12, failing).has_value());
    BOOST_TEST_EQ(failing_scratch.live, 0U);
}

}  // namespace

int main() {
    keyword_forms();
    numbers_are_written_exactly();
    a_double_the_default_parse_misreads();
    order_and_determinism();
    references_sharing_and_cycles();
    dynamic_reference_to_moved_subschema();
    dynamic_references_to_an_embedded_resource();
    references_into_an_unknown_keyword();
    dynamic_reference_into_an_unknown_keyword();
    reference_into_what_only_a_dynamic_reference_reaches();
    shared_singleton_all_of();
    boolean_definitions();
    embedded_boolean_resources();
    resources();
    generated_resource_names_skip_existing_definitions();
    a_graph_built_in_code();
    emitting_a_subschema();
    emitting_a_subschema_with_a_dynamic_reference();
    ignored_keywords_stay_in_their_dialect();
    what_2020_12_cannot_say();
    every_form();
    legacy_enums();
    empty_enum_beside_a_reference();
    references_into_wrapped_all_of();
    contains_bounds_are_refused();
    schema_keywords_by_target();
    dropping_in_every_target();
    what_a_reference_would_hide();
    a_reference_beside_a_base_uri();
    openapi_leaves_the_base_uri_out();
    a_subschema_referred_back_to();
    components_of_openapi();
    components_from_another_document();
    components_inside_another_document();
    components_from_definitions_of_another_document();
    nested_definitions_in_openapi();
    nested_resource_in_openapi();
    unrepresentable_openapi_keywords();
    openapi_drops_applicators();
    openapi_reference_siblings();
    openapi_recursive_root();
    openapi_recursive_subschema();
    components_of_a_whole_document();
    names_of_a_whole_document();
    schemas_outside_the_components();
    a_component_another_file_refers_to();
    a_whole_document_in_json_schema();
    ignored_keywords_in_every_dialect();
    unknown_keywords_the_target_reads();
    a_format_that_asserts();
    openapi_names_in_json_schema();
    what_a_reference_hid();
    ignored_names_the_target_reads();
    booleans_of_draft_4();
    flags_of_draft_4();
    openapi_forms();
    contains_that_evaluates();
    anchor_names_of_the_target();
    integer_in_draft_4();
    recursive_forms_of_2019();
    recursive_references();
    deep_schemas_never_reach_the_stack();
    a_deep_output_dies_in_default_storage();
    a_deep_refusal_dies_without_recursion();
    a_deep_output_moves();
    components_move_with_the_schema();
    the_output_outlives_the_scratch();
    replacing_a_deep_drop_report();
    allocation_is_the_callers();
    return boost::report_errors();
}
