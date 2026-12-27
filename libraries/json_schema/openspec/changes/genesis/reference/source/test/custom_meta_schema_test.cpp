// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Custom meta-schemas: a `$schema` that names one, its `$vocabulary`, and the check against it.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json.hpp>
#include <boost/system/error_code.hpp>

#include <cstddef>
#include <memory_resource>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

std::string_view name_of(const boost::system::error_code& code) {
    if (code == js::errc::meta_schema_violation) {
        return "violation";
    }
    if (code == js::errc::invalid_keyword_value) {
        return "shape";
    }
    if (code == js::errc::unknown_dialect) {
        return "dialect";
    }
    if (code == js::errc::unknown_vocabulary) {
        return "vocabulary";
    }
    if (code == js::errc::resolver_failed) {
        return "resolver";
    }
    if (code == js::errc::schema_too_deep) {
        return "deep";
    }
    return code == js::errc::not_a_schema ? "not a schema" : "other";
}

// What a compile or a load says: "ok", or its code's name, where and what.
template <class Result>
std::string said(const Result& result) {
    if (result) {
        return "ok";
    }
    const js::diagnostic d = result.error();
    return std::string(name_of(d.code)) + " " + std::string(d.where) + " " + std::string(d.what);
}

std::string answer(std::string_view schema, const js::compile_options& options = {}) {
    return said(validator.compile(*js::parse(schema), options));
}

// Whether `instance` is valid against `schema`, which must compile.
bool accepts(std::string_view schema, std::string_view instance,
             const js::compile_options& options) {
    const auto compiled = validator.compile(*js::parse(schema), options);
    return BOOST_TEST(compiled.has_value()) && compiled->is_valid(boost::json::parse(instance));
}

// A meta-schema at `uri` whose `$vocabulary` is `vocabulary`, with the members `more`.
std::string meta(std::string_view uri, std::string_view vocabulary, std::string_view more = "") {
    std::string text = R"({"$schema": "https://json-schema.org/draft/2020-12/schema", "$id": ")";
    text.append(uri).append(R"(", "$dynamicAnchor": "meta", "$vocabulary": )").append(vocabulary);
    return text.append(more).append("}");
}

constexpr std::string_view core_and_applicator = R"({
    "https://json-schema.org/draft/2020-12/vocab/core": true,
    "https://json-schema.org/draft/2020-12/vocab/applicator": true
})";

void a_custom_meta_schema_checks_exact_numeric_assertions() {
    js::registry registry;
    const auto integer_meta = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "properties": {"minimum": {"type": "integer"}, "x": {"multipleOf": 3e-330}}
    })");
    BOOST_TEST(registry.add("urn:integer-meta", *integer_meta).has_value());
    const js::compile_options options{.registry = &registry};
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:integer-meta", "minimum": 0})", options), "ok");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:integer-meta", "minimum": 1e-330})", options),
                  "violation /minimum type");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:integer-meta", "x": 6e-330})", options), "ok");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:integer-meta", "x": 1e-330})", options),
                  "violation /x multipleOf");
}

void equality_uses_exact_numbers_in_both_documents() {
    js::registry registry;
    const auto equality_meta = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "properties": {
            "a": {"$ref": "urn:constant"},
            "b": {"enum": [[1e-330], [3e-330]]},
            "c": {"uniqueItems": true}
        }
    })");
    BOOST_TEST(registry.add("urn:equality-meta", *equality_meta).has_value());
    BOOST_TEST(
        registry.add("urn:constant", *js::parse(R"({"const": {"x/y~": [1e-330]}})")).has_value());
    const js::compile_options options{.registry = &registry};
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:equality-meta", "a": {"x/y~": [10e-331]},
                            "b": [3e-330], "c": [1e-330, 2e-330]})",
                         options),
                  "ok");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:equality-meta", "a": {"x/y~": [2e-330]}})", options),
                  "violation /a const");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:equality-meta", "b": [2e-330]})", options),
                  "violation /b enum");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:equality-meta", "c": [1e-330, 10e-331]})", options),
                  "violation /c uniqueItems");
}

// An enum long enough to be hashed, whose values' doubles are all zero.
void a_hashed_enum_uses_exact_numbers_too() {
    js::registry registry;
    const auto meta = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "properties": {
            "b": {"enum": [1e-330, 2e-330, 3e-330, 4e-330, 5e-330, 6e-330, 7e-330, 8e-330, 9e-330]}
        }
    })");
    BOOST_TEST(registry.add("urn:hashed-meta", *meta).has_value());
    const js::compile_options options{.registry = &registry};
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:hashed-meta", "b": 70e-331})", options), "ok");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:hashed-meta", "b": 10e-330})", options),
                  "violation /b enum");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:hashed-meta", "b": 0})", options),
                  "violation /b enum");
}

void a_numeric_assertion_cannot_hide_an_unsupported_number() {
    js::registry registry;
    const auto negated_meta = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "properties": {"a/b~": {"items": {"not": {"minimum": 1}}}}
    })");
    BOOST_TEST(registry.add("urn:negated-meta", *negated_meta).has_value());
    const js::compile_options options{.registry = &registry};
    const auto source = js::parse(R"({
        "$schema": "urn:negated-meta",
        "a/b~": [0.30000000000000001]
    })");
    const auto s = validator.compile(*source, options);
    if (BOOST_TEST(s.has_error())) {
        BOOST_TEST(s.error().code == js::errc::invalid_number);
        BOOST_TEST_EQ(std::string_view(s.error().where), "/a~1b~0/0");
        BOOST_TEST_EQ(std::string_view(s.error().what), "minimum");
    }
    BOOST_TEST_EQ(
        answer(R"({"$schema": "urn:negated-meta", "unused": 0.30000000000000001})", options), "ok");
}

void an_unsupported_operand_names_its_meta_schema_document() {
    js::registry registry;
    const auto operand_meta = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "properties": {"x": {"$ref": "urn:operand"}}
    })");
    BOOST_TEST(registry.add("urn:operand-meta", *operand_meta).has_value());
    BOOST_TEST(
        registry.add("urn:operand", *js::parse(R"({"const": [0.30000000000000001]})")).has_value());
    const auto s = validator.compile(*js::parse(R"({"$schema": "urn:operand-meta", "x": [0.3]})"),
                                     {.registry = &registry});
    if (BOOST_TEST(s.has_error())) {
        BOOST_TEST(s.error().code == js::errc::invalid_number);
        BOOST_TEST_EQ(std::string_view(s.error().where), "urn:operand#/const/0");
        BOOST_TEST_EQ(std::string_view(s.error().what), "const");
    }
}

void vocabularies_switch_keywords() {
    js::registry registry;
    (void)registry.add("http://a/m", *js::parse(meta("http://a/m", core_and_applicator)));
    const js::compile_options options{.registry = &registry};
    BOOST_TEST(accepts(R"({"$schema": "http://a/m", "minimum": 10})", "1", options));
    BOOST_TEST(!accepts(R"({"$schema": "http://a/m", "not": {}})", "1", options));
    BOOST_TEST(accepts(R"({"$schema": "http://a/m#", "minimum": 10})", "1", options));
    BOOST_TEST(accepts(R"({"$schema": "HTTP://A/x/../m", "minimum": 10})", "1", options));
    // A keyword switched off is unknown: its value has no shape, and its schemas are not read.
    const auto s = validator.load(
        *js::parse(R"({"$schema": "http://a/m", "minimum": "x", "contentSchema": 3})"), options);
    if (!BOOST_TEST(s.has_value())) {
        return;
    }
    BOOST_TEST(s->check().has_value());
    for (const auto& k : s->keywords(s->root())) {
        BOOST_TEST(k.kind == js::ir::keyword_kind::unknown);
    }
    namespace bit = js::ir::vocabulary_bit;
    BOOST_TEST_EQ(s->resources().front().vocabularies, bit::core | bit::applicator);
    BOOST_TEST(s->resources().front().source_dialect == js::dialect::draft2020_12);
}

void required_and_optional_vocabularies() {
    js::registry registry;
    const auto add = [&](std::string_view uri, std::string_view vocabulary) {
        BOOST_TEST(registry.add(uri, *js::parse(meta(uri, vocabulary))).has_value());
    };
    add("http://a/required", R"({"urn:unknown:vocabulary": true})");
    add("http://a/optional", R"({"urn:unknown:vocabulary": false})");
    add("http://a/false", R"({"https://json-schema.org/draft/2020-12/vocab/validation": false})");
    add("http://a/older", R"({"https://json-schema.org/draft/2019-09/vocab/validation": true})");
    add("http://a/shape", R"({"urn:a": 1})");
    add("http://a/list", "[]");
    const js::compile_options options{.registry = &registry};
    const std::string_view refused =
        "vocabulary http://a/required#/$vocabulary/urn:unknown:vocabulary urn:unknown:vocabulary";
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/required"})", options), refused);
    BOOST_TEST_EQ(said(validator.load(*js::parse(R"({"$schema": "http://a/required"})"), options)),
                  refused);
    // Core is read whatever the list says: without it no list would be.
    BOOST_TEST(
        !accepts(R"({"$schema": "http://a/optional", "$ref": "#/a", "a": false})", "1", options));
    BOOST_TEST(accepts(R"({"$schema": "http://a/optional", "type": "null"})", "1", options));
    // False is for who does not know a vocabulary: a known one is read.
    BOOST_TEST(!accepts(R"({"$schema": "http://a/false", "type": "null"})", "1", options));
    BOOST_TEST(answer(R"({"$schema": "http://a/older"})", options).starts_with("vocabulary "));
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/shape"})", options),
                  "shape http://a/shape#/$vocabulary $vocabulary");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/list"})", options),
                  "shape http://a/list#/$vocabulary $vocabulary");
}

// Whether `format` asserts in the schema whose `$vocabulary` is `vocabulary`; "unknown" when off.
std::string_view format_under(std::string_view vocabulary) {
    js::registry registry;
    (void)registry.add("urn:m", *js::parse(meta("urn:m", vocabulary)));
    const auto s = validator.load(*js::parse(R"({"$schema": "urn:m", "format": "date"})"),
                                  {.registry = &registry});
    if (!BOOST_TEST(s.has_value())) {
        return "";
    }
    for (const auto& k : s->keywords(s->root())) {
        if (const auto* format = std::get_if<js::ir::format_payload>(&k.data)) {
            return format->assertion ? "asserts" : "annotates";
        }
    }
    return "unknown";
}

void format_vocabularies() {
    BOOST_TEST_EQ(format_under("{}"), "unknown");
    BOOST_TEST_EQ(
        format_under(R"({"https://json-schema.org/draft/2020-12/vocab/format-annotation": true})"),
        "annotates");
    BOOST_TEST_EQ(
        format_under(R"({"https://json-schema.org/draft/2020-12/vocab/format-assertion": true})"),
        "asserts");
    BOOST_TEST_EQ(
        format_under(R"({"https://json-schema.org/draft/2020-12/vocab/format-assertion": false})"),
        "asserts");
    const auto official = validator.load(*js::parse(R"({"format": "date"})"));
    const auto& k = official->keywords(official->root()).front();
    BOOST_TEST(!std::get<js::ir::format_payload>(k.data).assertion);
}

// The vocabulary makes `format` assert, whatever the options say and whatever its value; a name the
// set does not hold still annotates.
void the_format_assertion_vocabulary() {
    js::registry registry;
    for (const std::string_view value : {"true", "false"}) {
        const std::string uri = "urn:asserts-" + std::string(value);
        const std::string vocabulary =
            R"({"https://json-schema.org/draft/2020-12/vocab/format-assertion": )" +
            std::string(value) + "}";
        BOOST_TEST(registry.add(uri, *js::parse(meta(uri, vocabulary))).has_value());
        const js::compile_options options{.registry = &registry};
        const std::string schema = R"({"$schema": ")" + uri + R"(", "format": )";
        BOOST_TEST(!accepts(schema + R"("date"})", "\"2026-13-01\"", options));
        BOOST_TEST(accepts(schema + R"("date"})", "\"2026-12-23\"", options));
        BOOST_TEST(accepts(schema + R"("no such format"})", "\"x\"", options));
    }
}

// `format_assertion` is about the instances of the schema, not about what checks the schema.
void the_check_does_not_assert_formats() {
    js::registry registry;
    const auto checks = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "properties": {"title": {"format": "date"}}
    })");
    BOOST_TEST(registry.add("urn:titles", *checks).has_value());
    const js::compile_options options{.registry = &registry, .format_assertion = true};
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:titles", "title": "x"})", options), "ok");
    BOOST_TEST(
        !accepts(R"({"$schema": "urn:titles", "title": "x", "format": "date"})", "\"x\"", options));
    // Its own vocabulary may ask for it.
    const std::string strict = meta("urn:strict", R"({
        "https://json-schema.org/draft/2020-12/vocab/applicator": true,
        "https://json-schema.org/draft/2020-12/vocab/format-assertion": true
    })");
    const std::string_view titles = R"({
        "$schema": "urn:strict",
        "properties": {"title": {"format": "date"}}
    })";
    BOOST_TEST(registry.add("urn:strict", *js::parse(strict)).has_value());
    BOOST_TEST(registry.add("urn:strict-titles", *js::parse(titles)).has_value());
    const js::compile_options plain{.registry = &registry};
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:strict-titles", "title": "x"})", plain),
                  "violation /title format");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:strict-titles", "title": "2026-12-23"})", plain),
                  "ok");
}

// A custom meta-schema checks its schemas, through its own `$dynamicAnchor` at every level.
void the_check_is_the_custom_one() {
    js::registry registry;
    (void)registry.add("http://a/m", *js::parse(meta("http://a/m", core_and_applicator, R"(,
        "allOf": [
            {"$ref": "https://json-schema.org/draft/2020-12/meta/core"},
            {"$ref": "https://json-schema.org/draft/2020-12/meta/applicator"}
        ],
        "properties": {"title": {"maxLength": 2}})")));
    const js::compile_options options{.registry = &registry};
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/m", "minimum": "x"})", options), "ok");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/m", "items": {"title": "long"}})", options),
                  "violation /items/title maxLength");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/m", "items": {"title": "long"}})",
                         {.registry = &registry, .validate_schema = false}),
                  "ok");
    BOOST_TEST_EQ(answer(R"({"title": "long"})", options), "ok");
    // Two dialects in one compile, each document checked by its own.
    (void)registry.add("http://a/other",
                       *js::parse(R"({"$schema": "http://a/m", "title": "long"})"));
    BOOST_TEST_EQ(answer(R"({"title": "long", "$ref": "http://a/other"})", options),
                  "violation http://a/other#/title maxLength");
}

// A custom meta-schema's own faults are spelled from its URI, whatever its `$id`.
void a_meta_schema_at_fault() {
    js::registry registry;
    const auto add = [&](std::string_view uri, std::string_view text) {
        BOOST_TEST(registry.add(uri, *js::parse(text)).has_value());
    };
    add("http://a/shape", R"({"properties": {"a b": {"minLength": "x"}}})");
    add("http://a/pattern", R"({"$id": "http://b/", "pattern": "("})");
    add("http://a/inner", R"({"$defs": {"a": {"$id": "http://b/in", "type": 3}}})");
    add("http://a/lost", R"({"$ref": "http://a/nowhere"})");
    add("http://a/three", "3");
    add("http://a/boolean", "false");
    add("http://a/schema", R"({"$schema": 3})");
    const js::compile_options options{.registry = &registry};
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/shape"})", options),
                  "shape http://a/shape#/properties/a%20b/minLength minLength");
    BOOST_TEST(answer(R"({"$schema": "http://a/pattern"})", options)
                   .starts_with("other http://a/pattern#/pattern "));
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/inner"})", options),
                  "shape http://b/in#/type type");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/lost"})", options),
                  "other http://a/lost#/$ref http://a/nowhere");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/three"})", options),
                  "not a schema http://a/three# ");
    // A load, which checks nothing, finds it too.
    BOOST_TEST_EQ(said(validator.load(*js::parse(R"({"$schema": "http://a/three"})"), options)),
                  "not a schema http://a/three# ");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/boolean"})", options), "violation  ");
    // A fault of the root as a whole, which only a document built in code has.
    boost::json::object not_utf8;
    not_utf8["\xff"] = 1;
    BOOST_TEST(registry.add("http://a/bytes", not_utf8).has_value());
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/bytes"})", options),
                  "shape http://a/bytes# a name not UTF-8");
    // Its references are relative to the URI it was found by.
    add("http://a/b/relative", R"({"$ref": "../shared"})");
    add("http://a/shared", R"({"maxProperties": 1})");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/b/relative"})", options), "ok");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/b/relative", "title": ""})", options),
                  "violation  maxProperties");
    BOOST_TEST_EQ(answer(R"({"$schema": "http://a/schema"})", options),
                  "shape http://a/schema#/$schema $schema");
}

// The dialect is the one at the end of the meta-schemas' own `$schema`s.
void chains_of_meta_schemas() {
    js::registry registry;
    const auto add = [&](std::string_view uri, std::string_view text) {
        BOOST_TEST(registry.add(uri, *js::parse(text)).has_value());
    };
    add("urn:last", meta("urn:last", core_and_applicator));
    add("urn:first", R"({"$schema": "urn:last", "title": "no vocabulary of its own"})");
    add("urn:self", R"({"$schema": "urn:self"})");
    add("urn:one", R"({"$schema": "urn:two"})");
    add("urn:two", R"({"$schema": "urn:one"})");
    add("urn:draft7", R"({"$schema": "http://json-schema.org/draft-07/schema#"})");
    add("urn:dangling", R"({"$schema": "urn:nowhere"})");
    const js::compile_options options{.registry = &registry};
    // Its `$vocabulary` is its own: without one it has every vocabulary of its dialect.
    BOOST_TEST(!accepts(R"({"$schema": "urn:first", "minimum": 10})", "1", options));
    BOOST_TEST_EQ(
        said(validator.load(*js::parse(R"({"$schema": "urn:first", "minimum": "x"})"), options)),
        "shape /minimum minimum");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:self"})", options),
                  "dialect urn:self#/$schema urn:self");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:one"})", options), "dialect urn:two#/$schema urn:one");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:draft7"})", options),
                  "dialect urn:draft7#/$schema http://json-schema.org/draft-07/schema#");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:dangling"})", options),
                  "dialect urn:dangling#/$schema urn:nowhere");
    BOOST_TEST_EQ(answer(R"({"items": {"$id": "urn:i", "$schema": "urn:nowhere"}})", options),
                  "dialect /items/$schema urn:nowhere");
    // What names no meta-schema, and an official URI spelled otherwise.
    for (const std::string_view uri :
         {"m", "http://a/m#x", "http://a b/", "HTTPS://json-schema.org/draft/2020-12/schema"}) {
        BOOST_TEST_EQ(answer(std::string(R"({"$schema": ")").append(uri).append(R"("})"), options),
                      std::string("dialect /$schema ").append(uri));
    }
    // A part of the official one is a meta-schema too, bundled; it lists no vocabulary.
    BOOST_TEST(
        !accepts(R"({"$schema": "https://json-schema.org/draft/2020-12/meta/core", "minimum": 10})",
                 "1", js::compile_options()));
}

void the_resolver() {
    std::string asked;
    const auto resolve =
        [&](std::string_view uri,
            boost::json::storage_ptr storage) -> boost::system::result<boost::json::value> {
        asked.append(uri).append(" ");
        if (uri == "urn:m") {
            return boost::json::parse(meta("urn:m", core_and_applicator), std::move(storage));
        }
        return js::make_error_code(js::errc::unresolvable_reference);
    };
    const js::compile_options options{.resolver = resolve};
    BOOST_TEST(accepts(
        R"({"$schema": "urn:m", "minimum": 10, "items": {"$id": "urn:i", "$schema": "urn:m"}})",
        "1", options));
    BOOST_TEST_EQ(asked, "urn:m ");  // for the dialect of two resources and for the check
    asked.clear();
    BOOST_TEST(accepts(R"({"$schema": "urn:m", "$ref": "urn:m"})", "{}", options));
    BOOST_TEST_EQ(asked, "urn:m ");
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:x"})", options), "resolver /$schema urn:x");
}

// A resolver that answers each URI with another to ask ends, for the load's bound.
void an_endless_chain() {
    std::size_t asked = 0;
    const auto resolve =
        [&](std::string_view /*uri*/,
            boost::json::storage_ptr storage) -> boost::system::result<boost::json::value> {
        ++asked;
        boost::json::object next(std::move(storage));
        next["$schema"] = std::string("urn:n").append(std::to_string(asked));
        return boost::json::value(std::move(next));
    };
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:n0"})", {.resolver = resolve, .max_schema_depth = 9}),
                  "deep /$schema urn:n0");
    BOOST_TEST_EQ(asked, 10U);
}

// At the depth limit, 21 here, a `contains` that passes though its items are too deep leaves the
// error after it as it is anywhere else: the deeper one, of `maxItems`, and not its `allOf`.
void an_error_after_a_limit() {
    js::registry registry;
    (void)registry.add("urn:m", *js::parse(meta("urn:m", core_and_applicator, R"(,
        "properties": {"x": {"anyOf": [{"type": "string"}, {"$ref": "#/$defs/n"}]}},
        "$defs": {"n": {"contains": true, "minContains": 0, "allOf": [{"maxItems": 1}],
                        "items": {"$ref": "#/$defs/n"}}})")));
    std::string where = "/x";
    std::string nested = "1, 1";
    for (int i = 0; i < 21; ++i) {
        nested.insert(0, "[").append("]");
        where += i == 0 ? "" : "/0";
    }
    BOOST_TEST_EQ(answer(R"({"$schema": "urn:m", "x": )" + nested + "}",
                         {.registry = &registry, .max_schema_depth = 9}),
                  "violation " + where + " maxItems");
}

// A document without `$schema` is read as the schema around it, or the one that refers to it.
void what_is_inherited() {
    js::registry registry;
    (void)registry.add("http://a/m", *js::parse(meta("http://a/m", core_and_applicator)));
    (void)registry.add("http://a/plain", *js::parse(R"({"minimum": 10})"));
    (void)registry.add(
        "http://a/official",
        *js::parse(
            R"({"$schema": "https://json-schema.org/draft/2020-12/schema", "minimum": 10})"));
    const js::compile_options options{.registry = &registry};
    BOOST_TEST(accepts(R"({"$schema": "http://a/m", "$ref": "plain", "$id": "http://a/s"})", "1",
                       options));
    BOOST_TEST(!accepts(R"({"$schema": "http://a/m", "$ref": "http://a/official"})", "1", options));
    BOOST_TEST(accepts(R"({"$schema": "http://a/m", "allOf": [{"$id": "urn:i", "minimum": 10}]})",
                       "1", options));
    BOOST_TEST(!accepts(
        R"({"allOf": [{"$id": "urn:i", "$schema": "http://a/m", "minimum": 10}, {"minimum": 5}]})",
        "1", options));
    BOOST_TEST(accepts(R"({"allOf": [{"$id": "urn:i", "$schema": "http://a/m", "minimum": 10}]})",
                       "1", options));
}

// Nothing of a custom meta-schema outlives the compile, in its allocator or in the registry's.
void memory() {
    webcpp::test::counting_resource kept;
    js::registry registry{std::pmr::polymorphic_allocator<std::byte>(&kept)};
    (void)registry.add("http://a/m", *js::parse(meta("http://a/m", core_and_applicator)));
    const std::size_t before = kept.live;
    webcpp::test::counting_resource used;
    BOOST_TEST(validator
                   .compile(*js::parse(R"({"$schema": "http://a/m"})"), {.registry = &registry},
                            std::pmr::polymorphic_allocator<std::byte>(&used))
                   .has_value());
    BOOST_TEST_EQ(used.live, 0U);
    BOOST_TEST_EQ(kept.live, before);
}

}  // namespace

int main() {
    a_custom_meta_schema_checks_exact_numeric_assertions();
    equality_uses_exact_numbers_in_both_documents();
    a_hashed_enum_uses_exact_numbers_too();
    a_numeric_assertion_cannot_hide_an_unsupported_number();
    an_unsupported_operand_names_its_meta_schema_document();
    vocabularies_switch_keywords();
    required_and_optional_vocabularies();
    format_vocabularies();
    the_format_assertion_vocabulary();
    the_check_does_not_assert_formats();
    the_check_is_the_custom_one();
    a_meta_schema_at_fault();
    chains_of_meta_schemas();
    the_resolver();
    an_endless_chain();
    an_error_after_a_limit();
    what_is_inherited();
    memory();
    return boost::report_errors();
}
