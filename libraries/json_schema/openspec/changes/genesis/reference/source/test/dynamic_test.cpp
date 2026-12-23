// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// $dynamicRef: a plain reference, or a lookup in the dynamic scope, the resources a validation is
// in, the outermost first.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <memory_resource>
#include <string_view>
#include <variant>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

void a_dynamic_reference_finds_the_outermost_anchor() {
    // dynamicRef.json, "A $dynamicRef resolves to the first $dynamicAnchor still in scope"
    const auto s = validator.compile(boost::json::parse(R"({
        "$id": "https://test.json-schema.org/typical-dynamic-resolution/root",
        "$ref": "list",
        "$defs": {
            "foo": {"$dynamicAnchor": "items", "type": "string"},
            "list": {
                "$id": "list",
                "type": "array",
                "items": {"$dynamicRef": "#items"},
                "$defs": {"items": {"$comment": "default", "$dynamicAnchor": "items"}}
            }
        }
    })"));
    if (!BOOST_TEST(s.has_value())) {
        return;
    }
    BOOST_TEST(s->is_valid(boost::json::parse(R"(["foo", "bar"])")));
    BOOST_TEST(!s->is_valid(boost::json::parse(R"(["foo", 42])")));
}

void without_a_bookend_it_is_a_plain_jump() {
    const auto s = validator.compile(
        boost::json::parse(R"({"$defs": {"a": {"type": "integer"}}, "$dynamicRef": "#/$defs/a"})"));
    BOOST_TEST(s->is_valid(boost::json::parse("1")));
    BOOST_TEST(!s->is_valid(boost::json::parse("\"x\"")));
}

js::schema compile(std::string_view schema, const js::compile_options& options = {}) {
    const auto compiled = validator.compile(*js::parse(schema), options);
    if (!BOOST_TEST(compiled.has_value())) {
        std::cerr << compiled.error().where << ' ' << compiled.error().what << '\n';
        std::abort();
    }
    return *compiled;
}

// is_valid's verdict, which validate's must be.
bool valid(const js::schema& s, std::string_view instance) {
    const auto parsed = js::parse(instance);
    const bool verdict = s.is_valid(parsed->value);
    BOOST_TEST_EQ(s.validate(parsed->value)->valid(), verdict);
    return verdict;
}

void an_outer_anchor_shadows_a_cycle() {
    auto schema = boost::json::parse(R"({
        "$ref": "urn:generic",
        "$defs": {
            "override": {"$dynamicAnchor": "x", "type": "integer"},
            "generic": {"$id": "urn:generic", "$dynamicAnchor": "x", "$dynamicRef": "#x"}
        }
    })");
    const auto s = validator.compile(schema);
    if (BOOST_TEST(s.has_value())) {
        BOOST_TEST(valid(*s, "42"));
        BOOST_TEST(!valid(*s, R"("hello")"));
    }
    boost::json::object& definitions = schema.at("$defs").as_object();
    boost::json::object& overriding = definitions.at("override").as_object();
    overriding.erase("$dynamicAnchor");
    const auto cycle = validator.compile(schema);
    if (BOOST_TEST(cycle.has_error())) {
        BOOST_TEST(cycle.error().code == js::errc::reference_cycle);
    }
}

void a_cycle_reached_on_a_child_is_refused() {
    const auto s = validator.compile(boost::json::parse(R"({
        "items": {"$ref": "urn:generic"},
        "$defs": {
            "override": {"type": "integer"},
            "generic": {"$id": "urn:generic", "$dynamicAnchor": "x", "$dynamicRef": "#x"}
        }
    })"));
    if (BOOST_TEST(s.has_error())) {
        BOOST_TEST(s.error().code == js::errc::reference_cycle);
        BOOST_TEST_EQ(std::string_view(s.error().where), "urn:generic#/$dynamicRef");
        BOOST_TEST_EQ(std::string_view(s.error().what), "urn:generic#/$dynamicRef");
    }
}

void a_dynamic_cycle_can_descend_into_an_item() {
    const auto s = validator.compile(boost::json::parse(R"({
        "$ref": "urn:generic",
        "$defs": {
            "override": {"$dynamicAnchor": "x", "type": ["array", "integer"],
                         "items": {"$ref": "urn:generic"}},
            "generic": {"$id": "urn:generic", "$dynamicAnchor": "x", "$dynamicRef": "#x"}
        }
    })"));
    if (BOOST_TEST(s.has_value())) {
        BOOST_TEST(valid(*s, "[1,[2,[3]]]"));
        BOOST_TEST(!valid(*s, R"([1,["hello"]])"));
    }
}

void a_binding_from_a_sibling_cannot_hide_a_cycle() {
    const auto s = validator.compile(boost::json::parse(R"({
        "allOf": [{"$ref": "urn:outer"}, {"$ref": "urn:generic"}],
        "$defs": {
            "outer": {"$id": "urn:outer", "$ref": "urn:generic",
                      "$defs": {"override": {"$dynamicAnchor": "x", "type": "integer"}}},
            "generic": {"$id": "urn:generic", "$dynamicAnchor": "x", "$dynamicRef": "#x"}
        }
    })"));
    if (BOOST_TEST(s.has_error())) {
        BOOST_TEST(s.error().code == js::errc::reference_cycle);
        BOOST_TEST_EQ(std::string_view(s.error().where), "urn:generic#/$dynamicRef");
    }
}

void the_scope_recheck_bounds_the_actual_chain() {
    const auto schema = boost::json::parse(R"({
        "$ref": "urn:generic",
        "$defs": {
            "override": {"$dynamicAnchor": "x", "$ref": "#/$defs/end"},
            "generic": {"$id": "urn:generic", "$dynamicAnchor": "x", "$dynamicRef": "#x"},
            "end": {"type": "integer"}
        }
    })");
    const auto exact = validator.compile(schema, {.max_schema_depth = 3});
    if (BOOST_TEST(exact.has_value())) {
        BOOST_TEST(valid(*exact, "1"));
        BOOST_TEST(!valid(*exact, "null"));
    }
    const auto too_long = validator.compile(schema, {.max_schema_depth = 2});
    if (BOOST_TEST(too_long.has_error())) {
        BOOST_TEST(too_long.error().code == js::errc::schema_too_deep);
        BOOST_TEST_EQ(std::string_view(too_long.error().where), "/$ref");
    }
    const auto limited = validator.compile(schema, {.max_schema_analysis_steps = 1});
    if (BOOST_TEST(limited.has_error())) {
        BOOST_TEST(limited.error().code == js::errc::schema_analysis_limit);
        BOOST_TEST_EQ(std::string_view(limited.error().where), "options");
        BOOST_TEST_EQ(std::string_view(limited.error().what), "max_schema_analysis_steps");
    }
    BOOST_TEST(
        validator.compile(boost::json::value(true), {.max_schema_analysis_steps = 0}).has_value());
}

// What makes a reference a lookup is the name of a $dynamicAnchor where it first resolves.
void what_is_a_lookup() {
    const auto document = validator.load(*js::parse(R"({
        "$defs": {
            "d": {"$dynamicAnchor": "d"},
            "p": {"$anchor": "p"}
        },
        "allOf": [
            {"$dynamicRef": "#d"},
            {"$dynamicRef": "#%64"},
            {"$dynamicRef": "#p"},
            {"$dynamicRef": "#/$defs/d"},
            {"$dynamicRef": "#"}
        ]
    })"));
    if (!BOOST_TEST(document.has_value())) {
        return;
    }
    BOOST_TEST(document->check().has_value());
    const auto* all = document->find(document->root(), js::ir::keyword_kind::all_of);
    const auto nodes = document->nodes(std::get<js::ir::subschema_list>(all->data).nodes);
    const std::array<std::string_view, 5> names{"d", "d", "p", "", ""};
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& r = std::get<js::ir::dynamic_reference>(document->keywords(nodes[i])[0].data);
        BOOST_TEST_EQ(r.bookended, i < 2);
        BOOST_TEST_EQ(document->string(r.anchor), names[i]);
        BOOST_TEST(r.form == js::ir::dynamic_form::dynamic);
    }
}

// Both references of one schema apply, each to its own target.
void both_references_in_one_schema() {
    const auto s = compile(R"({
        "$defs": {"a": {"minimum": 1}, "b": {"$dynamicAnchor": "b", "maximum": 2}},
        "$ref": "#/$defs/a",
        "allOf": [{"$ref": "#/$defs/a", "$dynamicRef": "#b"}]
    })");
    BOOST_TEST(valid(s, "1"));
    BOOST_TEST(!valid(s, "0"));
    BOOST_TEST(!valid(s, "3"));
}

// A resource is in the scope while a schema of it is being applied: entered by a reference to any
// place in it, and left whatever the verdict, so the next sibling never sees it.
void a_resource_left_is_out_of_the_scope() {
    const auto s = compile(R"({
        "$id": "http://a/root",
        "anyOf": [
            {"$ref": "wide#/$defs/start"},
            {"$ref": "generic"}
        ],
        "$defs": {
            "wide": {"$id": "wide", "$defs": {
                "start": {"allOf": [{"type": "array"}, {"$ref": "generic"}]},
                "t": {"$dynamicAnchor": "t", "type": "array"}
            }},
            "generic": {"$id": "generic", "$dynamicRef": "#t", "$defs": {
                "t": {"$dynamicAnchor": "t", "type": "integer"}
            }}
        }
    })");
    BOOST_TEST(valid(s, "[]"));  // in wide, t is an array
    BOOST_TEST(valid(s, "1"));   // out of it, after it failed, t is generic's own
    BOOST_TEST(!valid(s, R"("x")"));
}

// The outermost holds, a resource entered again inside itself neither hides it nor ends it.
void the_outermost_resource_holds() {
    const auto s = compile(R"({
        "$id": "http://a/outer",
        "$defs": {
            "t": {"$dynamicAnchor": "t", "required": ["outer"]},
            "inner": {"$id": "inner",
                "$defs": {"t": {"$dynamicAnchor": "t", "required": ["inner"]}},
                "properties": {"back": {"$ref": "outer#/$defs/pass"}},
                "allOf": [{"$dynamicRef": "#t"}]
            },
            "pass": {"properties": {"again": {"$ref": "inner"}}}
        },
        "properties": {"x": {"$ref": "inner"}},
        "$ref": "inner"
    })");
    BOOST_TEST(valid(s, R"({"outer": 1})"));
    BOOST_TEST(!valid(s, R"({"inner": 1})"));
    BOOST_TEST(valid(s, R"({"outer": 1, "back": {"again": {"outer": 1}}, "x": {"outer": 1}})"));
    BOOST_TEST(!valid(s, R"({"outer": 1, "back": {"again": {"inner": 1}}})"));
    BOOST_TEST(!valid(s, R"({"outer": 1, "back": {"again": {"outer": 1}}, "x": {"inner": 1}})"));
}

// A resource in the scope without the anchor looked up, though with another, is passed over; and
// an anchor of a resource the validation is not in is never found.
void a_resource_without_the_anchor_is_passed_over() {
    const auto s = compile(R"({
        "$id": "http://a/root", "$dynamicAnchor": "other", "$ref": "generic",
        "$defs": {
            "away": {"$id": "away", "$dynamicAnchor": "t", "type": "null"},
            "generic": {"$id": "generic", "$dynamicRef": "#t", "items": {"$dynamicRef": "root#other"},
                        "$defs": {"t": {"$dynamicAnchor": "t", "type": ["integer", "array"]}}}
        }
    })");
    BOOST_TEST(valid(s, "1"));
    BOOST_TEST(!valid(s, "null"));
    BOOST_TEST(valid(s, "[1]"));
    BOOST_TEST(!valid(s, "[null]"));
}

// An error's path goes through $dynamicRef, and its absolute location is the target's.
void locations() {
    const auto s = compile(R"({
        "$id": "http://a/root", "$ref": "list",
        "$defs": {
            "i": {"$dynamicAnchor": "i", "type": "string"},
            "list": {"$id": "list", "items": {"$dynamicRef": "#i"},
                     "$defs": {"i": {"$dynamicAnchor": "i"}}}
        }
    })");
    const boost::json::value instance = boost::json::parse("[1]");  // the outcome refers to it
    const auto outcome = s.validate(instance);
    if (!BOOST_TEST_GE(outcome->errors().size(), 2U)) {
        return;
    }
    BOOST_TEST_EQ(outcome->errors()[0].keyword_location(), "/$ref/items/$dynamicRef/type");
    BOOST_TEST_EQ(outcome->errors()[0].absolute_keyword_location(), "http://a/root#/$defs/i/type");
    BOOST_TEST(outcome->errors()[1].kind() == js::error_kind::reference);
    BOOST_TEST_EQ(outcome->errors()[1].absolute_keyword_location(),
                  "http://a/list#/items/$dynamicRef");
}

// An anchor inside an unknown keyword is in no scope.
void a_hidden_anchor_is_in_no_scope() {
    const auto s = compile(R"({
        "$id": "http://a/root",
        "x": {"$dynamicAnchor": "t", "type": "null"},
        "allOf": [{"$ref": "generic"}],
        "anyOf": [true, {"$ref": "#/x"}],
        "$defs": {"generic": {"$id": "generic", "$dynamicRef": "#t",
                              "$defs": {"t": {"$dynamicAnchor": "t", "type": "integer"}}}}
    })");
    BOOST_TEST(valid(s, "1"));
    BOOST_TEST(!valid(s, "null"));
}

// The 2020-12 meta-schema, whose vocabularies each apply the whole of it through its scope.
void the_meta_schema() {
    const auto s = compile(R"({"$ref": "https://json-schema.org/draft/2020-12/schema"})");
    BOOST_TEST(valid(s, R"({"properties": {"a": {"items": {"type": "integer"}}}})"));
    BOOST_TEST(!valid(s, R"({"properties": {"a": {"items": {"type": "integr"}}}})"));
    BOOST_TEST(!valid(s, R"({"$defs": {"a": {"not": {"minLength": -1}}}})"));
    // Out of the meta-schema, a vocabulary applies itself alone.
    const auto alone =
        compile(R"({"$ref": "https://json-schema.org/draft/2020-12/meta/applicator"})");
    BOOST_TEST(valid(alone, R"({"not": {"minLength": -1}})"));
    BOOST_TEST(!valid(alone, R"({"not": {"not": 1}})"));
}

// The scope starts in an inline buffer: is_valid allocates nothing for a shallow instance.
void a_lookup_allocates_nothing() {
    const auto s = compile(R"({"$ref": "https://json-schema.org/draft/2020-12/schema"})");
    webcpp::test::counting_resource counted;
    const boost::json::value instance = boost::json::parse(R"({"not": {"type": "null"}})");
    BOOST_TEST(s.is_valid(instance, js::validate_options(),
                          std::pmr::polymorphic_allocator<std::byte>(&counted)));
    BOOST_TEST_EQ(counted.allocations, 0U);
}

}  // namespace

int main() {
    a_dynamic_reference_finds_the_outermost_anchor();
    without_a_bookend_it_is_a_plain_jump();
    an_outer_anchor_shadows_a_cycle();
    a_cycle_reached_on_a_child_is_refused();
    a_dynamic_cycle_can_descend_into_an_item();
    a_binding_from_a_sibling_cannot_hide_a_cycle();
    the_scope_recheck_bounds_the_actual_chain();
    what_is_a_lookup();
    both_references_in_one_schema();
    a_resource_left_is_out_of_the_scope();
    the_outermost_resource_holds();
    a_resource_without_the_anchor_is_passed_over();
    locations();
    a_hidden_anchor_is_in_no_scope();
    the_meta_schema();
    a_lookup_allocates_nothing();
    return boost::report_errors();
}
