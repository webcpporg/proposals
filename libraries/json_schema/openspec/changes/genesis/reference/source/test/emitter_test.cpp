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

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/monotonic_resource.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;
namespace ir = js::ir;
using k = ir::keyword_kind;

namespace {

const js::validator_for<js::draft2020_12> validator;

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
    const auto document = validator.load(*parsed);
    BOOST_TEST(document.has_value());
    const auto out = js::emit(*document, js::dialect::draft2020_12, bare);
    BOOST_TEST(out.has_value());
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
    BOOST_TEST(document.has_value());
    const auto out = js::emit(*document, js::dialect::draft2020_12, bare);
    BOOST_TEST_EQ(text_of(out), R"({"exclusiveMaximum":9.727837981879871E26})");
    const auto reloaded = validator.load(out->schema);
    BOOST_TEST(reloaded.has_value());
    BOOST_TEST(ir::equivalent(*document, document->root(), *reloaded, reloaded->root()));
}

void order_and_determinism() {
    BOOST_TEST_EQ(emitted_text(R"({"type":"object","$anchor":"a","$id":"urn:x"})"),
                  R"({"$id":"urn:x","$anchor":"a","type":"object"})");
    BOOST_TEST_EQ(emitted_text(R"({"type":"object","$dynamicAnchor":"a","$anchor":"b"})"),
                  R"({"$anchor":"b","$dynamicAnchor":"a","type":"object"})");
    const auto document = validator.load(boost::json::parse(R"({"type":"string"})"));
    const auto once = js::emit(*document, js::dialect::draft2020_12);
    const auto twice = js::emit(*document, js::dialect::draft2020_12);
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

constexpr std::string_view nested_resource =
    R"({"$id":"urn:a","properties":{"x":{"$id":"urn:b","type":"string"}}})";
constexpr std::string_view into_a_resource =
    R"({"$id":"urn:a","properties":{"x":{"$id":"urn:b","properties":{"p":{"type":"string"}}}},)"
    R"("items":{"$ref":"urn:b#/properties/p"}})";
constexpr std::string_view into_a_resource_emitted =
    R"({"$id":"urn:a","properties":{"x":{"$id":"urn:b",)"
    R"("properties":{"p":{"$ref":"#/$defs/__schema0"}},"$defs":{"__schema0":{"type":"string"}}}},)"
    R"("items":{"$ref":"urn:b#/$defs/__schema0"}})";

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
    BOOST_TEST(whole.has_value());
    BOOST_TEST_EQ(
        text_of(js::emit(*whole, js::dialect::draft2020_12, bare)),
        R"({"$ref":"urn:ext","$defs":{"__resource0":{"$id":"urn:ext","type":"integer"}}})");
    const auto inside =
        validator.load(boost::json::parse(R"({"$ref":"urn:ext2#/properties/p"})"), with_registry);
    BOOST_TEST(inside.has_value());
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
    BOOST_TEST(several.has_value());
    BOOST_TEST_EQ(
        text_of(js::emit(*several, js::dialect::draft2020_12, bare)),
        R"({"properties":{"a":{"$ref":"urn:ext"},"b":{"$ref":"urn:ext2#/$defs/__schema0"},)"
        R"("c":{"$dynamicRef":"urn:ext3#n"}},"$defs":{"__resource0":{"$id":"urn:ext","type":"integer"},)"
        R"("__resource1":{"$id":"urn:ext2","properties":{"p":{"$ref":"#/$defs/__schema0"}},)"
        R"("$defs":{"__schema0":{"type":"string"}}},)"
        R"("__resource2":{"$id":"urn:ext3","$dynamicAnchor":"n"}}})");
    // What was embedded loads again, alone, to the same graph.
    const auto emitted_whole = js::emit(*whole, js::dialect::draft2020_12);
    const auto reloaded = validator.load(emitted_whole->schema);
    BOOST_TEST(reloaded.has_value());
    BOOST_TEST(ir::equivalent(*whole, whole->root(), *reloaded, reloaded->root()));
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
    const auto document = validator.load(*outside);
    BOOST_TEST(document.has_value());
    BOOST_TEST_EQ(text_of(js::emit(*document, property_node(*document, "a"),
                                   js::dialect::draft2020_12, bare)),
                  R"({"$ref":"#/$defs/__schema0","$defs":{"__schema0":{"type":"integer"}}})");
    const auto identified = js::parse(R"({"$id":"urn:x","properties":{"a":{"$ref":"#"}}})");
    const auto whole = validator.load(*identified);
    BOOST_TEST(whole.has_value());
    BOOST_TEST_EQ(
        text_of(js::emit(*whole, property_node(*whole, "a"), js::dialect::draft2020_12, bare)),
        R"({"$ref":"#/$defs/__schema0","$defs":{"__schema0":)"
        R"({"properties":{"a":{"$ref":"#"}}}}})");
}

// A graph of `not`: node i holds the `not` of the node `next[i]`, node 0 is the root; a node
// whose successor is -1 is `{"type": "string"}`.
ir::document nots(std::span<const int> next) {
    ir::document doc;
    const ir::resource_id resource = root_resource(doc);
    std::pmr::vector<ir::node_id> nodes;
    for (std::size_t i = 0; i < next.size(); ++i) {
        const ir::pointer_id at = i == 0 ? ir::empty_pointer : member(doc, ir::empty_pointer, "x");
        nodes.push_back(doc.reserve(resource, at));
    }
    for (std::size_t i = 0; i < next.size(); ++i) {
        const ir::payload successor =
            next[i] < 0
                ? ir::payload{ir::types{.set = {.bits = ir::type_set::string}}}
                : ir::payload{ir::subschema{.schema = nodes[static_cast<std::size_t>(next[i])]}};
        const ir::keyword held =
            make(doc, next[i] < 0 ? k::type : k::not_, next[i] < 0 ? "type" : "not", successor);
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
    const ir::document flag = two_properties(shared_node::boolean);
    BOOST_TEST_EQ(text_of(js::emit(flag, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":true,"b":true}})");
    // a definition keeps its name and its place, whichever edge reaches it first
    const ir::document defined = defined_and_used();
    BOOST_TEST(defined.check().has_value());
    BOOST_TEST_EQ(text_of(js::emit(defined, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"x":{"$ref":"#/$defs/a"}},"$defs":{"a":{"type":"string"}}})");
    // a resource whose root is a boolean can only say so with an `$id`
    const ir::document yes = two_properties(shared_node::true_resource_root);
    BOOST_TEST_EQ(text_of(js::emit(yes, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"$id":"urn:s"},"b":{"$ref":"urn:s"}}})");
    const ir::document no = two_properties(shared_node::false_resource_root);
    BOOST_TEST_EQ(text_of(js::emit(no, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"$id":"urn:s","not":{}},"b":{"$ref":"urn:s"}}})");
    // the root of a resource is written where it first is, and referred to by its URI after
    const ir::document nested_root = two_properties(shared_node::resource_root);
    BOOST_TEST(nested_root.check().has_value());
    BOOST_TEST_EQ(text_of(js::emit(nested_root, js::dialect::draft2020_12, bare)),
                  R"({"properties":{"a":{"$id":"urn:s","type":"string"},"b":{"$ref":"urn:s"}}})");
    // a cycle through the root, and one that does not reach it
    const std::array through_the_root{1, 0};
    const ir::document ring = nots(through_the_root);
    BOOST_TEST_EQ(text_of(js::emit(ring, js::dialect::draft2020_12, bare)),
                  R"({"not":{"not":{"$ref":"#"}}})");
    const std::array beside_the_root{1, 2, 3, 2};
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
    const js::compile_options ignoring{.unknown = js::unknown_keywords::ignore};
    const auto ignored = validator.load(*parsed, ignoring);
    BOOST_TEST(ignored.has_value());
    BOOST_TEST_EQ(text_of(js::emit(*ignored, js::dialect::draft2020_12, bare)),
                  R"({"type":"string","foo":1})");
    BOOST_TEST_EQ(text_of(js::emit(*ignored, js::dialect::draft7, bare)), R"({"type":"string"})");
    const auto annotated = validator.load(*parsed);
    BOOST_TEST(annotated.has_value());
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
    // type
    {
        .source = R"({"type":["string","null"]})",
        .target = d::draft4,
        .expected = R"({"type":["string","null"]})",
    },
    {.source = R"({"type":"integer"})", .target = d::draft4, .expected = "!"},
    {.source = R"({"type":"integer"})", .target = d::draft7, .expected = R"({"type":"integer"})"},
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
    {.source = R"({"const":1,"enum":[1,2]})", .target = d::draft4, .expected = "!"},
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
        const auto document = validator.load(*parsed);
        if (!BOOST_TEST(document.has_value())) {
            continue;
        }
        BOOST_TEST_EQ(text_of(js::emit(*document, c.target, bare)), std::string(c.expected));
    }
}

// Every target writes its own `$schema`, but OpenAPI 3.0, which has none.
void schema_keywords_by_target() {
    const auto document = validator.load(boost::json::parse(R"({"type":"string"})"));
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
        const auto document = validator.load(*parsed);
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
    BOOST_TEST_EQ(
        dropped(R"({"dependentRequired":{"a":["b"]},"dependentSchemas":{"a":{}}})", d::draft7),
        R"({"dependencies":{"a":["b"]},"x-webcpp-dropped":["dependencies"]})");
}

// OpenAPI 3.0 has no `$defs`: the definitions are the components the caller places, and every
// reference is to one of them.
void components_of_openapi() {
    const auto parsed = js::parse(defs_ref);
    const auto document = validator.load(*parsed);
    const auto out = js::emit(*document, d::openapi3_0, bare);
    BOOST_TEST(out.has_value());
    BOOST_TEST_EQ(boost::json::serialize(out->components), R"({"a":{"type":"string"}})");
    BOOST_TEST_EQ(boost::json::serialize(out->schema), R"({"$ref":"#/components/schemas/a"})");

    // the nodes shared, the definitions and the resources of another document, all in them
    js::registry registry;
    BOOST_TEST(registry.add("urn:ext", boost::json::parse(R"({"type":"integer"})")).has_value());
    const js::compile_options with_registry{.registry = &registry};
    const auto big =
        js::parse(R"({"$defs":{"d":{"type":"string"}},"properties":{"a":{"$ref":"#/properties/b"},)"
                  R"("b":{"type":"boolean"},"c":{"$ref":"urn:ext"},"e":{"$ref":"#/$defs/d"}}})");
    const auto document_with = validator.load(*big, with_registry);
    BOOST_TEST(document_with.has_value());
    const auto all = js::emit(*document_with, d::openapi3_0, bare);
    BOOST_TEST(all.has_value());
    BOOST_TEST_EQ(boost::json::serialize(all->schema),
                  R"({"properties":{"a":{"$ref":"#/components/schemas/__schema0"},)"
                  R"("b":{"$ref":"#/components/schemas/__schema0"},)"
                  R"("c":{"$ref":"#/components/schemas/__resource0"},)"
                  R"("e":{"$ref":"#/components/schemas/d"}}})");
    BOOST_TEST_EQ(boost::json::serialize(all->components),
                  R"({"d":{"type":"string"},"__schema0":{"type":"boolean"},)"
                  R"("__resource0":{"type":"integer"}})");

    // a node inside a resource of another document is a component too, wherever it is
    js::registry inner;
    BOOST_TEST(inner.add("urn:in", boost::json::parse(R"({"properties":{"a":{"type":"integer"}}})"))
                   .has_value());
    const js::compile_options with_inner{.registry = &inner};
    const auto into =
        js::parse(R"({"properties":{"p":{"$ref":"urn:in#/properties/a"},"q":{"$ref":"urn:in"}}})");
    const auto document_into = validator.load(*into, with_inner);
    BOOST_TEST(document_into.has_value());
    const auto both = js::emit(*document_into, d::openapi3_0, bare);
    BOOST_TEST(both.has_value());
    BOOST_TEST_EQ(boost::json::serialize(both->schema),
                  R"({"properties":{"p":{"$ref":"#/components/schemas/__schema0"},)"
                  R"("q":{"$ref":"#/components/schemas/__resource0"}}})");
    BOOST_TEST_EQ(boost::json::serialize(both->components),
                  R"({"__schema0":{"type":"integer"},"__resource0":{"properties":{"a":)"
                  R"({"$ref":"#/components/schemas/__schema0"}}}})");

    // the other targets leave them null
    const auto plain = js::emit(*document, d::draft7, bare);
    BOOST_TEST(plain->components.empty());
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
    const auto document = validator.load(*parsed);
    BOOST_TEST(document.has_value());
    BOOST_TEST_EQ(text_of(js::emit(*document, d::openapi3_0, bare)), "!");
    const auto out = js::emit(*document, d::openapi3_0, drop);
    BOOST_TEST(out.has_value());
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
    const auto document = validator.load(*parsed);
    const auto out = js::emit(*document, d::openapi3_0, bare);
    BOOST_TEST(out.has_value());
    BOOST_TEST_EQ(boost::json::serialize(out->schema),
                  R"({"properties":{"x":{},"y":{"$ref":"#/components/schemas/__schema0"}}})");
    BOOST_TEST_EQ(boost::json::serialize(out->components), R"({"__schema0":{"type":"string"}})");
}

// A keyword the dialect it was read in ignored, in a document read in `source`.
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
    // a name that only an older dialect reads is an annotation in the newer
    BOOST_TEST_EQ(text_of(js::emit(named("definitions"), d::draft2020_12, bare)),
                  R"({"definitions":10})");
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

// An ignored keyword is written back into the dialect it was read in, whatever the others are.
void ignored_keywords_in_every_dialect() {
    for (const js::dialect source : {d::draft4, d::draft7, d::draft2019_09, d::openapi3_0}) {
        const ir::document doc = ignoring(source);
        BOOST_TEST(doc.check().has_value());
        for (const js::dialect target : {d::draft4, d::draft7, d::draft2019_09, d::openapi3_0}) {
            BOOST_TEST_EQ(text_of(js::emit(doc, target, bare)),
                          target == source ? R"({"foo":1})" : "{}");
        }
    }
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
    const auto out =
        js::emit(*document, js::dialect::draft2020_12,
                 {.write_schema_keyword = false, .storage = boost::json::storage_ptr(&arena)});
    const boost::json::value* leaf = nullptr;
    BOOST_TEST_EQ(depth_of_nots(out->schema, leaf), 50000U);
    BOOST_TEST(*leaf == boost::json::parse(R"({"type":"string"})"));
}

// The output lives in the storage it is given, the walk's tables in the scratch it is given, which
// takes them all back; a program that gives neither uses the default resources.
void allocation_is_the_callers() {
    const auto document = validator.load(boost::json::parse(shared_property));
    js::detail::arena_resource arena(*std::pmr::new_delete_resource());
    webcpp::test::counting_resource scratch;
    const js::emit_options options{
        .write_schema_keyword = false,
        .storage = boost::json::storage_ptr(&arena),
        .scratch = &scratch,
    };
    const auto out = js::emit(*document, js::dialect::draft2020_12, options);
    BOOST_TEST(out.has_value());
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
    resources();
    a_graph_built_in_code();
    emitting_a_subschema();
    ignored_keywords_stay_in_their_dialect();
    what_2020_12_cannot_say();
    every_form();
    schema_keywords_by_target();
    dropping_in_every_target();
    components_of_openapi();
    nested_definitions_in_openapi();
    nested_resource_in_openapi();
    ignored_keywords_in_every_dialect();
    unknown_keywords_the_target_reads();
    integer_in_draft_4();
    recursive_forms_of_2019();
    deep_schemas_never_reach_the_stack();
    allocation_is_the_callers();
    return boost::report_errors();
}
