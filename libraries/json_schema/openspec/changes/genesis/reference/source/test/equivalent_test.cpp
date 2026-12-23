// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// ir::equivalent: two graphs compared by structure, in keyword order and member order apart,
// modulo exactly the emitter's rewrites (spec 5.4 and 16.4): `defs` and `ignored` keywords, names,
// sources, pointers and URIs are left out, a lone `ref` or singleton `allOf` is transparent,
// and dynamic references are compared in the scope of each path through the graph.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/monotonic_resource.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;
namespace ir = js::ir;
using k = ir::keyword_kind;

namespace {

const js::validator_for<js::draft2020_12> validator;

// The schemas of the cases whose text is too long for a line.
constexpr std::string_view extracted =
    R"({"properties": {"a": {"$ref": "#/$defs/__schema0"}, "b": {"$ref": "#/$defs/__schema0"}},)"
    R"( "$defs": {"__schema0": {"type": "integer"}}})";
constexpr std::string_view shared =
    R"({"properties": {"a": {"$ref": "#/properties/b"}, "b": {"type": "integer"}}})";
constexpr std::string_view wrapped =
    R"({"$defs": {"i": {"type": "integer"}}, "allOf": [{"$ref": "#/$defs/i"}], "minimum": 5})";
constexpr std::string_view with_siblings =
    R"({"$defs": {"i": {"type": "integer"}}, "$ref": "#/$defs/i", "minimum": 5})";
constexpr std::string_view mutual =
    R"({"$defs": {"a": {"$ref": "#/$defs/b"}, "b": {"$ref": "#/$defs/a"}}, "$ref": "#/$defs/a"})";

bool same_ir(const ir::document& a, const ir::document& b) {
    const bool forward = ir::equivalent(a, a.root(), b, b.root());
    BOOST_TEST_EQ(ir::equivalent(b, b.root(), a, a.root()), forward);
    return forward;
}

bool same(std::string_view a, std::string_view b) {
    const auto x = validator.load(boost::json::parse(a));
    const auto y = validator.load(boost::json::parse(b));
    if (!BOOST_TEST(x.has_value()) || !BOOST_TEST(y.has_value())) {
        return false;
    }
    return same_ir(*x, *y);
}

void structure() {
    BOOST_TEST(same(R"({"maximum": 1})", R"({"maximum": 1.0})"));
    BOOST_TEST(same(R"({"const": {"a": 1, "b": 2}})", R"({"const": {"b": 2, "a": 1.0}})"));
    BOOST_TEST(
        same(R"({"$id": "urn:a", "type": "string"})", R"({"$id": "urn:b", "type": "string"})"));
    BOOST_TEST(same(R"({"type": "string"})", R"({"type": ["string"]})"));
    BOOST_TEST(
        same(R"({"type": "string", "minLength": 1})", R"({"minLength": 1, "type": "string"})"));
    BOOST_TEST(!same(R"({"minimum": 1})", R"({"minimum": 2})"));
    BOOST_TEST(!same(R"({"type": "string"})", R"({"type": "string", "title": "x"})"));
    BOOST_TEST(!same(R"({"properties": {"a": true}})", R"({"properties": {"b": true}})"));
    BOOST_TEST(!same(R"({"x-a": 1})", R"({"x-b": 1})"));
}

void payloads() {
    BOOST_TEST(!same("true", "{}"));
    BOOST_TEST(!same("true", "false"));
    BOOST_TEST(same("false", "false"));
    BOOST_TEST(!same(R"({"type": "integer"})", R"({"type": "number"})"));
    BOOST_TEST(!same(R"({"type": "string"})", R"({"type": ["string", "null"]})"));
    BOOST_TEST(!same(R"({"maxLength": 1})", R"({"maxLength": 2})"));
    BOOST_TEST(!same(R"({"maxLength": 1})", R"({"minLength": 1})"));
    BOOST_TEST(!same(R"({"pattern": "a"})", R"({"pattern": "b"})"));
    BOOST_TEST(!same(R"({"format": "date"})", R"({"format": "time"})"));
    BOOST_TEST(!same(R"({"required": ["a"]})", R"({"required": ["a", "b"]})"));
    BOOST_TEST(!same(R"({"required": ["a"]})", R"({"required": ["b"]})"));
    BOOST_TEST(same(R"({"enum": [1, "a"]})", R"({"enum": [1.0, "a"]})"));
    BOOST_TEST(!same(R"({"enum": [1, "a"]})", R"({"enum": [1, "b"]})"));
    BOOST_TEST(!same(R"({"enum": [1, 2]})", R"({"enum": [1]})"));
    BOOST_TEST(!same(R"({"const": [1, 2]})", R"({"const": [2, 1]})"));
    BOOST_TEST(!same(R"({"multipleOf": 2})", R"({"multipleOf": 3})"));
    BOOST_TEST(same(R"({"minimum": 0.1})", R"({"minimum": 1e-1})"));
    BOOST_TEST(same(R"({"x-a": 1})", R"({"x-a": 1.0})"));
    BOOST_TEST(!same(R"({"x-a": 1})", R"({"x-a": 2})"));
    BOOST_TEST(!same(R"({"x-a": 1})", R"({})"));
}

// A dynamic reference is compared by its anchor, whatever it resolves to, and by its target.
void dynamic_references() {
    constexpr std::string_view n =
        R"({"$defs": {"x": {"$dynamicAnchor": "n"}, "y": {"$dynamicAnchor": "m"}},)"
        R"( "properties": {"c": {"$dynamicRef": "#n"}}})";
    constexpr std::string_view m =
        R"({"$defs": {"x": {"$dynamicAnchor": "n"}, "y": {"$dynamicAnchor": "m"}},)"
        R"( "properties": {"c": {"$dynamicRef": "#m"}}})";
    constexpr std::string_view typed =
        R"({"$defs": {"x": {"$dynamicAnchor": "n", "type": "string"}, "y": {"$dynamicAnchor": "m"}},)"
        R"( "properties": {"c": {"$dynamicRef": "#n"}}})";
    BOOST_TEST(same(n, n));
    BOOST_TEST(!same(n, m));
    BOOST_TEST(!same(n, typed));
    BOOST_TEST(!same(n, R"({"properties": {"c": {"$ref": "#/$defs/x"}}, "$defs": {"x": {}}})"));
}

// The call to urn:shared for b compares equal first. Its call for a enters a resource with
// an override even though that resource's root is a transparent reference.
void dynamic_scope_through_two_callers() {
    const auto source = boost::json::parse(R"({
        "$defs": {
            "shared": {"$id": "urn:shared", "$dynamicRef": "urn:initial#n"},
            "initial": {"$id": "urn:initial", "$dynamicAnchor": "n", "type": "string"}
        },
        "properties": {
            "a": {
                "$id": "urn:caller",
                "$defs": {"override": {"$dynamicAnchor": "n", "type": "integer"}},
                "$ref": "urn:shared"
            },
            "b": {"$ref": "urn:shared"}
        }
    })");
    auto changed = source;
    auto& schema = changed.as_object();
    auto& properties = schema.at("properties").as_object();
    auto& caller = properties.at("a").as_object();
    auto& local = caller.at("$defs").as_object();
    auto& overriding = local.at("override").as_object();
    overriding.erase("$dynamicAnchor");
    const js::compile_options options{.validate_schema = false};
    const auto a = validator.compile(source, options);
    const auto b = validator.compile(changed, options);
    if (!BOOST_TEST(a.has_value()) || !BOOST_TEST(b.has_value())) {
        return;
    }
    BOOST_TEST(!same_ir(a->ir(), b->ir()));
    const auto instance = boost::json::parse(R"({"a": 1, "b": "text"})");
    BOOST_TEST(a->is_valid(instance));
    BOOST_TEST(!b->is_valid(instance));

    // A plain anchor at the initial target makes the call static.
    auto static_source = source;
    auto& initial_defs = static_source.at("$defs").as_object();
    auto& initial = initial_defs.at("initial").as_object();
    initial.erase("$dynamicAnchor");
    initial.emplace("$anchor", "n");
    auto& defs = schema.at("$defs").as_object();
    defs.at("initial") = initial;
    const auto plain = validator.load(static_source);
    const auto plain_changed = validator.load(changed);
    if (BOOST_TEST(plain.has_value()) && BOOST_TEST(plain_changed.has_value())) {
        BOOST_TEST(same_ir(*plain, *plain_changed));
        BOOST_TEST(!same_ir(a->ir(), *plain));
    }
}

void shadowed_dynamic_target() {
    const auto source = boost::json::parse(R"({
        "$defs": {
            "override": {"$dynamicAnchor": "n"},
            "initial": {
                "$id": "urn:initial",
                "$dynamicAnchor": "n",
                "$defs": {"hidden": {"$dynamicAnchor": "m", "type": "boolean"}},
                "properties": {"p": {"$dynamicRef": "urn:last#m"}}
            },
            "last": {"$id": "urn:last", "$dynamicAnchor": "m", "type": "string"}
        },
        "$dynamicRef": "urn:initial#n"
    })");
    auto changed = source;
    auto& defs = changed.at("$defs").as_object();
    auto& initial = defs.at("initial").as_object();
    auto& local = initial.at("$defs").as_object();
    auto& hidden = local.at("hidden").as_object();
    hidden.erase("$dynamicAnchor");
    const auto original = validator.load(source);
    const auto unbound = validator.load(changed);
    if (!BOOST_TEST(original.has_value()) || !BOOST_TEST(unbound.has_value())) {
        return;
    }
    BOOST_TEST(same_ir(*original, *unbound));
    initial.emplace("type", "object");
    const auto changed_initial = validator.load(changed);
    if (BOOST_TEST(changed_initial.has_value())) {
        BOOST_TEST(!same_ir(*original, *changed_initial));
    }
}

void subschemas() {
    BOOST_TEST(same(R"({"items": {"minimum": 1}})", R"({"items": {"minimum": 1.0}})"));
    BOOST_TEST(!same(R"({"items": {"minimum": 1}})", R"({"items": {"minimum": 2}})"));
    BOOST_TEST(!same(R"({"not": true})", R"({"not": false})"));
    BOOST_TEST(!same(R"({"not": {}})", R"({"items": {}})"));
    BOOST_TEST(same(R"({"allOf": [true, false]})", R"({"allOf": [true, false]})"));
    BOOST_TEST(!same(R"({"allOf": [true, false]})", R"({"allOf": [false, true]})"));
    BOOST_TEST(!same(R"({"allOf": [true]})", R"({"allOf": [true, true]})"));
    BOOST_TEST(!same(R"({"allOf": [true]})", R"({"anyOf": [true]})"));
    BOOST_TEST(!same(R"({"prefixItems": [{"type": "string"}, {"type": "integer"}]})",
                     R"({"prefixItems": [{"type": "integer"}, {"type": "string"}]})"));
    BOOST_TEST(same(R"({"properties": {"a": true, "b": false}})",
                    R"({"properties": {"b": false, "a": true}})"));
    BOOST_TEST(!same(R"({"properties": {"a": true, "b": false}})",
                     R"({"properties": {"a": false, "b": true}})"));
    BOOST_TEST(
        !same(R"({"properties": {"a": true}})", R"({"properties": {"a": true, "b": true}})"));
    BOOST_TEST(!same(R"({"properties": {"a": true}})", R"({"patternProperties": {"a": true}})"));
    BOOST_TEST(!same(R"({"if": true, "then": false})", R"({"if": true, "else": false})"));
    BOOST_TEST(
        !same(R"({"contains": {}, "minContains": 1})", R"({"contains": {}, "minContains": 2})"));
    BOOST_TEST(same(R"({"dependencies": {"a": ["b"]}})", R"({"dependentRequired": {"a": ["b"]}})"));
    BOOST_TEST(
        !same(R"({"dependentRequired": {"a": ["b"]}})", R"({"dependentRequired": {"a": ["c"]}})"));
    BOOST_TEST(
        !same(R"({"dependentRequired": {"a": ["b"]}})", R"({"dependentRequired": {"c": ["b"]}})"));
    BOOST_TEST(!same(R"({"dependentRequired": {"a": ["b"]}})", R"({"dependentRequired": {}})"));
    BOOST_TEST(same(R"({"dependencies": {"a": {"minimum": 1}}})",
                    R"({"dependentSchemas": {"a": {"minimum": 1}}})"));
}

// A document built in code: a root with `type: string`, and the keywords a `shape` adds to it,
// each of a kind or a payload that a schema of 2020-12 does not give.
struct shape {
    // An `ignored` keyword, with its value.
    bool has_ignored = false;
    std::int64_t ignored = 0;

    // A `defs` keyword, whose one definition has this length bound.
    bool has_defs = false;
    std::uint64_t def_min_length = 0;

    // The keyword of a user vocabulary: its vocabulary and its index in it.
    bool has_user = false;
    std::uint16_t vocabulary = 0;
    std::uint16_t user_keyword = 0;

    // A `format` keyword, and whether it asserts.
    bool has_format = false;
    bool format_asserts = false;

    // A dynamic reference to the definition, in this form.
    bool has_dynamic = false;
    ir::dynamic_form form = ir::dynamic_form::dynamic;

    // A `contains` of the definition, and whether it annotates the items it matched.
    bool has_contains = false;
    bool contains_annotates = false;
};

shape ignoring(std::int64_t value) {
    shape s;
    s.has_ignored = true;
    s.ignored = value;
    return s;
}

shape defining(std::uint64_t min_length) {
    shape s;
    s.has_defs = true;
    s.def_min_length = min_length;
    return s;
}

shape user_keyword_of(std::uint16_t vocabulary, std::uint16_t keyword) {
    shape s;
    s.has_user = true;
    s.vocabulary = vocabulary;
    s.user_keyword = keyword;
    return s;
}

shape formatting(bool asserts) {
    shape s;
    s.has_format = true;
    s.format_asserts = asserts;
    return s;
}

shape referring_dynamically(ir::dynamic_form form) {
    shape s;
    s.has_dynamic = true;
    s.form = form;
    return s;
}

shape containing(bool annotates) {
    shape s;
    s.has_contains = true;
    s.contains_annotates = annotates;
    return s;
}

ir::keyword make(ir::document& doc, k kind, std::string_view name, ir::payload data) {
    return {.kind = kind, .name = doc.intern(name), .source = ir::no_value, .data = data};
}

ir::document built(const shape& s) {
    ir::document doc;
    const auto resource = doc.add_resource({
        .uri = doc.intern("urn:webcpp:root"),
        .source_dialect = js::dialect::draft2020_12,
        .root = ir::node_id{0},
        .parent = ir::resource_id{0},
        .vocabularies = 0,
        .recursive_anchor = false,
    });
    const ir::node_id root = doc.reserve(resource, ir::empty_pointer);
    const ir::pointer_id defs_at = doc.add_pointer(ir::empty_pointer, doc.intern("$defs"));
    const ir::node_id def = doc.reserve(resource, doc.add_pointer(defs_at, doc.intern("d")));
    std::pmr::vector<ir::keyword> keywords;
    keywords.push_back(
        make(doc, k::type, "type", ir::types{.set = {.bits = ir::type_set::string}}));
    if (s.has_ignored) {
        const ir::value_id value = doc.add_value(boost::json::value(s.ignored));
        keywords.push_back(make(doc, k::ignored, "x-ignored", ir::constant{.value = value}));
    }
    if (s.has_user) {
        keywords.push_back(
            make(doc, k::user, "x-user",
                 ir::user_payload{.vocabulary = s.vocabulary, .keyword = s.user_keyword}));
    }
    if (s.has_format) {
        keywords.push_back(
            make(doc, k::format, "format",
                 ir::format_payload{.name = doc.intern("date"), .assertion = s.format_asserts}));
    }
    if (s.has_dynamic) {
        const ir::dynamic_reference ref{
            .initial_target = def,
            .uri = doc.intern("#d"),
            .anchor = doc.intern("d"),
            .form = s.form,
            .bookended = true,
        };
        keywords.push_back(make(doc, k::dynamic_ref, "$dynamicRef", ref));
    }
    if (s.has_contains) {
        keywords.push_back(
            make(doc, k::contains, "contains",
                 ir::contains_payload{.schema = def, .annotates_items = s.contains_annotates}));
    }
    const std::array entries{ir::named_subschema{.name = doc.intern("d"), .schema = def}};
    if (s.has_defs) {
        keywords.push_back(
            make(doc, k::defs, "$defs", ir::named_subschemas{.entries = doc.add_entries(entries)}));
    }
    doc.define(root, ir::node_kind::object, keywords);
    const ir::keyword limit =
        make(doc, k::min_length, "minLength", ir::count{.value = s.def_min_length});
    doc.define(def, ir::node_kind::object, std::array{limit});
    doc.set_root(root);
    return doc;
}

bool same_built(const shape& a, const shape& b) {
    const ir::document x = built(a);
    const ir::document y = built(b);
    BOOST_TEST(x.check().has_value());
    BOOST_TEST(y.check().has_value());
    return ir::equivalent(x, x.root(), y, y.root());
}

// Rules 1 and 4: `defs` and `ignored` are not compared, only what the root reaches is.
void defs_and_ignored_are_left_out() {
    BOOST_TEST(same_built(shape{}, shape{}));
    BOOST_TEST(same_built(ignoring(1), ignoring(2)));
    BOOST_TEST(same_built(ignoring(1), shape{}));
    BOOST_TEST(same_built(defining(1), defining(2)));
    BOOST_TEST(same_built(defining(1), shape{}));
}

// The payloads that a schema in 2020-12 cannot give: a user vocabulary's keyword, a `format` that
// asserts, `$recursiveRef`'s form and a `contains` that does not annotate.
void built_payloads() {
    BOOST_TEST(same_built(user_keyword_of(1, 2), user_keyword_of(1, 2)));
    BOOST_TEST(!same_built(user_keyword_of(1, 2), user_keyword_of(1, 3)));
    BOOST_TEST(!same_built(user_keyword_of(1, 2), user_keyword_of(2, 2)));
    BOOST_TEST(!same_built(user_keyword_of(1, 2), shape{}));
    BOOST_TEST(same_built(formatting(true), formatting(true)));
    BOOST_TEST(!same_built(formatting(true), formatting(false)));
    BOOST_TEST(!same_built(formatting(true), shape{}));
    const auto recursive = ir::dynamic_form::recursive;
    const auto dynamic = ir::dynamic_form::dynamic;
    BOOST_TEST(same_built(referring_dynamically(recursive), referring_dynamically(recursive)));
    BOOST_TEST(!same_built(referring_dynamically(recursive), referring_dynamically(dynamic)));
    BOOST_TEST(!same_built(referring_dynamically(dynamic), shape{}));
    BOOST_TEST(same_built(containing(true), containing(true)));
    BOOST_TEST(!same_built(containing(true), containing(false)));
    BOOST_TEST(!same_built(containing(true), shape{}));
}

// Rules 2 and 3, and the cycles they must end.
void modulo_the_emitter_s_rewrites() {
    // a shared node extracted into definitions, and referenced
    BOOST_TEST(same(shared, extracted));
    BOOST_TEST(
        !same(shared, R"({"properties": {"a": {"type": "integer"}, "b": {"type": "string"}}})"));
    // a $ref with siblings, wrapped in an allOf of one
    BOOST_TEST(same(with_siblings, wrapped));
    BOOST_TEST(same(with_siblings, R"({"allOf": [{"type": "integer"}], "minimum": 5})"));
    BOOST_TEST(
        !same(with_siblings, R"({"$defs": {"i": {"type": "integer"}}, "$ref": "#/$defs/i"})"));
    BOOST_TEST(!same(
        with_siblings,
        R"({"$defs": {"i": {"type": "string"}}, "allOf": [{"$ref": "#/$defs/i"}], "minimum": 5})"));
    // an allOf of two is not a ref, whichever comes first
    BOOST_TEST(!same(with_siblings, R"({"$defs": {"i": {"type": "integer"}}, "minimum": 5,)"
                                    R"( "allOf": [{"$ref": "#/$defs/i"}, true]})"));
    // a lone ref is its target, however it is reached
    BOOST_TEST(same(R"({"$defs": {"i": {"type": "integer"}}, "$ref": "#/$defs/i"})",
                    R"({"type": "integer"})"));
    BOOST_TEST(!same(R"({"$defs": {"i": {"type": "integer"}}, "$ref": "#/$defs/i"})",
                     R"({"type": "string"})"));
    BOOST_TEST(same(R"({"$defs": {"i": {"type": "integer"}}, "allOf": [{"$ref": "#/$defs/i"}]})",
                    R"({"type": "integer"})"));
    BOOST_TEST(same(R"({"allOf": [{"allOf": [false]}]})", "false"));
    BOOST_TEST(!same(R"({"allOf": [true]})", "{}"));
    // cycles end
    BOOST_TEST(same(R"({"properties": {"next": {"$ref": "#"}}, "type": "object"})",
                    R"({"type": "object", "properties": {"next": {"$ref": "#"}}})"));
    BOOST_TEST(!same(R"({"properties": {"next": {"$ref": "#"}}, "type": "object"})",
                     R"({"type": "array", "properties": {"next": {"$ref": "#"}}})"));
    BOOST_TEST(same(R"({"$ref": "#"})", R"({"$ref": "#"})"));
    BOOST_TEST(!same(R"({"$ref": "#"})", R"({"type": "string"})"));
    BOOST_TEST(same(mutual, mutual));
    BOOST_TEST(!same(mutual, R"({"type": "string"})"));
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

/** A root that refers to `d1`, a chain of `length` references to one `leaf` definition. */
boost::json::value chain(boost::json::monotonic_resource& storage, std::size_t length,
                         std::string_view leaf) {
    boost::json::object defs(&storage);
    for (std::size_t i = 1; i < length; ++i) {
        defs["d" + std::to_string(i)] =
            boost::json::object{{"$ref", "#/$defs/d" + std::to_string(i + 1)}};
    }
    defs["d" + std::to_string(length)] = boost::json::parse(leaf, &storage);
    boost::json::object schema(&storage);
    schema["$defs"] = std::move(defs);
    schema["$ref"] = "#/$defs/d1";
    return schema;
}

// A deep schema and a long chain of references are walked on a stack of the heap.
void deep_graphs_never_reach_the_stack() {
    const js::compile_options deep{.max_schema_depth = 200000};
    boost::json::monotonic_resource storage;
    const auto a = validator.load(nested(storage, 50000, R"({"type": "string"})"), deep);
    const auto b = validator.load(nested(storage, 50000, R"({"type": "string"})"), deep);
    const auto c = validator.load(nested(storage, 50000, R"({"type": "integer"})"), deep);
    const auto shorter = validator.load(nested(storage, 49999, R"({"type": "string"})"), deep);
    BOOST_TEST(a.has_value() && b.has_value() && c.has_value() && shorter.has_value());
    BOOST_TEST(ir::equivalent(*a, a->root(), *b, b->root()));
    BOOST_TEST(!ir::equivalent(*a, a->root(), *c, c->root()));
    BOOST_TEST(!ir::equivalent(*a, a->root(), *shorter, shorter->root()));

    const auto link = validator.load(chain(storage, 20000, R"({"type": "integer"})"), deep);
    const auto plain = validator.load(boost::json::parse(R"({"type": "integer"})"));
    const auto other = validator.load(chain(storage, 20000, R"({"type": "string"})"), deep);
    BOOST_TEST(link.has_value() && plain.has_value() && other.has_value());
    BOOST_TEST(ir::equivalent(*link, link->root(), *plain, plain->root()));
    BOOST_TEST(ir::equivalent(*plain, plain->root(), *link, link->root()));
    BOOST_TEST(!ir::equivalent(*link, link->root(), *other, other->root()));
}

// Sets the default resource, and puts the previous one back.
class default_resource_guard {
public:
    explicit default_resource_guard(std::pmr::memory_resource* r)
        : previous_(std::pmr::set_default_resource(r)) {}

    default_resource_guard(const default_resource_guard&) = delete;
    default_resource_guard& operator=(const default_resource_guard&) = delete;

    ~default_resource_guard() { std::pmr::set_default_resource(previous_); }

private:
    std::pmr::memory_resource* previous_;
};

// The first form allocates through the resource it is given and through no other, and gives all
// back; the second form allocates through the default resource.
void allocation_is_the_callers() {
    const auto x = validator.load(boost::json::parse(shared));
    const auto y = validator.load(boost::json::parse(extracted));
    BOOST_TEST(x.has_value() && y.has_value());
    webcpp::test::counting_resource scratch;
    webcpp::test::counting_resource fallback;
    const default_resource_guard guard(&fallback);
    BOOST_TEST(ir::equivalent(*x, x->root(), *y, y->root(), scratch));
    BOOST_TEST_GT(scratch.allocations, 0U);
    BOOST_TEST_EQ(scratch.live, 0U);
    BOOST_TEST_EQ(fallback.allocations, 0U);
    BOOST_TEST(ir::equivalent(*x, x->root(), *y, y->root()));
    BOOST_TEST_GT(fallback.allocations, 0U);
    BOOST_TEST_EQ(fallback.live, 0U);
}

void dynamic_scope_cycles() {
    constexpr std::string_view tree =
        R"({"$dynamicAnchor": "n", "$defs": {"tree": {"$id": "urn:tree", "$dynamicAnchor": "n",)"
        R"("type": "object", "properties": {"next": {"$dynamicRef": "#n"}}}}, "$ref": "urn:tree"})";
    constexpr std::string_view wrapped_tree =
        R"({"$dynamicAnchor": "n", "$defs": {"tree": {"$id": "urn:tree", "$dynamicAnchor": "n",)"
        R"("type": "object", "properties": {"next": {"$dynamicRef": "#n"}}}},)"
        R"("allOf": [{"$ref": "urn:tree"}]})";
    const auto a = validator.load(boost::json::parse(tree));
    const auto b = validator.load(boost::json::parse(wrapped_tree));
    if (!BOOST_TEST(a.has_value()) || !BOOST_TEST(b.has_value())) {
        return;
    }
    webcpp::test::counting_resource scratch;
    webcpp::test::counting_resource fallback;
    const default_resource_guard guard(&fallback);
    BOOST_TEST(ir::equivalent(*a, a->root(), *b, b->root(), scratch));
    BOOST_TEST_EQ(scratch.live, 0U);
    BOOST_TEST_EQ(fallback.allocations, 0U);
}

// An array of OpenAPI 3.0 must have an `items`, which the emitter supplies, empty, when the schema
// has none.
void items_supplied_in_openapi() {
    const js::validator every;
    const auto same_in = [&every](js::dialect d, std::string_view a, std::string_view b) {
        const auto x = every.load(boost::json::parse(a), {.default_dialect = d});
        const auto y = every.load(boost::json::parse(b), {.default_dialect = d});
        return BOOST_TEST(x.has_value() && y.has_value()) && same_ir(*x, *y);
    };
    constexpr std::string_view array = R"({"type": "array"})";
    constexpr std::string_view supplied = R"({"type": "array", "items": {}})";
    BOOST_TEST(same_in(js::dialect::openapi3_0, array, supplied));
    BOOST_TEST(same_in(js::dialect::openapi3_0, R"({"type": "array", "nullable": true})",
                       R"({"items": {}, "nullable": true, "type": "array"})"));
    // one that says something, and one that no `type` of an array is beside, are the schema's
    BOOST_TEST(!same_in(js::dialect::openapi3_0, array,
                        R"({"type": "array", "items": {"type": "string"}})"));
    BOOST_TEST(
        !same_in(js::dialect::openapi3_0, array, R"({"type": "array", "items": {"title": "T"}})"));
    BOOST_TEST(!same_in(js::dialect::openapi3_0, "{}", R"({"items": {}})"));
    BOOST_TEST(!same_in(js::dialect::openapi3_0, R"({"type": "object"})",
                        R"({"type": "object", "items": {}})"));
    // the other dialects need none, and the emitter writes none there
    BOOST_TEST(!same_in(js::dialect::draft2020_12, array, supplied));
    BOOST_TEST(!same_in(js::dialect::draft4, array, supplied));
}

}  // namespace

int main() {
    structure();
    payloads();
    dynamic_references();
    dynamic_scope_through_two_callers();
    shadowed_dynamic_target();
    subschemas();
    defs_and_ignored_are_left_out();
    built_payloads();
    modulo_the_emitter_s_rewrites();
    items_supplied_in_openapi();
    deep_graphs_never_reach_the_stack();
    allocation_is_the_callers();
    dynamic_scope_cycles();
    return boost::report_errors();
}
