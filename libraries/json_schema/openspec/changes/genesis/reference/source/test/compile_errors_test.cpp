// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <span>
#include <string>
#include <string_view>

namespace js = webcpp::json_schema;

namespace {

// load() never runs the meta-schema check, so every shape fault is the loader's own here.
const js::validator_for<js::draft2020_12> validator;

void refused(std::string_view schema, js::errc code, std::string_view where,
             std::string_view what = {}, const js::compile_options& options = {}) {
    const auto loaded = validator.load(boost::json::parse(schema), options);
    if (!BOOST_TEST(loaded.has_error())) {
        return;
    }
    BOOST_TEST(loaded.error().code == code);
    BOOST_TEST_EQ(std::string(loaded.error().where), std::string(where));
    if (!what.empty()) {
        BOOST_TEST_EQ(std::string(loaded.error().what), std::string(what));
    }
}

void load_errors() {
    refused(R"({"items": 1})", js::errc::not_a_schema, "/items");  // the child, refused by the walk
    refused(R"({"type": "integr"})", js::errc::invalid_keyword_value, "/type", "type");
    refused(R"({"$schema": "urn:other"})", js::errc::unknown_dialect, "/$schema", "urn:other");
    refused(R"({"maximum": 1e400})", js::errc::invalid_number, "/maximum", "maximum");
    // A double whose shortest text needs 17 digits, which decimal64_t cannot hold exactly: refused,
    // as its text is, never rounded.
    refused(R"({"minimum": -18446744073709551615})", js::errc::invalid_number, "/minimum",
            "minimum");
    refused(R"({"$ref": "#/x"})", js::errc::invalid_json_pointer, "/$ref", "#/x");
    refused("{}", js::errc::unknown_dialect, "options", "http://json-schema.org/draft-07/schema#",
            {.default_dialect = js::dialect::draft7});
    refused(R"({"not": {"not": {"not": {"not": {}}}}})", js::errc::schema_too_deep,
            "/not/not/not/not", {}, {.max_schema_depth = 3});
    // The other codes a load returns.
    refused(R"({"$id": "urn:a#b"})", js::errc::invalid_uri, "/$id", "urn:a#b");
    refused(R"({"$defs": {"x": {"$anchor": "a"}, "y": {"$anchor": "a"}}})",
            js::errc::duplicate_anchor, "/$defs/y/$anchor", "a");
    refused(R"({"$dynamicRef": "#meta"})", js::errc::unresolvable_reference, "/$dynamicRef",
            "#meta");
    refused(R"({"items": {"$id": "urn:webcpp:root"}})", js::errc::duplicate_resource, "/items/$id",
            "urn:webcpp:root");
    refused("{}", js::errc::invalid_keyword_value, "options", "format_assertion",
            {.format_assertion = true});
}

// A compile: the regex refusal is the compiler's, since `format: regex` only annotates; an IR
// that check() refuses is refused before the compiler sees it.
void compile_errors() {
    const auto compiled =
        validator.compile(boost::json::parse(R"({"properties": {"a": {"pattern": "("}}})"));
    if (!BOOST_TEST(compiled.has_error())) {
        return;
    }
    BOOST_TEST(compiled.error().code == js::errc::invalid_regex);
    BOOST_TEST_EQ(std::string(compiled.error().where), "/properties/a/pattern");
    BOOST_TEST_EQ(std::string(compiled.error().what), "(");
    js::ir::document broken;
    (void)broken.add_resource({
        .uri = broken.intern("urn:webcpp:root"),
        .source_dialect = js::dialect::draft2020_12,
        .root = js::ir::node_id{0},
        .parent = js::ir::resource_id{0},
        .vocabularies = 0,
        .recursive_anchor = false,
    });
    // reserved, never defined
    broken.set_root(broken.reserve(js::ir::resource_id{0}, js::ir::empty_pointer));
    BOOST_TEST(validator.compile(broken).error().code == js::errc::invalid_ir);
}

void reference_errors() {
    const auto code = [](std::string_view schema) {
        return validator.compile(boost::json::parse(schema), {.validate_schema = false})
            .error()
            .code;
    };
    BOOST_TEST(code(R"({"$id": "http://a/b#frag"})") == js::errc::invalid_uri);
    BOOST_TEST(code(R"({"$ref": "http://a b/"})") == js::errc::invalid_uri);
    BOOST_TEST(code(R"({"$ref": "urn:nowhere"})") == js::errc::unresolvable_reference);
    BOOST_TEST(code(R"({"$ref": "#/$defs/missing"})") == js::errc::invalid_json_pointer);
    BOOST_TEST(code(R"({"$ref": "#/~2"})") == js::errc::invalid_json_pointer);
    BOOST_TEST(code(R"({"$defs": {"a": {"$id": "urn:x"}, "b": {"$id": "urn:x"}}})") ==
               js::errc::duplicate_resource);
    BOOST_TEST(code(R"({"$defs": {"a": {"$anchor": "x"}, "b": {"$anchor": "x"}}})") ==
               js::errc::duplicate_anchor);
}

void cycles() {
    const auto self = validator.compile(boost::json::parse(R"({"$ref": "#"})"));
    BOOST_TEST(self.error().code == js::errc::reference_cycle);
    const auto pair = validator.compile(boost::json::parse(R"({
        "$defs": {"a": {"allOf": [{"$ref": "#/$defs/b"}]}, "b": {"anyOf": [{"$ref": "#/$defs/a"}]}},
        "$ref": "#/$defs/a"
    })"));
    BOOST_TEST(pair.error().code == js::errc::reference_cycle);
    BOOST_TEST(std::string(pair.error().what).find(" -> ") != std::string::npos);
    // infinite-loop-detection.json: the same location twice is no cycle
    const auto twice = validator.compile(boost::json::parse(R"({
        "$defs": {"int": {"type": "integer"}},
        "allOf": [{"properties": {"foo": {"$ref": "#/$defs/int"}}}, {"additionalProperties": {"$ref": "#/$defs/int"}}]
    })"));
    BOOST_TEST(twice.has_value());

    const auto refused_at = [](std::string_view schema, std::string_view where,
                               std::string_view what) {
        const auto compiled = validator.compile(*js::parse(schema));
        if (!BOOST_TEST(compiled.has_error())) {
            return;
        }
        BOOST_TEST(compiled.error().code == js::errc::reference_cycle);
        BOOST_TEST_EQ(std::string(compiled.error().where), std::string(where));
        BOOST_TEST_EQ(std::string(compiled.error().what), std::string(what));
    };
    refused_at(R"({"$ref": "#"})", "/$ref", "/$ref");
    // The way into a cycle is no part of it, and a resource's locations are its own.
    refused_at(R"({"not": {"$ref": "#/$defs/a"}, "$defs": {
                   "a": {"$id": "urn:a", "dependentSchemas": {"k": {"$ref": "urn:b"}}},
                   "b": {"$id": "urn:b", "if": {"$ref": "urn:a"}}}})",
               "urn:a#/dependentSchemas",
               "urn:a#/dependentSchemas -> urn:a#/dependentSchemas/k/$ref -> urn:b#/if -> "
               "urn:b#/if/$ref");
    for (const std::string_view applicator :
         {"not", "if", R"(if": true, "then)", R"(if": true, "else)"}) {
        BOOST_TEST(
            validator
                .compile(*js::parse(R"({")" + std::string(applicator) + R"(": {"$ref": "#"}})"))
                .error()
                .code == js::errc::reference_cycle);
    }
    // Through what a $dynamicRef may find, here the root, not where it first resolves.
    refused_at(R"({"$id": "urn:root", "$dynamicAnchor": "t", "$ref": "urn:in", "$defs": {
                   "in": {"$id": "urn:in", "$dynamicRef": "#t",
                          "$defs": {"t": {"$dynamicAnchor": "t"}}}}})",
               "/$ref", "/$ref -> urn:in#/$dynamicRef");
    refused_at(R"({"$dynamicRef": "#"})", "/$dynamicRef", "/$dynamicRef");
    // Through a later subschema of each list.
    refused_at(R"({"oneOf": [true, {"$ref": "#"}]})", "/oneOf", "/oneOf -> /oneOf/1/$ref");
    refused_at(R"({"dependentSchemas": {"a": true, "b": {"$ref": "#"}}})", "/dependentSchemas",
               "/dependentSchemas -> /dependentSchemas/b/$ref");
    const auto unused = validator.compile(
        *js::parse(R"({"$defs": {"a": {"$ref": "#/$defs/a"}}, "type": "integer"})"));
    if (BOOST_TEST(unused.has_value())) {
        BOOST_TEST(unused->is_valid(boost::json::value(1)));
        BOOST_TEST(!unused->is_valid(boost::json::value(nullptr)));
    }
    // A keyword that descends into the instance consumes it.
    for (const std::string_view schema : {
             R"({"properties": {"a": {"$ref": "#"}}})",
             R"({"patternProperties": {"a": {"$ref": "#"}}})",
             R"({"additionalProperties": {"$ref": "#"}})",
             R"({"propertyNames": {"$ref": "#"}})",
             R"({"prefixItems": [{"$ref": "#"}]})",
             R"({"items": {"$ref": "#"}})",
             R"({"contains": {"$ref": "#"}})",
             R"({"$defs": {"a": {"$ref": "#"}}})",
             R"({"then": {"$ref": "#"}, "else": {"$ref": "#"}})",  // without an if, nothing
             R"({"$dynamicAnchor": "t", "items": {"$dynamicRef": "#t"}})",
             // What a $dynamicRef may not find: a plain anchor, or one of another name; and
             // whatever the scope holds, when where it first resolves is a plain anchor.
             R"({"$id": "urn:root", "$anchor": "t", "$ref": "urn:in", "$defs": {
                 "in": {"$id": "urn:in", "$dynamicRef": "#t",
                        "$defs": {"t": {"$dynamicAnchor": "t"}}}}})",
             R"({"$id": "urn:root", "$dynamicAnchor": "u", "$ref": "urn:in", "$defs": {
                 "in": {"$id": "urn:in", "$dynamicRef": "#t",
                        "$defs": {"t": {"$dynamicAnchor": "t"}}}}})",
             R"({"$id": "urn:root", "$dynamicAnchor": "t", "$ref": "urn:in", "$defs": {
                 "in": {"$id": "urn:in", "$dynamicRef": "#t",
                        "$defs": {"t": {"$anchor": "t"}}}}})",
             R"({"$defs": {"t": {"$dynamicAnchor": "t"}, "in": {"$dynamicRef": "#t"},
                           "z": {"$dynamicAnchor": "z", "$ref": "#/$defs/in"}}})",
         }) {
        BOOST_TEST(validator.compile(*js::parse(schema)).has_value());
    }
}

void the_meta_check_comes_first() {
    BOOST_TEST(validator.compile(boost::json::parse(R"({"minLength": -1})")).error().code ==
               js::errc::meta_schema_violation);
    BOOST_TEST(
        validator.compile(boost::json::parse(R"({"minLength": -1})"), {.validate_schema = false})
            .error()
            .code == js::errc::invalid_keyword_value);
}

// What applies to one value, one schema from another, is bounded as the nesting of schemas is.
void chains() {
    const auto where = [](std::string_view schema, std::size_t most) {
        const auto compiled = validator.compile(
            *js::parse(schema), {.validate_schema = false, .max_schema_depth = most});
        if (compiled) {
            return std::string("compiled");
        }
        BOOST_TEST(compiled.error().code == js::errc::schema_too_deep);
        BOOST_TEST(compiled.error().what.empty());
        return std::string(compiled.error().where);
    };
    // Three steps: the root to a, a to b, b to c.
    constexpr std::string_view three = R"({"$ref": "#/$defs/a", "$defs": {
        "c": true, "b": {"$ref": "#/$defs/c"}, "a": {"$ref": "#/$defs/b"}}})";
    BOOST_TEST_EQ(where(three, 3), "compiled");
    BOOST_TEST_EQ(where(three, 2), "/$ref");
    // Through any keyword that applies to the same value, and the longest way, not the first.
    constexpr std::string_view mixed = R"({"anyOf": [true, {"$ref": "#/$defs/a"}], "$defs": {
        "a": {"allOf": [true, {"not": {"$ref": "#/$defs/b"}}]}, "b": true}})";
    BOOST_TEST_EQ(where(mixed, 5), "compiled");
    BOOST_TEST_EQ(where(mixed, 4), "/anyOf");
    // A chain met again from another child location counts its shared suffix.
    constexpr std::string_view again = R"({"properties": {
        "a": {"$ref": "#/$defs/a"}, "z": {"$ref": "#/$defs/z"}}, "$defs": {
        "a": {"$ref": "#/$defs/b"}, "b": {"$ref": "#/$defs/c"}, "c": true,
        "z": {"$ref": "#/$defs/a"}}})";
    BOOST_TEST_EQ(where(again, 4), "compiled");
    BOOST_TEST_EQ(where(again, 3), "/properties/z/$ref");
    // A $dynamicRef is one step to whatever it may find.
    constexpr std::string_view dynamic = R"({"$id": "urn:root", "$defs": {
        "t": {"$dynamicAnchor": "t", "$ref": "#/$defs/a"}, "a": {"$ref": "#/$defs/b"}, "b": true},
        "items": {"$id": "urn:in", "$dynamicRef": "#t", "$defs": {"t": {"$dynamicAnchor": "t"}}}})";
    BOOST_TEST_EQ(where(dynamic, 3), "compiled");
    BOOST_TEST_EQ(where(dynamic, 2), "urn:in#/$dynamicRef");
    // What descends into the instance starts another.
    constexpr std::string_view consumed = R"({"$ref": "#/$defs/a", "$defs": {
        "a": {"items": {"$ref": "#/$defs/b"}}, "b": {"properties": {"x": {"$ref": "#"}}}}})";
    BOOST_TEST_EQ(where(consumed, 2), "compiled");
}

// 2019-09's $recursiveRef has a place in the IR, and no dialect that writes it yet.
void a_recursive_reference_is_refused() {
    js::ir::document d;
    const auto root = d.reserve(js::ir::resource_id{0}, js::ir::empty_pointer);
    (void)d.add_resource({
        .uri = d.intern("urn:webcpp:root"),
        .source_dialect = js::dialect::draft2019_09,
        .root = root,
        .parent = js::ir::resource_id{0},
        .vocabularies = 0,
        .recursive_anchor = false,
    });
    const auto item =
        d.reserve(js::ir::resource_id{0}, d.add_pointer(js::ir::empty_pointer, d.intern("items")));
    const js::ir::keyword reference{
        .kind = js::ir::keyword_kind::dynamic_ref,
        .name = d.intern("$recursiveRef"),
        .source = js::ir::no_value,
        .data =
            js::ir::dynamic_reference{
                .initial_target = root,
                .uri = d.intern("#"),
                .anchor = d.intern(""),
                .form = js::ir::dynamic_form::recursive,
                .bookended = false,
            },
    };
    d.define(item, js::ir::node_kind::object, std::span(&reference, 1));
    const js::ir::keyword items{
        .kind = js::ir::keyword_kind::items,
        .name = d.intern("items"),
        .source = js::ir::no_value,
        .data = js::ir::subschema{.schema = item},
    };
    d.define(root, js::ir::node_kind::object, std::span(&items, 1));
    d.set_root(root);
    const auto compiled = validator.compile(d);
    if (BOOST_TEST(compiled.has_error())) {
        BOOST_TEST(compiled.error().code == js::errc::invalid_ir);
        BOOST_TEST_EQ(std::string(compiled.error().where), "/items/$recursiveRef");
        BOOST_TEST_EQ(std::string(compiled.error().what), "$recursiveRef");
    }
}

}  // namespace

int main() {
    load_errors();
    compile_errors();
    reference_errors();
    cycles();
    chains();
    the_meta_check_comes_first();
    a_recursive_reference_is_refused();
    return boost::report_errors();
}
