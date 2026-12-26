// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The check of a schema against its meta-schema, which a compile runs before it reads the schema.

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
    return code == js::errc::schema_too_deep ? "deep" : "other";
}

// What the compile of `schema` says: "compiled", or its code's name, where and what.
std::string answer_of(const boost::json::value& schema, const js::compile_options& options = {}) {
    const auto compiled = validator.compile(schema, options);
    if (compiled) {
        return "compiled";
    }
    const js::diagnostic d = compiled.error();
    return std::string(name_of(d.code)) + " " + std::string(d.where) + " " + std::string(d.what);
}

std::string answer(std::string_view schema, const js::compile_options& options = {}) {
    return answer_of(js::parse(schema)->value, options);
}

void a_schema_is_checked_against_its_meta_schema() {
    const auto bad = validator.compile(boost::json::parse(R"({"properties": {"a": {"type": 3}}})"));
    if (!BOOST_TEST(bad.has_error())) {
        return;
    }
    BOOST_TEST(bad.error().code == js::errc::meta_schema_violation);
    BOOST_TEST_EQ(std::string(bad.error().where), "/properties/a/type");
    BOOST_TEST(!bad.error().what.empty());
    const auto off = validator.compile(boost::json::parse(R"({"properties": {"a": {"type": 3}}})"),
                                       {.validate_schema = false});
    BOOST_TEST(off.error().code == js::errc::invalid_keyword_value);
    BOOST_TEST(validator.load(boost::json::parse(R"({"type": 3})")).error().code ==
               js::errc::invalid_keyword_value);
}

void the_registry_keeps_compiled_meta_schemas() {
    webcpp::test::counting_resource memory;
    js::registry registry{std::pmr::polymorphic_allocator<std::byte>(&memory)};
    const js::compile_options options{.registry = &registry};
    (void)validator.compile(boost::json::parse(R"({"type": "string"})"), options);
    const std::size_t after_first = memory.allocations;
    BOOST_TEST(after_first > 0);
    (void)validator.compile(boost::json::parse(R"({"type": "integer"})"), options);
    BOOST_TEST_EQ(memory.allocations, after_first);  // the cache served the second compile
    // It moves with the registry.
    js::registry moved = std::move(registry);
    BOOST_TEST_EQ(answer(R"({"type": 3})", {.registry = &moved}), "violation /type enum");
    BOOST_TEST_EQ(memory.allocations, after_first);
}

// What the registry keeps is in its own memory: it outlives the one of the compile that made it.
void the_registry_outlives_the_compile() {
    js::registry registry;
    const js::compile_options options{.registry = &registry};
    {
        webcpp::test::counting_resource memory;
        const std::pmr::polymorphic_allocator<std::byte> allocator(&memory);
        BOOST_TEST(validator.compile(boost::json::value(true), options, allocator).has_value());
        BOOST_TEST_EQ(memory.live, 0U);  // the schema is gone, and nothing else stayed
    }
    BOOST_TEST_EQ(answer(R"({"type": 3})", options), "violation /type enum");
}

// The first error of the check, in the order validate gives them, and its keyword.
void the_first_error() {
    BOOST_TEST_EQ(answer(R"({"minLength": -1})"), "violation /minLength minimum");
    BOOST_TEST_EQ(answer(R"({"type": 3})"), "violation /type enum");
    BOOST_TEST_EQ(answer("3"), "violation  type");
    BOOST_TEST_EQ(answer(R"({"$defs": {"a/b": {"pattern": 1}}})"),
                  "violation /$defs/a~1b/pattern type");
    BOOST_TEST_EQ(answer(R"({"properties": {"a": {"maxItems": "x"}}, "required": [1]})"),
                  "violation /properties/a/maxItems type");
    // What an alternative that another made good said is no error.
    BOOST_TEST_EQ(answer(R"({"type": ["string"]})"), "compiled");
    BOOST_TEST_EQ(answer(R"({"type": ["string"], "minLength": -1})"),
                  "violation /minLength minimum");
    BOOST_TEST_EQ(answer(R"({"dependencies": {"a": ["b"], "c": {"not": {}}}, "minItems": -1})"),
                  "violation /minItems minimum");
    BOOST_TEST_EQ(answer("true"), "compiled");
    BOOST_TEST_EQ(answer(R"({"x-unknown": {"type": 3}})"), "compiled");
}

// Where the meta-schema gives several shapes to a keyword, the error is of the one the schema comes
// closest to, the deepest of the shapes' first errors, and not of the first shape.
void the_error_of_the_closest_alternative() {
    const js::validator every;
    const auto said = [&](js::dialect d, std::string_view schema) {
        const auto compiled = every.compile(js::parse(schema)->value, {.default_dialect = d});
        return compiled
                   ? std::string("compiled")
                   : std::string(compiled.error().where) + " " + std::string(compiled.error().what);
    };
    const auto draft7 = [&](std::string_view schema) { return said(js::dialect::draft7, schema); };
    const auto draft4 = [&](std::string_view schema) { return said(js::dialect::draft4, schema); };
    BOOST_TEST_EQ(draft7(R"({"items": [{"type": "string"}, {"type": "strin"}]})"),
                  "/items/1/type enum");
    BOOST_TEST_EQ(draft7(R"({"items": [{"items": [{}, {"items": [{"minLength": -1}]}]}]})"),
                  "/items/0/items/1/items/0/minLength minimum");
    BOOST_TEST_EQ(draft7(R"({"dependencies": {"a": ["b"], "c": {"type": "strin"}}})"),
                  "/dependencies/c/type enum");
    BOOST_TEST_EQ(draft7(R"({"dependencies": {"a": ["b", 1]}})"), "/dependencies/a/1 type");
    BOOST_TEST_EQ(draft4(R"({"additionalProperties": {"type": "strin"}})"),
                  "/additionalProperties/type enum");
    BOOST_TEST_EQ(draft4(R"({"additionalItems": {"minLength": "a"}})"),
                  "/additionalItems/minLength type");
    // no shape is closer: the first
    BOOST_TEST_EQ(draft7(R"({"items": 3})"), "/items type");
    BOOST_TEST_EQ(draft7(R"({"type": "strin"})"), "/type enum");
    // of one shape, and of keywords side by side, the first error, however deep the next
    BOOST_TEST_EQ(draft7(R"({"items": [{"minLength": -1, "items": [{"type": "strin"}]}]})"),
                  "/items/0/minLength minimum");
    BOOST_TEST_EQ(draft7(R"({"minLength": -1, "items": [{"type": "strin"}]})"),
                  "/minLength minimum");
}

// What an operand of `not`, a condition or an item tried says is no error, however deep.
void what_does_not_count_is_not_closer() {
    js::registry registry;
    const auto meta = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": "urn:tried",
        "properties": {"x": {"anyOf": [
            {"type": "string"},
            {
                "not": {"properties": {"a": {"properties": {"b": {"type": "null"}}}}},
                "if": {"properties": {"a": {"properties": {"b": {"type": "null"}}}}},
                "contains": {"type": "null"},
                "anyOf": [{"properties": {"a": {"type": "null"}}}, true],
                "maxProperties": 0
            }
        ]}}
    })");
    BOOST_TEST(registry.add("urn:tried", *meta).has_value());
    BOOST_TEST_EQ(
        answer(R"({"$schema": "urn:tried", "x": {"a": {"b": 1}}})", {.registry = &registry}),
        "violation /x type");
}

// A document a reference reaches is checked as the root is, at its URI; one nothing reaches is not.
void documents_reached() {
    js::registry registry;
    (void)registry.add("http://a/good", *js::parse(R"({"$ref": "bad"})"));
    (void)registry.add("http://a/bad", *js::parse(R"({"items": {"minItems": -1}})"));
    BOOST_TEST_EQ(answer(R"({"type": "string"})", {.registry = &registry}), "compiled");
    BOOST_TEST_EQ(answer(R"({"$ref": "http://a/good"})", {.registry = &registry}),
                  "violation http://a/bad#/items/minItems minimum");
    BOOST_TEST_EQ(
        answer(R"({"$ref": "http://a/bad"})", {.registry = &registry, .validate_schema = false}),
        "shape http://a/bad#/items/minItems minItems");
    const auto resolve =
        [](std::string_view /*uri*/,
           boost::json::storage_ptr storage) -> boost::system::result<boost::json::value> {
        return boost::json::parse(R"({"a b": 1, "required": "a"})", std::move(storage));
    };
    BOOST_TEST_EQ(answer(R"({"$ref": "urn:r"})", {.resolver = resolve}),
                  "violation urn:r#/required type");
    // A bundled meta-schema is taken as it is.
    BOOST_TEST_EQ(answer(R"({"$ref": "https://json-schema.org/draft/2020-12/schema"})"),
                  "compiled");
}

// What the meta-schema does not see, the load still refuses.
void what_the_check_does_not_see() {
    BOOST_TEST_EQ(answer(R"({"x": {"type": 3}, "$ref": "#/x"})"), "shape /x/type type");
    BOOST_TEST_EQ(answer(R"({"$schema": 3})"), "shape /$schema $schema");
    BOOST_TEST_EQ(answer(R"({"not": {"$id": 3}})"), "violation /not/$id type");
}

// Both the verdict and the first error use the parsed numbers.
void a_number_no_double_holds() {
    const auto of = [](std::string_view schema) {
        const auto parsed = js::parse(schema);
        const auto compiled = validator.compile(*parsed);
        return compiled ? std::string("compiled") : std::string(compiled.error().where);
    };
    BOOST_TEST_EQ(of(R"({"multipleOf": 1e-330})"), "compiled");
    BOOST_TEST_EQ(of(R"({"items": {"multipleOf": 1e-330}})"), "compiled");
    BOOST_TEST_EQ(of(R"({"multipleOf": 0})"), "/multipleOf");
    BOOST_TEST_EQ(of(R"({"multipleOf": 1e-330, "minLength": -1})"), "/minLength");
    BOOST_TEST_EQ(answer(R"({"multipleOf": 0})"), "violation /multipleOf exclusiveMinimum");
    constexpr std::string_view bad = R"({"multipleOf": 1e-330, "$recursiveRef": true})";
    const auto refused = validator.compile(*js::parse(bad));
    if (BOOST_TEST(refused.has_error())) {
        BOOST_TEST(refused.error().code == js::errc::meta_schema_violation);
        BOOST_TEST_EQ(std::string_view(refused.error().where), "/$recursiveRef");
    }
    js::registry registry;
    BOOST_TEST(registry.add("urn:bad", *js::parse(bad)).has_value());
    const auto reached =
        validator.compile(*js::parse(R"({"$ref": "urn:bad"})"), {.registry = &registry});
    if (BOOST_TEST(reached.has_error())) {
        BOOST_TEST(reached.error().code == js::errc::meta_schema_violation);
        BOOST_TEST_EQ(std::string_view(reached.error().where), "urn:bad#/$recursiveRef");
    }
}

// One meta-schema is compiled for a compile, however many documents it reads.
void compiled_once_a_compile() {
    js::registry registry;
    (void)registry.add("urn:b", *js::parse(R"({"$ref": "urn:c"})"));
    (void)registry.add("urn:c", *js::parse("{}"));
    const auto allocations = [](const js::compile_options& options, std::string_view schema) {
        webcpp::test::counting_resource memory;
        const auto parsed = js::parse(schema);
        BOOST_TEST(
            validator.compile(*parsed, options, std::pmr::polymorphic_allocator<std::byte>(&memory))
                .has_value());
        return memory.allocations;
    };
    const auto resolve =
        [&](std::string_view uri,
            boost::json::storage_ptr storage) -> boost::system::result<boost::json::value> {
        return boost::json::parse(uri == "urn:b" ? R"({"$ref": "urn:c"})" : "{}",
                                  std::move(storage));
    };
    const std::size_t one = allocations(js::compile_options(), "{}");
    const std::size_t off = allocations({.validate_schema = false}, "{}");
    const std::size_t three = allocations({.resolver = resolve}, R"({"$ref": "urn:b"})");
    BOOST_TEST(one > off);
    BOOST_TEST(three < one + ((one - off) / 2));
}

// The check descends as deep as the load does: a schema is refused for its depth by neither alone.
void depth() {
    const auto nested = [](boost::json::monotonic_resource& storage, std::size_t levels,
                           const boost::json::value& innermost) {
        boost::json::value v(innermost, &storage);
        for (std::size_t i = 0; i < levels; ++i) {
            boost::json::object named(&storage);
            named["a"] = std::move(v);
            boost::json::object outer(&storage);
            outer["properties"] = std::move(named);
            v = std::move(outer);
        }
        return v;
    };
    boost::json::monotonic_resource storage;
    const std::size_t most = js::default_max_schema_depth;
    const boost::json::value names = boost::json::parse(R"({"dependentRequired": {"a": ["b"]}})");
    BOOST_TEST_EQ(answer_of(nested(storage, most, names)), "compiled");
    BOOST_TEST_EQ(answer_of(nested(storage, most + 1, names)).substr(0, 5), "deep ");
    BOOST_TEST_EQ(answer_of(nested(storage, 4 * most, names)).substr(0, 5), "deep ");
    BOOST_TEST_EQ(answer_of(nested(storage, 0, names), {.max_schema_depth = 0}), "compiled");
    // The check goes no deeper than a schema the load reads may hold a value, and says where; a
    // fault it met before is the first.
    BOOST_TEST_EQ(
        answer(R"({"properties": {"a": {"properties": {"b": {}}}}})", {.max_schema_depth = 0}),
        "deep /properties/a/properties/b ");
    BOOST_TEST_EQ(answer(R"({"$id": 3, "properties": {"a": {"properties": {"b": {}}}}})",
                         {.max_schema_depth = 0}),
                  "violation /$id type");
    // A fault at the bottom is one error, not one for each level above it.
    const boost::json::value bad = boost::json::parse(R"({"type": 3})");
    BOOST_TEST_EQ(answer_of(nested(storage, most, bad)).substr(0, 24), "violation /properties/a/");
}

}  // namespace

int main() {
    a_schema_is_checked_against_its_meta_schema();
    the_registry_keeps_compiled_meta_schemas();
    the_registry_outlives_the_compile();
    the_first_error();
    the_error_of_the_closest_alternative();
    what_does_not_count_is_not_closer();
    documents_reached();
    what_the_check_does_not_see();
    a_number_no_double_holds();
    compiled_once_a_compile();
    depth();
    return boost::report_errors();
}
