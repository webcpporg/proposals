// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// $ref: its target found by its resource's URI, a JSON Pointer or an anchor, in the document, the
// registry, the bundled meta-schemas and the resolver, in that order.

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

bool valid(const js::schema& s, std::string_view instance) {
    return s.is_valid(boost::json::parse(instance));
}

void local_references() {
    const auto s = validator.compile(boost::json::parse(R"({
        "$defs": {"positive": {"minimum": 0}, "a/b": {"type": "string"}, "named": {"$anchor": "n", "maxLength": 1}},
        "properties": {
            "p": {"$ref": "#/$defs/positive"},
            "q": {"$ref": "#/$defs/a~1b"},
            "r": {"$ref": "#n"},
            "s": {"$ref": "#/$hidden"}
        },
        "$hidden": {"type": "integer"}
    })"));
    if (!BOOST_TEST(s.has_value())) {
        return;
    }
    BOOST_TEST(valid(*s, R"({"p": 1, "q": "x", "r": "y", "s": 2})"));
    BOOST_TEST(!valid(*s, R"({"p": -1})"));
    BOOST_TEST(!valid(*s, R"({"r": "yy"})"));
    BOOST_TEST(
        !valid(*s, R"({"s": "x"})"));  // a pointer into an unknown keyword loads what it reaches
    BOOST_TEST(s->ir().check().has_value());
}

void a_failing_target_records_reference() {
    const auto s = validator.compile(
        boost::json::parse(R"({"$defs": {"i": {"type": "integer"}}, "$ref": "#/$defs/i"})"));
    const auto outcome = s->validate(boost::json::parse("\"x\""));
    BOOST_TEST_EQ(outcome->errors().size(), 2U);
    BOOST_TEST(outcome->errors()[1].kind() == js::error_kind::reference);
    BOOST_TEST_EQ(outcome->errors()[0].keyword_location(), "/$ref/type");
}

void recursion_is_a_loop_of_the_plan() {
    const auto tree = validator.compile(boost::json::parse(R"({
        "type": "object",
        "properties": {"children": {"type": "array", "items": {"$ref": "#"}}}
    })"));
    BOOST_TEST(valid(*tree, R"({"children": [{"children": []}, {"children": [{}]}]})"));
    BOOST_TEST(!valid(*tree, R"({"children": [1]})"));
}

void bases_resources_and_the_registry() {
    js::registry registry;
    BOOST_TEST(
        registry.add("http://example.com/int.json", boost::json::parse(R"({"type": "integer"})"))
            .has_value());
    BOOST_TEST(registry.add("http://example.com/str.json", *js::parse(R"({"type": "string"})"))
                   .has_value());
    const js::compile_options options{
        .registry = &registry,
        .base_uri = "http://example.com/root.json",
    };
    const auto s = validator.compile(boost::json::parse(R"({
        "properties": {
            "a": {"$ref": "int.json"},
            "b": {"$ref": "item.json"},
            "c": {"$ref": "str.json"}
        },
        "$defs": {"item": {"$id": "item.json#", "type": "boolean"}}
    })"),
                                     options);
    if (!BOOST_TEST(s.has_value())) {
        return;
    }
    BOOST_TEST(valid(*s, R"({"a": 1, "b": true, "c": "x"})"));
    BOOST_TEST(!valid(*s, R"({"a": 1.5})"));
    BOOST_TEST(!valid(*s, R"({"b": 2})"));
}

void the_lookup_order_and_the_resolver() {
    int calls = 0;
    auto resolve =
        [&](std::string_view uri,
            const boost::json::storage_ptr& storage) -> boost::system::result<boost::json::value> {
        ++calls;
        if (uri == "urn:remote" || uri == "urn:shadowed") {
            return boost::json::parse(R"({"minimum": 10})", storage);
        }
        return boost::system::errc::make_error_code(boost::system::errc::no_such_file_or_directory);
    };
    js::registry registry;
    (void)registry.add("urn:shadowed", boost::json::parse(R"({"maximum": 0})"));
    const js::compile_options options{.registry = &registry, .resolver = js::resolver_ref(resolve)};
    const auto s = validator.compile(
        boost::json::parse(R"({"allOf": [{"$ref": "urn:remote"}, {"$ref": "urn:remote#"}]})"),
        options);
    BOOST_TEST(s.has_value());
    BOOST_TEST_EQ(calls, 1);
    BOOST_TEST(!valid(*s, "5"));
    const auto shadowed =
        validator.compile(boost::json::parse(R"({"$ref": "urn:shadowed"})"), options);
    BOOST_TEST(!valid(*shadowed, "5"));  // the registry before the resolver
    BOOST_TEST_EQ(calls, 1);
    const auto failed =
        validator.compile(boost::json::parse(R"({"$ref": "urn:missing"})"), options);
    BOOST_TEST(failed.error().code == js::errc::resolver_failed);
    BOOST_TEST_EQ(std::string(failed.error().what), "urn:missing");
}

// What a refusal says: its code, where and what.
void refused(std::string_view schema, js::errc code, std::string_view where, std::string_view what,
             const js::compile_options& options = {}) {
    const auto loaded = validator.load(*js::parse(schema), options);
    if (!BOOST_TEST(loaded.has_error())) {
        return;
    }
    BOOST_TEST(loaded.error().code == code);
    BOOST_TEST_EQ(std::string(loaded.error().where), std::string(where));
    BOOST_TEST_EQ(std::string(loaded.error().what), std::string(what));
}

js::result<js::schema> compile(std::string_view schema, const js::compile_options& options = {}) {
    auto compiled = validator.compile(*js::parse(schema), options);
    if (!BOOST_TEST(compiled.has_value())) {
        std::cerr << schema << ": " << compiled.error().where << ' ' << compiled.error().what
                  << '\n';
    }
    return compiled;
}

void normalization_preserves_resource_identity() {
    js::registry registry;
    BOOST_TEST(registry.add("http://a/p:q", boost::json::value(true)).has_value());
    BOOST_TEST(registry.add("http://a/x", boost::json::value(true)).has_value());
    int calls = 0;
    auto resolve =
        [&](std::string_view uri,
            const boost::json::storage_ptr& storage) -> boost::system::result<boost::json::value> {
        ++calls;
        BOOST_TEST_EQ(uri, "http://a/p%3Aq");
        return boost::json::value(false, storage);
    };
    const js::compile_options options{.registry = &registry, .resolver = js::resolver_ref(resolve)};
    const auto encoded = compile(R"({"$ref": "http://a/p%3aq"})", options);
    if (encoded) {
        BOOST_TEST(!valid(*encoded, "null"));
    }
    const auto literal = compile(R"({"$ref": "http://a/p:q"})", options);
    if (literal) {
        BOOST_TEST(valid(*literal, "null"));
    }
    BOOST_TEST_EQ(calls, 1);

    const auto dots = compile(R"({
        "allOf": [{"$ref": "http://a/b/%2e/../x"}, {"$ref": "http://a/b/./../x"}]
    })",
                              {.registry = &registry});
    if (dots) {
        BOOST_TEST(valid(*dots, "null"));
    }
}

void relative_uris_use_the_retrieval_path() {
    js::registry registry;
    BOOST_TEST(registry.add("http://a/b/c", boost::json::value(true)).has_value());
    BOOST_TEST(registry.add("http://a/c", boost::json::value(false)).has_value());
    const js::compile_options options{.registry = &registry, .base_uri = "http://a/b/..#old"};
    const auto reference = compile(R"({"$ref": "c"})", options);
    if (reference) {
        BOOST_TEST(valid(*reference, "null"));
        BOOST_TEST_EQ(reference->ir().string(reference->ir().resources()[0].uri), "http://a/");
    }
    const auto declared = validator.load(boost::json::parse(R"({"$id": "c"})"), options);
    if (BOOST_TEST(declared.has_value())) {
        BOOST_TEST_EQ(declared->string(declared->resources()[0].uri), "http://a/b/c");
    }
    const auto embedded = compile(R"({
        "$ref": "#/$defs/child",
        "$defs": {"child": {"$id": "child", "$ref": "c"}}
    })",
                                  options);
    if (embedded) {
        BOOST_TEST(valid(*embedded, "null"));
    }
}

// A reference by `keyword`, `prefix` and `fragment`, to the definition `name`: read when it fits
// the capacity of the URL policy, else refused at the keyword.
void check_reference_capacity(std::string_view keyword, std::string_view prefix,
                              const std::string& fragment, const std::string& name, bool fits) {
    boost::json::object source;
    source["$id"] = "https://example.com/";
    auto& target = source["$defs"].emplace_object()[name].emplace_object();
    target["type"] = "integer";
    source[keyword] = std::string(prefix) + fragment;
    const auto compiled = validator.compile(boost::json::value(std::move(source)));
    if (!fits) {
        if (BOOST_TEST(compiled.has_error())) {
            BOOST_TEST(compiled.error().code == js::errc::invalid_uri);
            BOOST_TEST_EQ(std::string(compiled.error().where), "/" + std::string(keyword));
        }
        return;
    }
    if (BOOST_TEST(compiled.has_value())) {
        BOOST_TEST(valid(*compiled, "1"));
        BOOST_TEST(!valid(*compiled, "null"));
    }
}

void fragment_references_obey_the_url_capacity() {
    constexpr std::string_view base = "https://example.com/";
    constexpr std::string_view pointer = "#/$defs/";
    constexpr std::size_t capacity = js::default_traits::url_policy::capacity;
    for (const std::size_t size : {capacity, capacity + 1}) {
        const std::string name(size - base.size() - pointer.size(), 'a');
        const std::string fragment = std::string(pointer) + name;
        for (const std::string_view keyword : {"$ref", "$dynamicRef"}) {
            for (const std::string_view prefix : {std::string_view{}, base}) {
                check_reference_capacity(keyword, prefix, fragment, name, size == capacity);
            }
        }
    }
}

void fragment_references_stay_in_their_resource() {
    int calls = 0;
    auto resolve =
        [&](std::string_view,
            const boost::json::storage_ptr&) -> boost::system::result<boost::json::value> {
        ++calls;
        return boost::system::errc::make_error_code(boost::system::errc::no_such_file_or_directory);
    };
    const auto s = compile(R"({
        "$id": "https://example.com/root",
        "$ref": "#/$defs/nested",
        "$defs": {
            "outer": {"$anchor": "value", "type": "string"},
            "nested": {
                "$id": "nested",
                "$defs": {"inner": {"$dynamicAnchor": "value", "type": "integer"}},
                "properties": {
                    "plain": {"$ref": "#value"},
                    "dynamic": {"$dynamicRef": "#%76alue"}
                }
            }
        }
    })",
                           {.resolver = js::resolver_ref(resolve)});
    BOOST_TEST_EQ(calls, 0);
    if (s) {
        BOOST_TEST(valid(*s, R"({"plain": 1, "dynamic": 2})"));
        BOOST_TEST(!valid(*s, R"({"plain": "x", "dynamic": 2})"));
        BOOST_TEST(!valid(*s, R"({"plain": 1, "dynamic": "x"})"));
    }
}

// A pointer fragment is percent-decoded, then read as a JSON Pointer, then found: each key is
// escaped as a URI and as a pointer, and an index counts an array's elements.
void pointer_fragments() {
    const auto root = compile(R"({
        "$defs": {"50% ~/é": {"type": "string"}, "": {"type": "null"}},
        "allOf": [true, {"minProperties": 1}],
        "properties": {
            "a": {"$ref": "#/$defs/50%25%20~0~1%C3%A9"},
            "b": {"$ref": "#/%24defs/"},
            "c": {"$ref": "#%2FallOf/1"},
            "d": {"$ref": ""}
        }
    })");
    if (!root) {
        return;
    }
    BOOST_TEST(valid(*root, R"({"a": "x", "b": null, "c": {"x": 1}, "d": {"a": "y"}})"));
    for (const std::string_view bad :
         {R"({"a": 1})", R"({"b": 1})", R"({"c": {}})", R"({"d": {}})", R"({"d": {"a": 1}})"}) {
        BOOST_TEST(!valid(*root, bad));
    }
    for (const std::string_view nothing : {
             "#/allOf/2",
             "#/allOf/01",
             "#/allOf/-",
             "#/allOf/x",
             "#/type/0",
             "#/~2",
             "#/a~",
             "#/%FF",
             "#/allOf/1/",
             "#//",
         }) {
        const std::string schema =
            R"({"type": "object", "allOf": [true, true], "not": {"$ref": ")" +
            std::string(nothing) + R"("}})";
        refused(schema, js::errc::invalid_json_pointer, "/not/$ref", nothing);
    }
    // An escape no pointer has, beside the key a lax reading would find.
    refused(R"({"$ref": "#/~2", "/": {}})", js::errc::invalid_json_pointer, "/$ref", "#/~2");
    // It names a value that is no schema.
    refused(R"({"required": ["a"], "$ref": "#/required"})", js::errc::not_a_schema, "/required",
            "");
}

// Anchors belong to their resource; a name no anchor has is no resource's.
void anchors() {
    const auto s = compile(R"({
        "$id": "http://a/root",
        "$anchor": "x",
        "type": "object",
        "$defs": {
            "in": {"$id": "in", "$anchor": "x", "type": "string",
                   "$defs": {"d": {"$dynamicAnchor": "y", "type": "null"}}}
        },
        "properties": {
            "own": {"$ref": "#x"},
            "other": {"$ref": "in#x"},
            "dynamic": {"$ref": "http://a/in#y"},
            "escaped": {"$ref": "in#%78"}
        }
    })");
    if (!s) {
        return;
    }
    BOOST_TEST(valid(*s, R"({"own": {}, "other": "s", "dynamic": null, "escaped": "s"})"));
    for (const std::string_view bad :
         {R"({"own": "s"})", R"({"other": {}})", R"({"dynamic": 1})", R"({"escaped": 1})"}) {
        BOOST_TEST(!valid(*s, bad));
    }
    refused(R"({"$ref": "#x"})", js::errc::unresolvable_reference, "/$ref", "#x");
    refused(R"({"$ref": "#1x"})", js::errc::unresolvable_reference, "/$ref", "#1x");
    // An embedded resource's anchor is not the enclosing one's.
    refused(R"({"$ref": "#x", "$defs": {"a": {"$id": "urn:a", "$anchor": "x"}}})",
            js::errc::unresolvable_reference, "/$ref", "#x");
}

// A pointer may cross into an embedded resource, whose base then holds below it.
void a_pointer_crosses_into_a_resource() {
    const auto s = compile(R"({
        "$id": "http://a/x/root",
        "$ref": "#/$defs/in/$defs/deep",
        "$defs": {
            "in": {"$id": "http://b/y/in", "$defs": {
                "deep": {"$ref": "leaf"},
                "leaf": {"$id": "leaf", "type": "integer"}
            }}
        }
    })");
    if (!s) {
        return;
    }
    BOOST_TEST(valid(*s, "1"));
    const auto outcome = s->validate(boost::json::parse(R"("x")"));
    BOOST_TEST_EQ(outcome->errors()[0].keyword_location(), "/$ref/$ref/type");
    BOOST_TEST_EQ(outcome->errors()[0].absolute_keyword_location(), "http://b/y/leaf#/type");
    BOOST_TEST_EQ(outcome->errors()[1].absolute_keyword_location(),
                  "http://b/y/in#/$defs/deep/$ref");
}

// What an unknown keyword holds is read only where a reference reaches it: its $id opens no
// resource and its anchors name nothing, whatever other references there are.
void hidden_values() {
    const auto s = compile(R"({
        "$id": "http://a/root",
        "$defs": {"t": {"type": "string"}},
        "properties": {
            "deep": {"$ref": "#/x/y/0/items"},
            "outer": {"$ref": "#/x/y/0"},
            "again": {"$ref": "#/x/y/0"}
        },
        "x": {"y": [{"$id": "http://b/other", "$anchor": "n",
                     "items": {"$ref": "#/$defs/t"}}]}
    })");
    if (s) {
        BOOST_TEST(valid(*s, R"({"deep": "x", "outer": ["x"], "again": ["x"]})"));
        BOOST_TEST(!valid(*s, R"({"deep": 1})"));
        BOOST_TEST(!valid(*s, R"({"outer": [1]})"));
        BOOST_TEST_EQ(s->ir().resources().size(), 1U);
        BOOST_TEST(s->ir().anchors().empty());
        // The root, $defs/t, the three properties, y/0 and its items, each once.
        BOOST_TEST_EQ(s->ir().size(), 7U);
        BOOST_TEST(s->ir().check().has_value());
    }
    refused(R"({"allOf": [{"$ref": "#/x"}, {"$ref": "urn:in"}], "x": {"$id": "urn:in"}})",
            js::errc::unresolvable_reference, "/allOf/1/$ref", "urn:in");
    refused(R"({"allOf": [{"$ref": "#/x"}, {"$ref": "#n"}], "x": {"$anchor": "n"}})",
            js::errc::unresolvable_reference, "/allOf/1/$ref", "#n");
    refused(R"({"$ref": "#/x", "x": {"$id": "a b"}})", js::errc::invalid_uri, "/x/$id", "a b");
    refused(R"({"$ref": "#/x", "x": {"items": 1}})", js::errc::not_a_schema, "/x/items", "");
    // So it is for a schema below one of them.
    refused(
        R"({"allOf": [{"$ref": "#/x"}, {"$ref": "urn:in"}], "x": {"items": {"$id": "urn:in"}}})",
        js::errc::unresolvable_reference, "/allOf/1/$ref", "urn:in");
    refused(R"({"allOf": [{"$ref": "#/x"}, {"$ref": "#n"}], "x": {"items": {"$anchor": "n"}}})",
            js::errc::unresolvable_reference, "/allOf/1/$ref", "#n");
    // The nearest schema above one gives its resource and the start of its pointer.
    const auto below = compile(R"({
        "$ref": "#/items/not/x~1y/0",
        "items": {"$id": "http://b/in", "not": {
            "x/y": [{"$ref": "leaf"}], "$defs": {"l": {"$id": "leaf", "type": "null"}}}}
    })");
    if (below) {
        const auto outcome = below->validate(boost::json::value(1));
        BOOST_TEST_EQ(outcome->errors()[0].absolute_keyword_location(), "http://b/leaf#/type");
        BOOST_TEST_EQ(outcome->errors()[1].absolute_keyword_location(),
                      "http://b/in#/not/x~1y/0/$ref");
    }
    // A chain of them inside one another is walked once, each value one node.
    std::string inner = "{}";
    std::string references;
    std::string pointer = "#/x";
    for (int i = 0; i < 200; ++i) {
        inner.insert(0, R"({"not": )");
        inner += '}';
        references.insert(0, R"(,{"$ref": ")" + pointer + R"("})");
        pointer += "/not";
    }
    const auto chain = compile(R"({"allOf": [true)" + references + R"(], "x": )" + inner + "}");
    if (chain) {
        BOOST_TEST_EQ(chain->ir().size(), 1U + 1U + 200U + 201U);
    }
}

// The base of a load: base_uri, else the default; a $id against it, however deep.
void bases() {
    const js::compile_options based{.base_uri = "HTTP://Example.com/a/./root.json#"};
    const auto s = validator.load(boost::json::parse("{}"), based);
    BOOST_TEST_EQ(s->string(s->resources()[0].uri), "http://example.com/a/root.json");
    // The base still finds the root when its $id names it otherwise, and fetches nothing.
    BOOST_TEST(compile(R"({"$id": "b.json", "items": {"$ref": "root.json"}})", based).has_value());
    refused("{}", js::errc::unresolvable_reference, "options", "root.json",
            {.base_uri = "root.json"});
    refused("{}", js::errc::invalid_uri, "options", "http://a b/", {.base_uri = "http://a b/"});
    // A URI past the policy's capacity.
    const std::string lengthy(5000, 'a');
    refused(R"({"$ref": ")" + lengthy + R"("})", js::errc::invalid_uri, "/$ref",
            lengthy.substr(0, 253) + "...");
    const std::string fragment = "#/$defs/" + lengthy;
    refused(R"({"properties": {"a": {"$ref": ")" + fragment + R"("}}, "$defs": {")" + lengthy +
                R"(": {}}})",
            js::errc::invalid_uri, "/properties/a/$ref", fragment.substr(0, 253) + "...");
}

// Where a refusal is: a pointer in the root's resource, and an absolute location in any other, of
// the loader and of the compiler alike.
void where_a_refusal_is() {
    refused(R"({"items": {"$id": "urn:in", "not": {"type": 1}}})", js::errc::invalid_keyword_value,
            "urn:in#/not/type", "type");
    refused(R"({"items": {"$id": "urn:in", "$schema": "urn:d"}})", js::errc::unknown_dialect,
            "/items/$schema", "urn:d");
    refused(R"({"items": {"$id": "urn:in", "not": {"$id": "urn:in"}}})",
            js::errc::duplicate_resource, "urn:in#/not/$id", "urn:in");
    refused(R"({"$defs": {"b": {"$id": "urn:in", "$ref": "#/x y"}}})", js::errc::invalid_uri,
            "urn:in#/$ref", "#/x y");
    js::registry registry;
    BOOST_TEST(
        registry.add("urn:r", boost::json::parse(R"({"a b": 1, "minLength": -1})")).has_value());
    refused(R"({"$ref": "urn:r"})", js::errc::invalid_keyword_value, "urn:r#/minLength",
            "minLength", {.registry = &registry});
    const auto compiled = validator.compile(
        boost::json::parse(R"({"items": {"$id": "urn:in", "patternProperties": {"a (": true}}})"));
    if (BOOST_TEST(compiled.has_error())) {
        BOOST_TEST(compiled.error().code == js::errc::invalid_regex);
        BOOST_TEST_EQ(std::string(compiled.error().where), "urn:in#/patternProperties/a%20(");
    }
}

// Every document's numbers are its text's, in a resource inside it too: 2^53 + 1, whose double is
// 2^53.
void exact_numbers_follow_their_document() {
    constexpr std::string_view text =
        R"({"not": {"$id": "urn:in", "$defs": {"m": {"maximum": 9007199254740993.0}}},
            "maximum": 9007199254740993.0, "x": {"maximum": 9007199254740993.0}})";
    js::registry registry;
    BOOST_TEST(registry.add("urn:doc", *js::parse(text)).has_value());
    const auto loaded = validator.load(boost::json::parse(R"({"allOf": [{"$ref": "urn:doc"},
                           {"$ref": "urn:in#/$defs/m"}, {"$ref": "urn:doc#/x"}]})"),
                                       {.registry = &registry});
    if (!BOOST_TEST(loaded.has_value())) {
        return;
    }
    const auto list = loaded->nodes(
        std::get<js::ir::subschema_list>(loaded->keywords(loaded->root())[0].data).nodes);
    for (const js::ir::node_id id : list) {
        const auto target = std::get<js::ir::reference>(loaded->keywords(id)[0].data).target;
        const auto* bound = loaded->find(target, js::ir::keyword_kind::maximum);
        if (!BOOST_TEST(bound != nullptr)) {
            continue;
        }
        const auto& n = loaded->number(std::get<js::ir::bound>(bound->data).value);
        const auto* integer = std::get_if<std::int64_t>(&n);
        BOOST_TEST(integer != nullptr && *integer == 9007199254740993);
    }
}

// The registry: what it refuses, how it spells a URI, and that it copies.
void the_registry() {
    js::registry registry;
    {
        boost::json::value document = boost::json::parse(R"({"type": "integer"})");
        BOOST_TEST(registry.add("HTTP://Example.com/%7Ea/../i#", document).has_value());
        document = nullptr;
    }
    BOOST_TEST(registry.contains("http://example.com/i"));
    BOOST_TEST(registry.contains("http://example.com/x/../i#"));
    BOOST_TEST(!registry.contains("http://example.com/j"));
    BOOST_TEST(!registry.contains("i"));
    BOOST_TEST(!registry.contains("http://example.com/i#/a"));
    const auto again = registry.add("http://example.com/i", boost::json::value(true));
    BOOST_TEST(again.error().code == js::errc::duplicate_resource);
    for (const std::string_view bad : {"i", "", "#", "http://a b/", "http://a/b#c"}) {
        const auto added = registry.add(bad, boost::json::value(true));
        BOOST_TEST(added.error().code == js::errc::invalid_uri);
        BOOST_TEST_EQ(std::string(added.error().where), std::string(bad));
    }
    js::registry moved(std::move(registry));
    js::registry assigned;
    assigned = std::move(moved);
    BOOST_TEST(assigned.contains("http://example.com/i"));
    const auto s = compile(R"({"$ref": "http://example.com/i"})", {.registry = &assigned});
    assigned = js::registry();  // a compiled schema needs the registry no more
    BOOST_TEST(valid(*s, "1"));
    BOOST_TEST(!valid(*s, "1.5"));
}

// A document keeps two names, the URI it was retrieved by and its $id, and is read once; its own
// references resolve against its $id.
void a_document_with_an_id_of_its_own() {
    js::registry registry;
    BOOST_TEST(registry
                   .add("http://a/mirror", boost::json::parse(R"({
                       "$id": "http://b/dir/real",
                       "$ref": "part",
                       "$defs": {"p": {"$id": "part", "type": "string"}}
                   })"))
                   .has_value());
    const auto s = compile(
        R"({"allOf": [{"$ref": "http://a/mirror"}, {"$ref": "http://b/dir/real"},
                      {"$ref": "http://b/dir/part"}, {"$ref": "http://a/mirror#/$defs/p"}]})",
        {.registry = &registry});
    if (!s) {
        return;
    }
    BOOST_TEST_EQ(s->ir().resources().size(), 3U);
    BOOST_TEST(valid(*s, R"("x")"));
    BOOST_TEST(!valid(*s, "1"));
    // Its $id is one the schema has already.
    refused(R"({"$id": "http://b/dir/real", "$ref": "http://a/mirror"})",
            js::errc::duplicate_resource, "http://a/mirror#/$id", "http://b/dir/real",
            {.registry = &registry});
}

// Documents may refer to one another in a circle; each is loaded once.
void documents_in_a_circle() {
    js::registry registry;
    (void)registry.add(
        "urn:a",
        boost::json::parse(R"({"properties": {"b": {"$ref": "urn:b"}}, "maxProperties": 1})"));
    (void)registry.add("urn:b", boost::json::parse(R"({"items": {"$ref": "urn:a"}})"));
    const auto s = compile(R"({"$ref": "urn:a"})", {.registry = &registry});
    if (!s) {
        return;
    }
    BOOST_TEST_EQ(s->ir().resources().size(), 3U);
    BOOST_TEST(valid(*s, R"({"b": [{"b": [{}]}]})"));
    BOOST_TEST(!valid(*s, R"({"b": [{"b": [{"b": 1, "c": 1}]}]})"));
}

// A bundled meta-schema is found after the registry and before the resolver.
void bundled_meta_schemas() {
    auto resolve =
        [](std::string_view,
           const boost::json::storage_ptr&) -> boost::system::result<boost::json::value> {
        BOOST_ERROR("the resolver is asked for a bundled meta-schema");
        return boost::json::value(true);
    };
    constexpr std::string_view schema =
        R"({"$ref": "https://json-schema.org/draft/2020-12/meta/validation#/$defs/stringArray"})";
    const auto s = compile(schema, {.resolver = js::resolver_ref(resolve)});
    if (s) {
        BOOST_TEST(valid(*s, R"(["a", "b"])"));
        BOOST_TEST(!valid(*s, R"(["a", "a"])"));
    }
    js::registry registry;
    (void)registry.add("https://json-schema.org/draft/2020-12/meta/validation",
                       boost::json::parse(R"({"$defs": {"stringArray": {"type": "null"}}})"));
    const auto shadowed = compile(schema, {.registry = &registry});
    BOOST_TEST(shadowed && valid(*shadowed, "null"));
    // A dialect outside the validator's set.
    refused(R"({"$ref": "http://json-schema.org/draft-07/schema"})", js::errc::unknown_dialect,
            "http://json-schema.org/draft-07/schema#/$schema",
            "http://json-schema.org/draft-07/schema#");
}

// The first fault is the first of the document's order, a reference's after every shape's.
void the_first_fault() {
    refused(R"({"allOf": [{"$ref": "urn:a"}, {"$ref": "urn:b"}]})",
            js::errc::unresolvable_reference, "/allOf/0/$ref", "urn:a");
    refused(R"({"allOf": [{"$ref": "urn:a"}, {"type": 1}]})", js::errc::invalid_keyword_value,
            "/allOf/1/type", "type");
    refused(R"({"$ref": 1})", js::errc::invalid_keyword_value, "/$ref", "$ref");
}

// A document reached by reference is held to the depth limit, counted from its own root.
void depth() {
    js::registry registry;
    (void)registry.add("urn:deep", boost::json::parse(R"({"items": {"items": {"items": {}}}})"));
    const std::string_view schema = R"({"items": {"items": {"$ref": "urn:deep"}}})";
    BOOST_TEST(compile(schema, {.registry = &registry, .max_schema_depth = 3}).has_value());
    refused(schema, js::errc::schema_too_deep, "urn:deep#/items/items/items", "",
            {.registry = &registry, .max_schema_depth = 2});
    refused(R"({"items": {"$id": "urn:x", "items": {"$id": "urn:y"}}})", js::errc::schema_too_deep,
            "urn:x#/items", "", {.max_schema_depth = 1});
}

}  // namespace

int main() {
    local_references();
    a_failing_target_records_reference();
    recursion_is_a_loop_of_the_plan();
    bases_resources_and_the_registry();
    the_lookup_order_and_the_resolver();
    normalization_preserves_resource_identity();
    relative_uris_use_the_retrieval_path();
    fragment_references_obey_the_url_capacity();
    fragment_references_stay_in_their_resource();
    pointer_fragments();
    anchors();
    a_pointer_crosses_into_a_resource();
    hidden_values();
    bases();
    where_a_refusal_is();
    exact_numbers_follow_their_document();
    the_registry();
    a_document_with_an_id_of_its_own();
    documents_in_a_circle();
    bundled_meta_schemas();
    the_first_fault();
    depth();
    return boost::report_errors();
}
