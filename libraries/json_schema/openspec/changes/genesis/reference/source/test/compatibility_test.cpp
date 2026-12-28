// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The keywords of older drafts that 2020-12 reads too, `definitions` and `dependencies`, and what
// a keyword nothing knows becomes.

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace js = webcpp::json_schema;
namespace ir = js::ir;
using k = ir::keyword_kind;

namespace {

const js::validator_for<js::draft2020_12> validator;

js::result<ir::document> load(std::string_view schema, const js::compile_options& options = {}) {
    return validator.load(*js::parse(schema), options);
}

std::string_view name_of(const boost::system::error_code& code) {
    if (code == js::errc::duplicate_keyword) {
        return "duplicate";
    }
    if (code == js::errc::unknown_keyword) {
        return "unknown";
    }
    if (code == js::errc::invalid_keyword_value) {
        return "shape";
    }
    if (code == js::errc::not_a_schema) {
        return "not a schema";
    }
    return code == js::errc::unresolvable_reference ? "unresolvable" : "other";
}

// What a load or a compile says: "ok", or its code's name, where and what.
template <class Result>
std::string said(const Result& result) {
    if (result) {
        return "ok";
    }
    const js::diagnostic d = result.error();
    return std::string(name_of(d.code)) + " " + std::string(d.where) + " " + std::string(d.what);
}

std::string loading(std::string_view schema, const js::compile_options& options = {}) {
    return said(load(schema, options));
}

std::string compiling(std::string_view schema, const js::compile_options& options = {}) {
    return said(validator.compile(*js::parse(schema), options));
}

// Whether `schema` compiles and accepts `instance`.
bool accepts(std::string_view schema, std::string_view instance,
             const js::compile_options& options = {}) {
    const auto s = validator.compile(*js::parse(schema), options);
    return BOOST_TEST(s.has_value()) && s->is_valid(boost::json::parse(instance));
}

// The keywords of the root of `schema`, each its kind's number and its name, in the IR's order.
std::string keywords(std::string_view schema, const js::compile_options& options = {}) {
    const auto d = load(schema, options);
    if (!BOOST_TEST(d.has_value()) || !BOOST_TEST(d->check().has_value())) {
        return said(d);
    }
    std::string out;
    for (const ir::keyword& keyword : d->keywords(d->root())) {
        out += out.empty() ? "" : " ";
        out += std::to_string(static_cast<int>(keyword.kind));
        out += ':';
        out += d->string(keyword.name);
    }
    return out;
}

void definitions_are_defs() {
    BOOST_TEST_EQ(keywords(R"({"definitions": {"a": true}})"), "3:definitions");
    const std::string_view schema = R"({
        "definitions": {
            "name": {"$id": "urn:name", "type": "string"},
            "size": {"$anchor": "size", "type": "integer"}
        },
        "properties": {"name": {"$ref": "urn:name"}, "size": {"$ref": "#size"},
                       "again": {"$ref": "#/definitions/size"}}
    })";
    BOOST_TEST(accepts(schema, R"({"name": "a", "size": 1, "again": 2})"));
    BOOST_TEST(!accepts(schema, R"({"name": 1})"));
    BOOST_TEST(!accepts(schema, R"({"size": "a"})"));
    BOOST_TEST(!accepts(schema, R"({"again": "a"})"));
    // It is read as `$defs` is, so what it holds is judged.
    BOOST_TEST_EQ(loading(R"({"definitions": 3})"), "shape /definitions definitions");
    BOOST_TEST_EQ(loading(R"({"definitions": {"a": 3}})"), "not a schema /definitions/a ");
    BOOST_TEST_EQ(loading(R"({"definitions": {"a": {"minLength": -1}}})"),
                  "shape /definitions/a/minLength minLength");
}

void dependencies_are_split() {
    const std::string_view schema =
        R"({"dependencies": {"a": ["b", "c"], "d": {"required": ["e"]}, "f": false, "g": []}})";
    BOOST_TEST_EQ(keywords(schema), "59:dependencies 17:dependencies");
    BOOST_TEST(accepts(schema, "{}"));
    BOOST_TEST(accepts(schema, R"({"b": 1, "e": 1, "g": 1})"));
    BOOST_TEST(accepts(schema, R"({"a": 1, "b": 1, "c": 1})"));
    BOOST_TEST(!accepts(schema, R"({"a": 1, "b": 1})"));
    BOOST_TEST(accepts(schema, R"({"d": 1, "e": 1})"));
    BOOST_TEST(!accepts(schema, R"({"d": 1})"));
    BOOST_TEST(!accepts(schema, R"({"f": 1})"));
    BOOST_TEST(accepts(schema, "[1]"));
    // One form alone is one keyword, and none at all is inert.
    BOOST_TEST_EQ(keywords(R"({"dependencies": {"a": ["b"]}})"), "59:dependencies");
    BOOST_TEST_EQ(keywords(R"({"dependencies": {"a": true}})"), "17:dependencies");
    BOOST_TEST_EQ(keywords(R"({"dependencies": {}})"), "91:dependencies");
}

// A schema in `dependencies` is a node: a reference reaches it, and its `$id` opens a resource.
void dependencies_hold_schemas() {
    const std::string_view schema = R"({
        "dependencies": {"a": ["b"], "x/y": {"$id": "urn:d", "minProperties": 2}},
        "properties": {"p": {"$ref": "#/dependencies/x~1y"}, "q": {"$ref": "urn:d"}}
    })";
    BOOST_TEST(accepts(schema, R"({"p": {"1": 1, "2": 2}, "q": {"1": 1, "2": 2}})"));
    BOOST_TEST(!accepts(schema, R"({"p": {"1": 1}})"));
    BOOST_TEST(!accepts(schema, R"({"q": {"1": 1}})"));
    BOOST_TEST(!accepts(schema, R"({"x/y": 1})"));
    // A chain through it that never ends is refused, as one through `dependentSchemas` is.
    const auto endless = validator.compile(*js::parse(R"({"dependencies": {"a": {"$ref": "#"}}})"));
    BOOST_TEST(endless.error().code == js::errc::reference_cycle);
}

// Each `dependencies` has its own members, whatever the one read before it held.
void dependencies_one_after_another() {
    const auto d = load(R"({"allOf": [{"dependencies": {"a": ["b"], "c": {}}},
                                      {"dependencies": {"a": ["b"]}},
                                      {"dependencies": {"c": {}}}]})");
    if (!BOOST_TEST(d.has_value())) {
        return;
    }
    const ir::range nodes = std::get<ir::subschema_list>(d->find(d->root(), k::all_of)->data).nodes;
    std::string out;
    for (const ir::node_id node : d->nodes(nodes)) {
        for (const ir::keyword& keyword : d->keywords(node)) {
            out += std::to_string(static_cast<int>(keyword.kind));
            out += ' ';
        }
        out += "/ ";
    }
    BOOST_TEST_EQ(out, "59 17 / 59 / 17 / ");
}

void dependencies_of_the_wrong_shape() {
    BOOST_TEST_EQ(loading(R"({"dependencies": []})"), "shape /dependencies dependencies");
    BOOST_TEST_EQ(loading(R"({"dependencies": {"a": [1]}})"), "shape /dependencies dependencies");
    BOOST_TEST_EQ(loading(R"({"dependencies": {"a": ["b", "b"]}})"),
                  "shape /dependencies dependencies");
    // Draft 3's one name is no schema of 2020-12.
    BOOST_TEST_EQ(loading(R"({"dependencies": {"a": "b"}})"), "not a schema /dependencies/a ");
}

// Each error names the keyword the schema was written with, and the place in it.
void errors_name_the_keyword_written() {
    const auto s = validator.compile(
        *js::parse(R"({"dependencies": {"a": ["b"], "c": {"required": ["d"]}}})"));
    if (!BOOST_TEST(s.has_value())) {
        return;
    }
    const boost::json::value instance = boost::json::parse(R"({"a": 1, "c": 1})");
    const auto outcome = s->validate(instance);
    if (!BOOST_TEST(outcome.has_value())) {
        return;
    }
    std::string out;
    for (const js::error& e : outcome->errors()) {
        out += std::to_string(static_cast<int>(e.kind()));
        out += ' ';
        out += e.keyword_location();
        out += '\n';
    }
    BOOST_TEST_EQ(out,
                  "24 /dependencies\n"
                  "23 /dependencies/c/required\n"
                  "29 /dependencies\n");
}

// The old name beside the new one is refused, whichever comes first, where both are one keyword.
void both_names_are_refused() {
    BOOST_TEST_EQ(loading(R"({"$defs": {}, "definitions": {}})"),
                  "duplicate /definitions definitions and $defs");
    BOOST_TEST_EQ(compiling(R"({"items": {"definitions": {}, "$defs": {}}})"),
                  "duplicate /items/definitions definitions and $defs");
    BOOST_TEST_EQ(loading(R"({"dependentRequired": {}, "dependencies": {"a": ["b"]}})"),
                  "duplicate /dependencies dependencies and dependentRequired");
    BOOST_TEST_EQ(loading(R"({"dependencies": {"a": {}}, "dependentSchemas": {}})"),
                  "duplicate /dependencies dependencies and dependentSchemas");
    // Two keywords, not one twice.
    BOOST_TEST_EQ(keywords(R"({"dependencies": {"a": ["b"]}, "dependentSchemas": {}})"),
                  "59:dependencies 17:dependentSchemas");
    BOOST_TEST_EQ(keywords(R"({"dependencies": {"a": {}}, "dependentRequired": {}})"),
                  "17:dependencies 59:dependentRequired");
    BOOST_TEST_EQ(
        keywords(R"({"dependencies": {}, "dependentRequired": {}, "dependentSchemas": {}})"),
        "91:dependencies 59:dependentRequired 17:dependentSchemas");
    // With the option off the old name is unknown, and the schema compiles.
    const js::compile_options off{.compatibility_keywords = false};
    BOOST_TEST_EQ(keywords(R"({"$defs": {}, "definitions": {}})", off), "3:$defs 90:definitions");
    BOOST_TEST_EQ(compiling(R"({"$defs": {}, "definitions": {}})", off), "ok");
}

void without_compatibility() {
    const js::compile_options off{.compatibility_keywords = false};
    BOOST_TEST_EQ(keywords(R"({"definitions": 3, "dependencies": 3})", off),
                  "90:definitions 90:dependencies");
    BOOST_TEST(accepts(R"({"dependencies": {"a": ["b"]}})", R"({"a": 1})", off));
    // A pointer still reaches into it, but its `$id` opens nothing.
    BOOST_TEST(!accepts(R"({"definitions": {"a": {"type": "string"}}, "$ref": "#/definitions/a"})",
                        "1", off));
    BOOST_TEST_EQ(loading(R"({"definitions": {"a": {"$id": "urn:a"}}, "$ref": "urn:a"})", off),
                  "unresolvable /$ref urn:a");
    BOOST_TEST_EQ(loading(R"({"definitions": {}})", {.unknown = js::unknown_keywords::reject,
                                                     .compatibility_keywords = false}),
                  "unknown /definitions definitions");
}

// The custom meta-schema `uri`, with the vocabularies `names` of 2020-12 on.
std::string meta(std::string_view uri, std::span<const std::string_view> names) {
    std::string out = R"({"$schema": "https://json-schema.org/draft/2020-12/schema", "$id": ")";
    out += uri;
    out += R"(", "$vocabulary": {)";
    bool first = true;
    for (const std::string_view name : names) {
        out += first ? "" : ", ";
        out += R"("https://json-schema.org/draft/2020-12/vocab/)";
        out += name;
        out += R"(": true)";
        first = false;
    }
    out += "}}";
    return out;
}

// The arrays of `dependencies` are of the validation vocabulary and its schemas of the applicator
// one, as the keywords they load as.
void dependencies_follow_the_vocabularies() {
    js::registry registry;
    constexpr std::array<std::string_view, 1> validation{"validation"};
    constexpr std::array<std::string_view, 1> applicator{"applicator"};
    (void)registry.add("urn:core", *js::parse(meta("urn:core", {})));
    (void)registry.add("urn:validation", *js::parse(meta("urn:validation", validation)));
    (void)registry.add("urn:applicator", *js::parse(meta("urn:applicator", applicator)));
    const js::compile_options options{.registry = &registry};
    const auto of = [&](std::string_view uri, std::string_view dependencies) {
        std::string schema = R"({"$schema": ")";
        schema += uri;
        schema += R"(", "dependencies": )";
        schema += dependencies;
        schema += '}';
        return keywords(schema, options);
    };
    const std::string_view both = R"({"a": ["b"], "c": {}})";
    BOOST_TEST_EQ(of("urn:core", both), "90:dependencies");
    BOOST_TEST_EQ(of("urn:core", "{}"), "90:dependencies");
    BOOST_TEST_EQ(of("urn:validation", both), "59:dependencies");
    BOOST_TEST_EQ(of("urn:applicator", both), "17:dependencies");
    BOOST_TEST_EQ(of("urn:validation", R"({"c": {}})"), "90:dependencies");
    BOOST_TEST_EQ(of("urn:applicator", R"({"a": ["b"]})"), "90:dependencies");
}

void unknown_keywords_follow_the_option() {
    using u = js::unknown_keywords;
    const std::string_view schema = R"({"foo": 1, "x-foo": 2})";
    BOOST_TEST_EQ(keywords(schema), "90:foo 90:x-foo");
    BOOST_TEST_EQ(keywords(schema, {.unknown = u::annotate}), "90:foo 90:x-foo");
    BOOST_TEST_EQ(keywords(schema, {.unknown = u::ignore}), "91:foo 91:x-foo");
    BOOST_TEST_EQ(loading(schema, {.unknown = u::reject}), "unknown /foo foo");
    BOOST_TEST_EQ(keywords(R"({"x-foo": 1, "type": "null"})", {.unknown = u::reject}),
                  "90:x-foo 40:type");
    BOOST_TEST_EQ(loading(R"({"not": {"a/b": 1}})", {.unknown = u::reject}),
                  "unknown /not/a~1b a/b");
    BOOST_TEST_EQ(loading(R"({"x": 1, "X-a": 1})", {.unknown = u::reject}), "unknown /x x");
    // Data and extensions hold no keyword to refuse.
    BOOST_TEST_EQ(
        compiling(R"({"const": {"foo": 1}, "x-foo": {"foo": 1}})", {.unknown = u::reject}), "ok");
}

// The option is about the documents the schema is made of, its official meta-schema among them
// when a reference reaches it, not about the custom meta-schema that checks them.
void a_meta_schema_may_hold_unknown_keywords() {
    js::registry registry;
    (void)registry.add("urn:m", *js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "foo": 1, "required": ["title"]
    })"));
    const js::compile_options options{
        .registry = &registry,
        .unknown = js::unknown_keywords::reject,
    };
    BOOST_TEST_EQ(compiling(R"({"$schema": "urn:m", "title": "t"})", options), "ok");
    BOOST_TEST_EQ(compiling(R"({"$ref": "urn:m"})", options), "unknown urn:m#/foo foo");
    BOOST_TEST_EQ(compiling(R"({"$ref": "https://json-schema.org/draft/2020-12/schema"})", options),
                  "ok");
}

// What an unknown keyword becomes in each dialect, with each option.
void unknown_kinds_by_dialect() {
    using u = js::unknown_keywords;
    using d = js::dialect;
    using kind = std::optional<k>;
    const auto of = [](u option, d dialect, std::string_view name) {
        return js::detail::kind_of_unknown(option, dialect, name);
    };
    for (const d dialect : {d::draft4, d::draft6, d::draft7}) {
        BOOST_TEST(of(u::dialect_default, dialect, "foo") == kind(k::ignored));
        BOOST_TEST(of(u::dialect_default, dialect, "x-foo") == kind(k::ignored));
        BOOST_TEST(of(u::reject, dialect, "x-foo") == kind(k::ignored));
    }
    for (const d dialect : {d::draft2019_09, d::draft2020_12}) {
        BOOST_TEST(of(u::dialect_default, dialect, "foo") == kind(k::unknown));
        BOOST_TEST(of(u::reject, dialect, "x-foo") == kind(k::unknown));
    }
    BOOST_TEST(of(u::dialect_default, d::openapi3_0, "foo") == std::nullopt);
    BOOST_TEST(of(u::dialect_default, d::openapi3_0, "x-foo") == kind(k::unknown));
    BOOST_TEST(of(u::reject, d::openapi3_0, "x-foo") == kind(k::unknown));
    for (const d dialect : {d::draft4, d::draft2020_12, d::openapi3_0}) {
        BOOST_TEST(of(u::annotate, dialect, "foo") == kind(k::unknown));
        BOOST_TEST(of(u::ignore, dialect, "x-foo") == kind(k::ignored));
        BOOST_TEST(of(u::reject, dialect, "foo") == std::nullopt);
    }
}

}  // namespace

int main() {
    definitions_are_defs();
    dependencies_are_split();
    dependencies_hold_schemas();
    dependencies_one_after_another();
    dependencies_of_the_wrong_shape();
    errors_name_the_keyword_written();
    both_names_are_refused();
    without_compatibility();
    dependencies_follow_the_vocabularies();
    unknown_keywords_follow_the_option();
    a_meta_schema_may_hold_unknown_keywords();
    unknown_kinds_by_dialect();
    return boost::report_errors();
}
