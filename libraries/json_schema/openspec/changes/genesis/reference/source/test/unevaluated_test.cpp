// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// unevaluatedProperties and unevaluatedItems: what counts as evaluated, what a failed branch
// takes back with it, and that a run with records and one without agree.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

// The verdict of `is_valid`, checked against the one of `validate` with every error.
bool valid(std::string_view schema, std::string_view instance) {
    const auto compiled = validator.compile(boost::json::parse(schema));
    if (!BOOST_TEST(compiled.has_value())) {
        return false;
    }
    const boost::json::value v = boost::json::parse(instance);
    const bool flag = compiled->is_valid(v);
    const auto outcome = compiled->validate(v, {.what = js::collect::everything});
    BOOST_TEST_EQ(outcome->valid(), flag);
    return flag;
}

// The errors of `validate`: each one's kind name, instance location and names or count.
std::string errors_of(std::string_view schema, std::string_view instance) {
    const auto compiled = validator.compile(boost::json::parse(schema));
    const boost::json::value v = boost::json::parse(instance);
    const auto outcome = compiled->validate(v, {.what = js::collect::everything});
    std::string out;
    for (const js::error& e : outcome->errors()) {
        if (e.kind() != js::error_kind::unevaluated_properties &&
            e.kind() != js::error_kind::unevaluated_items) {
            continue;
        }
        out += e.instance_location();
        out += ' ';
        const auto& details = e.details().value;
        if (const auto* names = std::get_if<std::span<const std::string_view>>(&details)) {
            for (const std::string_view name : *names) {
                out += name;
                out += ',';
            }
        } else if (const auto* count = std::get_if<std::uint64_t>(&details)) {
            out += std::to_string(*count);
        }
        out += ';';
    }
    return out;
}

// The annotations of the two keywords: each one's instance location and value.
std::string annotations_of(std::string_view schema, std::string_view instance) {
    const auto compiled = validator.compile(boost::json::parse(schema));
    const boost::json::value v = boost::json::parse(instance);
    const auto outcome = compiled->validate(v, {.what = js::collect::errors_and_annotations});
    std::string out;
    for (const js::annotation& a : outcome->annotations()) {
        if (a.keyword() != "unevaluatedProperties" && a.keyword() != "unevaluatedItems") {
            continue;
        }
        out += a.instance_location();
        out += ' ';
        out += boost::json::serialize(a.value());
        out += ';';
    }
    return out;
}

void properties() {
    const std::string_view s = R"({
        "properties": {"a": true},
        "anyOf": [{"properties": {"b": true}}, {"properties": {"c": true}}],
        "unevaluatedProperties": false
    })";
    BOOST_TEST(valid(s, R"({"a": 1, "b": 2, "c": 3})"));  // anyOf is exhaustive here
    BOOST_TEST(!valid(s, R"({"a": 1, "d": 4})"));
    const std::string_view failed_branch = R"({
        "anyOf": [{"properties": {"b": true}, "required": ["x"]}, true],
        "unevaluatedProperties": false
    })";
    BOOST_TEST(!valid(failed_branch, R"({"b": 1})"));  // the failed branch's marks are rewound
}

void items() {
    const std::string_view s =
        R"({"prefixItems": [true], "contains": {"type": "string"}, "unevaluatedItems": false})";
    BOOST_TEST(valid(s, R"([1, "a", "b"])"));
    BOOST_TEST(!valid(s, R"([1, "a", 2])"));
    BOOST_TEST(valid(
        R"({"$ref": "#/$defs/x", "$defs": {"x": {"items": true}}, "unevaluatedItems": false})",
        "[1, 2]"));
}

boost::json::value alternating_items(std::size_t size) {
    boost::json::value v = boost::json::array();
    auto& items = v.get_array();
    items.reserve(size);
    for (std::size_t i = 0; i < size; ++i) {
        items.emplace_back(static_cast<int>(i % 2));
    }
    return v;
}

// The one `contains` annotation of `outcome` lists the odd indexes of an array of `size` items.
void check_odd_matches(const js::outcome& outcome, std::size_t size) {
    std::size_t seen = 0;
    for (const js::annotation& annotation : outcome.annotations()) {
        if (annotation.keyword() != "contains") {
            continue;
        }
        ++seen;
        const auto* matches = annotation.value().if_array();
        if (!BOOST_TEST(matches != nullptr)) {
            continue;
        }
        BOOST_TEST_EQ(matches->size(), size / 2);
        for (std::size_t i = 0; i < matches->size(); ++i) {
            BOOST_TEST((*matches)[i] == boost::json::value(static_cast<std::int64_t>((2 * i) + 1)));
        }
    }
    BOOST_TEST_EQ(seen, 1U);
}

void contains_marks_fit_small_arrays() {
    const auto schema = validator.compile(
        boost::json::parse(R"({"contains": {"const": 1}, "unevaluatedItems": {"const": 0}})"));
    if (!BOOST_TEST(schema.has_value())) {
        return;
    }
    for (const std::size_t size : {40U, 64U, 65U}) {
        const boost::json::value v = alternating_items(size);
        webcpp::test::counting_resource memory;
        BOOST_TEST(schema->is_valid(v, {}, std::pmr::polymorphic_allocator<std::byte>(&memory)));
        BOOST_TEST_EQ(memory.allocations == 0, size <= 64);
        BOOST_TEST_EQ(memory.live, 0U);

        const auto options = js::validate_options{.what = js::collect::errors_and_annotations};
        const auto outcome = schema->validate(v, options);
        if (BOOST_TEST(outcome.has_value()) && BOOST_TEST(outcome->valid())) {
            check_odd_matches(*outcome, size);
        }
        boost::json::value wrong = v;
        wrong.get_array()[4] = 2;
        BOOST_TEST(!schema->is_valid(wrong));
        const auto refused = schema->validate(wrong, options);
        if (BOOST_TEST(refused.has_value())) {
            BOOST_TEST(!refused->valid());
            BOOST_TEST(std::ranges::any_of(refused->errors(), [](const js::error& e) {
                return e.kind() == js::error_kind::const_value && e.instance_location() == "/4";
            }));
        }
    }
}

void failed_branches_discard_contains_marks() {
    constexpr std::string_view schema = R"({
        "anyOf": [
            {"allOf": [{"contains": {"const": 1}}, false]},
            {"contains": {"const": 0}}
        ],
        "unevaluatedItems": false
    })";
    BOOST_TEST(valid(schema, "[0, 0]"));
    BOOST_TEST(!valid(schema, "[0, 1]"));
    BOOST_TEST_EQ(errors_of(schema, "[0, 1]"), " 1;");
}

// `outcome` has an error of `unevaluatedItems`, and each says that `expected` items were left.
void check_unevaluated_count(const js::outcome& outcome, std::size_t expected) {
    bool found = false;
    for (const js::error& e : outcome.errors()) {
        if (e.kind() != js::error_kind::unevaluated_items) {
            continue;
        }
        found = true;
        const auto* count = std::get_if<std::uint64_t>(&e.details().value);
        if (BOOST_TEST(count != nullptr)) {
            BOOST_TEST_EQ(*count, expected);
        }
    }
    BOOST_TEST(found);
}

void failed_contains_keeps_prior_marks() {
    const auto schema = validator.compile(boost::json::parse(R"({
        "prefixItems": [true],
        "contains": {"const": 1},
        "maxContains": 0,
        "unevaluatedItems": false
    })"));
    if (!BOOST_TEST(schema.has_value())) {
        return;
    }
    for (const std::size_t size : {40U, 65U}) {
        const boost::json::value v = alternating_items(size);
        BOOST_TEST(!schema->is_valid(v));
        const auto outcome = schema->validate(v);
        if (BOOST_TEST(outcome.has_value())) {
            BOOST_TEST(!outcome->valid());
            check_unevaluated_count(*outcome, size - 1);
        }
    }
}

// `not` evaluates nothing, whatever its verdict.
void not_takes_back_what_it_evaluated() {
    const std::string_view twice = R"({
        "not": {"not": {"properties": {"a": true}}},
        "unevaluatedProperties": false
    })";
    BOOST_TEST(!valid(twice, R"({"a": 1})"));
    BOOST_TEST(valid(twice, "{}"));
}

// The condition counts when it holds; the branch it chooses counts.
void if_then_and_else() {
    const std::string_view conditional = R"({
        "if": {"properties": {"a": {"const": 1}}, "required": ["a"]},
        "then": {"properties": {"b": true}},
        "else": {"properties": {"c": true}},
        "unevaluatedProperties": false
    })";
    BOOST_TEST(valid(conditional, R"({"a": 1, "b": 2})"));
    BOOST_TEST(!valid(conditional, R"({"a": 1, "c": 2})"));
    BOOST_TEST(valid(conditional, R"({"c": 2})"));
    BOOST_TEST(!valid(conditional, R"({"a": 2, "c": 2})"));  // the failed condition's a is gone
}

// A nested unevaluated keyword evaluates every member it was applied to.
void nested_unevaluated() {
    const std::string_view nested = R"({
        "allOf": [{"unevaluatedProperties": true}],
        "unevaluatedProperties": false
    })";
    BOOST_TEST(valid(nested, R"({"a": 1, "b": 2})"));
    const std::string_view items_nested = R"({
        "allOf": [{"unevaluatedItems": {"type": "number"}}],
        "unevaluatedItems": false
    })";
    BOOST_TEST(valid(items_nested, "[1, 2]"));
    BOOST_TEST(!valid(items_nested, R"([1, "a"])"));
}

// What a parent's keywords evaluate does not count in a subschema's scope, nor what a member's do
// in its parent's.
void the_scope_is_the_node_and_its_object() {
    const std::string_view parent = R"({
        "properties": {"a": true},
        "allOf": [{"unevaluatedProperties": false}]
    })";
    BOOST_TEST(!valid(parent, R"({"a": 1})"));
    const std::string_view member = R"({
        "properties": {"x": {"properties": {"a": true}}},
        "unevaluatedProperties": false
    })";
    BOOST_TEST(valid(member, R"({"x": {"a": 1}})"));
    BOOST_TEST(!valid(member, R"({"x": {"a": 1}, "a": 2})"));
    const std::string_view inner = R"({
        "properties": {"x": {"unevaluatedProperties": false}},
        "additionalProperties": true
    })";
    BOOST_TEST(!valid(inner, R"({"x": {"a": 1}, "a": 2})"));
    // what a member's own scope evaluated, its first member, is not the parent's first member
    const std::string_view both = R"({
        "properties": {"x": {"properties": {"a": true}, "unevaluatedProperties": false}},
        "unevaluatedProperties": false
    })";
    BOOST_TEST(!valid(both, R"({"a": 2, "x": {"a": 1}})"));
}

// `patternProperties` and `additionalProperties` count, by the names they were applied to.
void patterns_and_additional() {
    const std::string_view patterns = R"({
        "allOf": [{"patternProperties": {"^x": true}}],
        "unevaluatedProperties": false
    })";
    BOOST_TEST(valid(patterns, R"({"x1": 1, "x2": 2})"));
    BOOST_TEST(!valid(patterns, R"({"x1": 1, "y": 2})"));
    BOOST_TEST(
        valid(R"({"allOf": [{"additionalProperties": true}], "unevaluatedProperties": false})",
              R"({"a": 1})"));
}

// A `$dynamicRef` counts what its target evaluates.
void through_a_dynamic_reference() {
    const std::string_view dynamic = R"({
        "$id": "https://example.com/root",
        "$ref": "https://example.com/base",
        "$defs": {
            "extension": {"$dynamicAnchor": "hook", "properties": {"extra": true}},
            "base": {
                "$id": "https://example.com/base",
                "properties": {"base": true},
                "allOf": [{"$dynamicRef": "#hook"}],
                "unevaluatedProperties": false,
                "$defs": {"default": {"$dynamicAnchor": "hook"}}
            }
        }
    })";
    BOOST_TEST(valid(dynamic, R"({"base": 1, "extra": 2})"));
    BOOST_TEST(!valid(dynamic, R"({"base": 1, "other": 2})"));
}

void what_an_error_names() {
    const std::string_view s = R"({"properties": {"a": true}, "unevaluatedProperties": false})";
    BOOST_TEST_EQ(errors_of(s, R"({"a": 1, "b": 2, "c": 3})"), " b,c,;");
    // what `not` evaluated counts for nothing, also once the node failed for it, and also when its
    // subschema's block marks, being reached in the scope too
    const std::string_view negated = R"({
        "not": {"$ref": "#/$defs/x"},
        "anyOf": [{"$ref": "#/$defs/x", "required": ["z"]}, true],
        "unevaluatedProperties": false,
        "$defs": {"x": {"properties": {"a": true}}}
    })";
    BOOST_TEST_EQ(errors_of(negated, R"({"a": 1})"), " a,;");
    BOOST_TEST_EQ(errors_of(R"({"prefixItems": [true], "unevaluatedItems": false})", "[1, 2, 3]"),
                  " 2;");
}

void what_they_annotate() {
    const std::string_view s = R"({"properties": {"a": true}, "unevaluatedProperties": true})";
    BOOST_TEST_EQ(annotations_of(s, R"({"a": 1, "b": 2})"), R"( ["b"];)");
    BOOST_TEST_EQ(annotations_of(R"({"prefixItems": [true], "unevaluatedItems": true})", "[1, 2]"),
                  " true;");
    BOOST_TEST_EQ(annotations_of(R"({"prefixItems": [true], "unevaluatedItems": true})", "[1]"),
                  "");
}

// A deep instance and many members: the marks follow the objects, and nothing is quadratic.
void many_members() {
    std::string instance = "{";
    for (int i = 0; i < 2000; ++i) {
        if (i != 0) {
            instance += ',';
        }
        instance += "\"m";
        instance += std::to_string(i);
        instance += "\": 1";
    }
    instance += '}';
    BOOST_TEST(
        valid(R"({"patternProperties": {"^m": true}, "unevaluatedProperties": false})", instance));
    BOOST_TEST(!valid(R"({"patternProperties": {"^m1": true}, "unevaluatedProperties": false})",
                      instance));
}

// The marks of a member or an item go as its frame ends, so is_valid over many of them, each in a
// scope, fits the inline scratch even when there are many items.
void marks_do_not_pile_up() {
    std::string instance = "[";
    for (int i = 0; i < 1000; ++i) {
        instance += i == 0 ? "" : ",";
        instance += R"({"a": 1})";
    }
    instance += ']';
    const std::string_view each =
        R"({"items": {"properties": {"a": true}, "unevaluatedProperties": false}})";
    const auto compiled = validator.compile(boost::json::parse(each));
    const boost::json::value v = boost::json::parse(instance);
    webcpp::test::counting_resource counted;
    BOOST_TEST(compiled->is_valid(v, {}, std::pmr::polymorphic_allocator<std::byte>(&counted)));
    BOOST_TEST_EQ(counted.allocations, 0U);
}

}  // namespace

int main() {
    properties();
    items();
    contains_marks_fit_small_arrays();
    failed_branches_discard_contains_marks();
    failed_contains_keeps_prior_marks();
    not_takes_back_what_it_evaluated();
    if_then_and_else();
    nested_unevaluated();
    the_scope_is_the_node_and_its_object();
    patterns_and_additional();
    through_a_dynamic_reference();
    what_an_error_names();
    what_they_annotate();
    many_members();
    marks_do_not_pile_up();
    return boost::report_errors();
}
