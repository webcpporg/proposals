// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The two plans of a schema, by their text: the one validate runs, whose optimizations change
// nothing it records, and the one is_valid runs, which explain() gives.

#include "counting_resource.hpp"

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/parse_options.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <memory_resource>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;
using js::detail::plan_list;

namespace {

const js::validator_for<js::draft2020_12> validator;

/** The schema that `text` holds, nested deeper than Boost.JSON reads by default. */
boost::json::value parsed(std::string_view text) {
    boost::json::parse_options options;
    options.max_depth = 256;
    return boost::json::parse(text, {}, options);
}

/** The text of one of the plans of `schema`. */
std::string plan(std::string_view schema, bool optimize, plan_list which = plan_list::flag) {
    const auto document = validator.load(parsed(schema));
    const auto compiled = js::detail::compile_plan(*document, {}, js::compile_options(), optimize);
    std::pmr::monotonic_buffer_resource scratch;
    return std::string(js::detail::explain(*document, *compiled, which, scratch));
}

/** `schema`, compiled with or without the optimizations. */
js::schema compiled(std::string_view schema, bool optimize) {
    auto document = validator.load(parsed(schema));
    auto code = js::detail::compile_plan(*document, {}, js::compile_options(), optimize);
    return js::detail::schema_access::make<js::default_traits>(
        std::make_shared<const js::detail::compiled_schema<js::default_traits>>(
            js::detail::compiled_schema<js::default_traits>{
                .document = std::move(*document),
                .code = std::move(*code),
            }));
}

/**
 Checks that `schema` says of `instance` what it says without the optimizations, `valid`: is_valid,
 and all that validate records.
*/
void agrees(std::string_view schema, std::string_view instance, bool valid) {
    const js::schema plain = compiled(schema, false);
    const js::schema optimized = compiled(schema, true);
    const boost::json::value v = boost::json::parse(instance);
    bool same = BOOST_TEST_EQ(plain.is_valid(v), valid);
    same = BOOST_TEST_EQ(optimized.is_valid(v), valid) && same;
    const js::validate_options everything{.what = js::collect::everything};
    const auto expected = plain.validate(v, everything)->to_json(js::output_format::verbose);
    const auto found = optimized.validate(v, everything)->to_json(js::output_format::verbose);
    same = BOOST_TEST_EQ(boost::json::serialize(*found), boost::json::serialize(*expected)) && same;
    if (!same) {
        std::cerr << "  " << schema << " on " << instance << '\n';
    }
}

/** Whether `text` has an instruction named `op`. */
bool has(std::string_view text, std::string_view op) {
    return text.find(" " + std::string(op) + " ") != std::string_view::npos;
}

// ---- the text

void the_text() {
    BOOST_TEST_EQ(plan(R"({"type": "string", "maxLength": 3})", false),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type string ; urn:webcpp:root#/type\n"
                  "  1 type_guard string 1 ; urn:webcpp:root#/maxLength\n"
                  "  2 assert_length max 3 ; urn:webcpp:root#/maxLength\n"
                  "  3 ret\n");
}

// The text of a compiled schema is that of the plan is_valid runs, in the allocator given.
void a_schema_explains_the_plan_is_valid_runs() {
    constexpr std::string_view text = R"({"type": "string", "maxLength": 3})";
    const auto schema = validator.compile(boost::json::parse(text));
    if (!BOOST_TEST(schema.has_value())) {
        return;
    }
    BOOST_TEST_EQ(std::string(schema->explain()), plan(text, true));
    webcpp::test::counting_resource memory(std::pmr::get_default_resource());
    const std::pmr::string explained = schema->explain(js::schema::allocator_type(&memory));
    BOOST_TEST(explained.get_allocator().resource() == &memory);
    BOOST_TEST_GT(memory.live, 0U);
}

// Without optimizations the plans are one.
void unoptimized_plans_are_one() {
    constexpr std::string_view text =
        R"({"allOf": [true, {"minimum": 1}], "type": "integer",
            "enum": [1, 2, 3, 4, 5, 6, 7, 8, 9]})";
    BOOST_TEST_EQ(plan(text, false), plan(text, false, plan_list::record));
    BOOST_TEST(!has(plan(text, false), "assert_enum_hash"));
}

// What no optimization changes is in the pool once, for both plans.
void an_unchanged_block_is_shared() {
    const auto instructions = [](std::string_view schema, bool optimize) {
        const auto document = validator.load(parsed(schema));
        return js::detail::compile_plan(*document, {}, js::compile_options(), optimize)
            ->code.size();
    };
    constexpr std::string_view same = R"({"type": "integer", "properties": {"a": {"minimum": 1}}})";
    BOOST_TEST_EQ(instructions(same, true), instructions(same, false));
    constexpr std::string_view changed = R"({"type": "object", "minProperties": 1})";
    BOOST_TEST_GT(instructions(changed, true), instructions(changed, false));
}

// A list of none begins where the next one does, which is followed all the same.
void an_empty_list_hides_no_other() {
    constexpr std::string_view text = R"({
        "dependentSchemas": {}, "prefixItems": [{"type": "integer"}],
        "properties": {"a": {"type": "integer"}}
    })";
    BOOST_TEST_NE(plan(text, true).find("block 1 urn:webcpp:root#/prefixItems/0"),
                  std::string::npos);
    agrees(text, R"(["a"])", false);
    agrees(text, R"({"a": 1})", true);
    agrees(text, R"({"a": "x"})", false);
}

// ---- a large enum

constexpr std::string_view nine = R"({"enum": [1, 2, 3, 4, 5, 6, 7, 8, 9]})";

void a_large_enum_is_hashed_in_both_plans() {
    BOOST_TEST_EQ(plan(nine, true, plan_list::record),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_enum_hash 9 ; urn:webcpp:root#/enum\n"
                  "  1 ret\n");
    BOOST_TEST_EQ(plan(nine, true), plan(nine, true, plan_list::record));
    BOOST_TEST(has(plan(R"({"enum": [1, 2, 3, 4, 5, 6, 7, 8]})", true), "assert_enum"));
    agrees(nine, "9.0", true);
    agrees(nine, "10", false);
    agrees(nine, "\"9\"", false);
    const auto s = validator.compile(boost::json::parse(nine));
    const auto outcome = s->validate(boost::json::value(10));
    BOOST_TEST_EQ(outcome->errors().size(), 1U);
    BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::enum_value);
}

// Values of every kind, some of them twice, against each of them and what is close to them.
void a_hashed_enum_holds_what_it_lists() {
    constexpr std::string_view mixed = R"({"enum": [
        null, true, 0, 1.5, "", "a", "ab", [], [1, 2], {}, {"a": 1, "b": [2]}, 1e60, 0.0, "a"
    ]})";
    BOOST_TEST(has(plan(mixed, true), "assert_enum_hash"));
    for (const std::string_view in : {
             std::string_view("null"),
             std::string_view("true"),
             std::string_view("-0.0"),
             std::string_view("15e-1"),
             std::string_view(R"("")"),
             std::string_view(R"("ab")"),
             std::string_view("[]"),
             std::string_view("[1.0, 2]"),
             std::string_view("{}"),
             std::string_view(R"({"b": [2.0], "a": 1})"),
             std::string_view("1e60"),
         }) {
        agrees(mixed, in, true);
    }
    for (const std::string_view out : {
             std::string_view("false"),
             std::string_view("1"),
             std::string_view(R"("b")"),
             std::string_view(R"("abc")"),
             std::string_view("[2, 1]"),
             std::string_view("[1, 2, 3]"),
             std::string_view(R"({"a": 1})"),
             std::string_view(R"({"a": [2], "b": 1})"),
             std::string_view(R"({"a": 1, "b": [2], "c": 3})"),
             std::string_view("1e61"),
         }) {
        agrees(mixed, out, false);
    }
}

// Two numbers whose hashes begin alike: the table finds the slot, and equality decides.
void two_values_of_one_hash() {
    std::pmr::monotonic_buffer_resource scratch;
    const auto low = [&](int i) {
        return static_cast<std::uint32_t>(js::detail::hash(boost::json::value(i), scratch)->bits);
    };
    BOOST_TEST_EQ(low(32165), low(119699));
    constexpr std::string_view text = R"({"enum": [1, 2, 3, 4, 5, 6, 7, 8, 32165]})";
    agrees(text, "32165", true);
    agrees(text, "119699", false);
    constexpr std::string_view both = R"({"enum": [1, 2, 3, 4, 5, 6, 7, 32165, 119699]})";
    agrees(both, "32165", true);
    agrees(both, "119699", true);
}

// Many values: each is found, and what lies between them is not.
void a_table_of_a_thousand_values() {
    std::string schema = R"({"enum": [)";
    for (int i = 0; i < 1000; ++i) {
        schema += (i == 0 ? "" : ", ") + std::to_string(2 * i);
    }
    schema += "]}";
    const js::schema s = compiled(schema, true);
    int found = 0;
    for (int i = 0; i < 2000; ++i) {
        found += s.is_valid(boost::json::value(i)) == (i % 2 == 0) ? 1 : 0;
    }
    BOOST_TEST_EQ(found, 2000);
}

// Reading a value to hash it stops once it is larger than every value of the enum, as comparing
// it did: the scratch a deep one would take is never asked for.
void a_value_larger_than_every_one_is_not_read() {
    const js::schema s = compiled(nine, true);
    boost::json::array wide(100000, boost::json::value(boost::json::array(1)));
    webcpp::test::counting_resource memory(std::pmr::get_default_resource());
    BOOST_TEST(!s.is_valid(boost::json::value(std::move(wide)), js::validate_options(),
                           js::schema::allocator_type(&memory)));
    BOOST_TEST_EQ(memory.allocations, 0U);
}

// ---- the plan of is_valid alone

void a_type_and_its_guard_are_one_check() {
    constexpr std::string_view text = R"({"type": "string", "maxLength": 3})";
    BOOST_TEST_EQ(plan(text, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type_and_guard string 1 ; urn:webcpp:root#/type\n"
                  "  1 assert_length max 3 ; urn:webcpp:root#/maxLength\n"
                  "  2 ret\n");
    BOOST_TEST_EQ(plan(text, true, plan_list::record), plan(text, false));
    agrees(text, R"("abc")", true);
    agrees(text, R"("abcd")", false);
    agrees(text, "1", false);
}

// Of several types, the guarded keywords are skipped for the others; one guard serves every
// keyword of its type.
void several_types_and_keywords() {
    constexpr std::string_view text =
        R"({"type": ["null", "string"], "maxLength": 3, "minLength": 2, "minimum": 1})";
    BOOST_TEST_EQ(plan(text, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type null|string ; urn:webcpp:root#/type\n"
                  "  1 type_guard number 1 ; urn:webcpp:root#/minimum\n"
                  "  2 assert_minimum 1 ; urn:webcpp:root#/minimum\n"
                  "  3 type_guard string 2 ; urn:webcpp:root#/maxLength\n"
                  "  4 assert_length max 3 ; urn:webcpp:root#/maxLength\n"
                  "  5 assert_length min 2 ; urn:webcpp:root#/minLength\n"
                  "  6 ret\n");
    agrees(text, "null", true);
    agrees(text, R"("abc")", true);
    agrees(text, R"("a")", false);
    agrees(text, "3", false);
    constexpr std::string_view fused =
        R"({"type": ["null", "string"], "maxLength": 3, "minLength": 2})";
    BOOST_TEST_EQ(plan(fused, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type_and_guard null|string string 2 ; urn:webcpp:root#/type\n"
                  "  1 assert_length max 3 ; urn:webcpp:root#/maxLength\n"
                  "  2 assert_length min 2 ; urn:webcpp:root#/minLength\n"
                  "  3 ret\n");
    agrees(fused, "null", true);
    agrees(fused, R"("abc")", true);
    agrees(fused, R"("a")", false);
    agrees(fused, "3", false);
}

// An integer is guarded as a number, and draft 4's rule for one stays with the check.
void an_integer_is_a_number() {
    constexpr std::string_view text = R"({"type": "integer", "minimum": 1})";
    BOOST_TEST(has(plan(text, true), "assert_type_and_guard integer 1"));
    agrees(text, "1", true);
    agrees(text, "2.0", true);
    agrees(text, "1.5", false);
    agrees(text, "0", false);
    agrees(text, "[]", false);
}

/** `levels` nodes, each the only member of the allOf of the one before: `levels` + 2 instructions
 when all are taken in, a bound of each, their guard and the end. */
std::string chain(int levels) {
    std::string text = R"({"minimum": 1})";
    for (int i = 1; i < levels; ++i) {
        text.insert(0, R"({"minimum": 1, "allOf": [)");
        text += "]}";
    }
    return text;
}

void true_and_false_are_folded() {
    constexpr std::string_view all = R"({"allOf": [true, {"minimum": 1}]})";
    BOOST_TEST_EQ(plan(all, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard number 1 ; urn:webcpp:root#/allOf/1/minimum\n"
                  "  1 assert_minimum 1 ; urn:webcpp:root#/allOf/1/minimum\n"
                  "  2 ret\n");
    BOOST_TEST(has(plan(all, true, plan_list::record), "all_of"));
    agrees(all, "1", true);
    agrees(all, "0", false);
    // of two that each keep their frame, the one that is `true` is left out
    BOOST_TEST(has(plan(R"({"allOf": [)" + chain(63) + ", true, " + chain(63) + "]}", true),
                   "all_of 1 3"));
    constexpr std::string_view nothing = R"({"not": false, "minimum": 1})";
    BOOST_TEST(!has(plan(nothing, true), "not"));
    BOOST_TEST(has(plan(R"({"not": true})", true), "not"));
    agrees(R"({"not": true})", "1", false);
    agrees(nothing, "1", true);
    agrees(nothing, "0", false);
    constexpr std::string_view any = R"({"anyOf": [{"type": "string"}, true], "minimum": 1})";
    BOOST_TEST(!has(plan(any, true), "any_of"));
    agrees(any, "1", true);
    agrees(any, "0", false);
    constexpr std::string_view one = R"({"oneOf": [{"type": "string"}, true]})";
    BOOST_TEST(has(plan(one, true), "one_of"));  // true is one of the two
    agrees(one, "1", true);
    agrees(one, R"("a")", false);
}

// What only annotates is true, and what holds nothing but true is true again, at any depth.
void what_folds_folds_again() {
    constexpr std::string_view text = R"({
        "title": "T", "allOf": [{"allOf": [{"description": "D"}, {"anyOf": [{}, false]}]}]
    })";
    BOOST_TEST_EQ(plan(text, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 ret\n");
    agrees(text, "1", true);
}

// In the scope of an unevaluated keyword an anyOf runs every alternative for what it evaluates,
// though one is true.
void an_alternative_that_evaluates_is_kept() {
    constexpr std::string_view text = R"({
        "anyOf": [true, {"properties": {"a": {"type": "integer"}}}], "unevaluatedProperties": false
    })";
    BOOST_TEST(has(plan(text, true), "any_of"));
    agrees(text, R"({"a": 1})", true);
    agrees(text, R"({"a": "x"})", false);
    agrees(text, R"({"b": 1})", false);
}

// The keywords of an allOf's only member are the node's own, but where it reads what its own
// keywords evaluated, or enters a resource the dynamic scope keeps.
void what_an_only_member_reads_stays_its_own() {
    constexpr std::string_view reads = R"({
        "properties": {"a": true},
        "allOf": [{"properties": {"b": true}, "anyOf": [{"properties": {"c": true}}, true],
                   "unevaluatedProperties": false}]
    })";
    BOOST_TEST(has(plan(reads, true), "all_of"));
    agrees(reads, R"({"b": 1})", true);
    agrees(reads, R"({"a": 1})", false);
    constexpr std::string_view enters = R"({
        "$id": "urn:outer", "allOf": [{
            "$id": "urn:inner", "$dynamicRef": "#t",
            "$defs": {"t": {"$dynamicAnchor": "t", "type": "string"}}
        }]
    })";
    BOOST_TEST(has(plan(enters, true), "all_of"));
    agrees(enters, R"("a")", true);
    agrees(enters, "1", false);
    // of the node's own resource it enters none
    constexpr std::string_view stays = R"({
        "$dynamicAnchor": "t", "properties": {"a": {"$dynamicRef": "#t"}},
        "allOf": [{"type": "object"}]
    })";
    BOOST_TEST(!has(plan(stays, true), "all_of"));
    agrees(stays, R"({"a": {}})", true);
    agrees(stays, R"({"a": {"a": 1}})", false);
}

// Of at most 64 instructions, so that a chain of allOf does not cost a plan of the square of it.
void a_long_only_member_keeps_its_frame() {
    BOOST_TEST(!has(plan(chain(63), true), "all_of"));
    BOOST_TEST(has(plan(chain(64), true), "all_of"));
    agrees(chain(64), "1", true);
    agrees(chain(64), "0", false);
}

void the_cheapest_check_is_first() {
    constexpr std::string_view text = R"({
        "pattern": "^a", "minLength": 2, "const": "ab", "type": "string"
    })";
    BOOST_TEST_EQ(plan(text, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type string ; urn:webcpp:root#/type\n"
                  "  1 assert_const ; urn:webcpp:root#/const\n"
                  "  2 type_guard string 2 ; urn:webcpp:root#/minLength\n"
                  "  3 assert_length min 2 ; urn:webcpp:root#/minLength\n"
                  "  4 assert_pattern \"^a\" ; urn:webcpp:root#/pattern\n"
                  "  5 ret\n");
    agrees(text, R"("ab")", true);
    agrees(text, R"("ac")", false);
}

// What an unevaluated keyword reads is left by the loops before it, which keep their order.
void an_unevaluated_keyword_stays_the_last() {
    constexpr std::string_view text = R"({
        "contains": {"type": "string"}, "minItems": 1, "unevaluatedItems": {"type": "integer"}
    })";
    const std::string p = plan(text, true);
    BOOST_TEST_LT(p.find("assert_item_count"), p.find("loop_contains"));
    BOOST_TEST_LT(p.find("loop_contains"), p.find("loop_unevaluated_items"));
    agrees(text, R"(["a", 1])", true);
    agrees(text, R"(["a", null])", false);
    agrees(text, "[]", false);
}

void required_names_are_checked_in_the_loop() {
    constexpr std::string_view text = R"({
        "required": ["b", "a"], "properties": {"a": {"type": "integer"}, "b": true, "c": true}
    })";
    BOOST_TEST_EQ(plan(text, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/properties\n"
                  "  1 loop_properties names 3 patterns 0 additional none required 2"
                  " ; urn:webcpp:root#/properties\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/properties/a\n"
                  "  0 assert_type integer ; urn:webcpp:root#/properties/a/type\n"
                  "  1 ret\n"
                  "block 2 urn:webcpp:root#/properties/b\n"
                  "  0 ret\n"
                  "block 3 urn:webcpp:root#/properties/c\n"
                  "  0 ret\n");
    agrees(text, R"({"a": 1, "b": 2})", true);
    agrees(text, R"({"c": 1, "b": 2, "a": 3})", true);
    agrees(text, R"({"a": 1, "c": 2})", false);
    agrees(text, R"({"a": "x", "b": 2})", false);
    agrees(text, "{}", false);
    agrees(text, "[]", true);
}

// The names `properties` does not list are still asked for.
void the_other_required_names_stay() {
    constexpr std::string_view text = R"({"properties": {"a": true}, "required": ["a", "x", "y"]})";
    const std::string p = plan(text, true);
    BOOST_TEST(has(p, R"(assert_required "x","y")"));
    BOOST_TEST_LT(p.find("assert_required"), p.find("loop_properties"));
    BOOST_TEST(has(p, "additional none required 1"));
    agrees(text, R"({"a": 1, "x": 2, "y": 3})", true);
    agrees(text, R"({"x": 2, "y": 3})", false);
    agrees(text, R"({"a": 1, "x": 2})", false);
}

// Where failing is a way for the instance to be valid, a missing name is found before any member
// is looked at, however deep below the applicator the object is.
void the_required_names_of_an_alternative_come_first() {
    const std::string object = R"({"properties": {"k": true}, "required": ["k"]})";
    for (const std::string& text : {
             R"({"oneOf": [)" + object + "]}",
             R"({"anyOf": [)" + object + "]}",
             R"({"not": )" + object + "}",
             R"({"if": )" + object + R"(, "else": {"minProperties": 1}})",
             R"({"contains": )" + object + "}",
             R"({"anyOf": [{"items": )" + object + "}]}",
         }) {
        const std::string p = plan(text, true);
        if (!BOOST_TEST_LT(p.find("assert_required"), p.find("loop_properties"))) {
            std::cerr << text << '\n' << p;
        }
    }
    for (const std::string& text : {
             R"({"items": )" + object + "}",
             R"({"dependentSchemas": {"a": )" + object + "}}",
             R"({"if": {"maximum": 1}, "then": )" + object + "}",
             R"({"allOf": [)" + object + R"(, {"items": {"minimum": 1}}]})",
         }) {
        BOOST_TEST(!has(plan(text, true), "assert_required"));
    }
    constexpr std::string_view kinds = R"({"oneOf": [
        {"required": ["a"], "properties": {"a": {"type": "integer"}, "c": {"items": true}}},
        {"required": ["b"], "properties": {"b": {"type": "integer"}, "c": {"items": true}}}
    ]})";
    agrees(kinds, R"({"a": 1, "c": [1]})", true);
    agrees(kinds, R"({"c": [1], "b": 1})", true);
    agrees(kinds, R"({"a": 1, "b": 1})", false);
    agrees(kinds, R"({"c": [1]})", false);
}

// The names of a member of allOf and the node's own meet in one block, whose loop asks for the
// node's: a name asked for twice is one, and the loop of the member asks for what it did.
void the_required_names_of_a_member_taken_in() {
    constexpr std::string_view twice = R"({
        "properties": {"a": true}, "required": ["a"], "allOf": [{"required": ["a"]}]
    })";
    BOOST_TEST(has(plan(twice, true), "additional none required 1"));
    BOOST_TEST(!has(plan(twice, true), "assert_required"));
    agrees(twice, R"({"a": 1})", true);
    agrees(twice, R"({"b": 1})", false);
    constexpr std::string_view both = R"({
        "required": ["b"], "allOf": [{"properties": {"a": true, "b": true}, "required": ["a"]}]
    })";
    BOOST_TEST(has(plan(both, true), R"(assert_required "b")"));
    BOOST_TEST(has(plan(both, true), "additional none required 1"));
    agrees(both, R"({"a": 1, "b": 1})", true);
    agrees(both, R"({"b": 1})", false);
    agrees(both, R"({"a": 1})", false);
}

// What many nodes refer to is not copied for each, or a small schema would make a huge plan.
void what_many_nodes_share_is_not_copied() {
    constexpr int count = 200;
    std::string names = R"("n0")";
    std::string nodes = R"({"$ref": "#/$defs/t", "properties": {"n0": true}})";
    const std::string node = ", " + nodes;
    for (int i = 1; i < count; ++i) {
        names += R"(, "n)" + std::to_string(i) + '"';
        nodes += node;
    }
    const std::string text =
        R"({"$defs": {"t": {"required": [)" + names + R"(]}}, "prefixItems": [)" + nodes + "]}";
    const auto operands = [&](bool optimize) {
        const auto document = validator.load(parsed(text));
        return js::detail::compile_plan(*document, {}, js::compile_options(), optimize)
            ->operands.size();
    };
    BOOST_TEST_LT(operands(true), 3 * operands(false));
    agrees(text, R"([{"n0": 1}])", false);
    agrees(text, "[1]", true);
}

// More names than a word has bits, beside the names of another object.
void many_required_names() {
    std::string names;
    std::string schemas;
    std::string members;
    for (int i = 0; i < 40; ++i) {
        const std::string name = (i == 0 ? R"("n)" : R"(, "n)") + std::to_string(100 + i) + '"';
        names += name;
        schemas += name + ": true";
        members += name + ": 1";
    }
    const std::string object =
        R"({"properties": {)" + schemas + R"(}, "required": [)" + names + "]}";
    const std::string text = R"({"required": ["in"], "properties": {"in": )" + object + "}}";
    BOOST_TEST(has(plan(text, true), "additional none required 40"));
    agrees(text, R"({"in": {)" + members + "}}", true);
    for (const std::string_view lost : {"n100", "n131", "n132", "n139"}) {
        std::string without = members;
        without.replace(without.find(lost), lost.size(), "x");
        agrees(text, R"({"in": {)" + without + "}}", false);
    }
}

// A loop per object: each counts what it found again.
void the_required_names_of_each_object() {
    constexpr std::string_view text = R"({"items": {
        "required": ["a"], "properties": {"a": {"required": ["b"], "properties": {"b": true}}}
    }})";
    agrees(text, R"([{"a": {"b": 1}}, {"a": {"b": 1}}])", true);
    agrees(text, R"([{"a": {"b": 1}}, {"b": 1}])", false);
    agrees(text, R"([{"a": {}}, {"a": {"b": 1}}])", false);
}

// A block that only the plan of validate reaches is no part of the text.
void what_nothing_reaches_is_not_written() {
    constexpr std::string_view text = R"({"allOf": [true, {"minimum": 1}]})";
    BOOST_TEST(plan(text, true).find("block 1") == std::string::npos);
    BOOST_TEST(plan(text, true, plan_list::record).find("block 1") != std::string::npos);
}

// No optimization of this section reaches the plan that validate runs.
void the_plan_of_validate_is_as_lowered() {
    constexpr std::string_view text = R"({
        "type": "object", "required": ["a"], "not": false, "title": "T",
        "properties": {"a": {"pattern": "^a", "minLength": 2, "type": "string"}},
        "allOf": [true, {"minProperties": 1}]
    })";
    BOOST_TEST_EQ(plan(text, true, plan_list::record), plan(text, false));
    BOOST_TEST_NE(plan(text, true), plan(text, false));
    agrees(text, R"({"a": "ab"})", true);
    agrees(text, R"({"a": "a"})", false);
}

// ---- references, and what an unevaluated keyword reads

void a_small_target_is_taken_in() {
    constexpr std::string_view text =
        R"({"$defs": {"i": {"type": "integer"}}, "properties": {"a": {"$ref": "#/$defs/i"}}})";
    BOOST_TEST_EQ(plan(text, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/properties\n"
                  "  1 loop_properties names 1 patterns 0 additional none"
                  " ; urn:webcpp:root#/properties\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/properties/a\n"
                  "  0 assert_type integer ; urn:webcpp:root#/$defs/i/type\n"
                  "  1 ret\n");
    agrees(text, R"({"a": 1})", true);
    agrees(text, R"({"a": "x"})", false);
    // the plan of validate keeps the jump: a unit, a verdict and an error are the target's own
    BOOST_TEST(has(plan(text, true, plan_list::record), "jump"));
    const auto s = validator.compile(boost::json::parse(text));
    const auto outcome = s->validate(boost::json::parse(R"({"a": "x"})"));
    BOOST_TEST_EQ(std::string(outcome->errors()[0].keyword_location()), "/properties/a/$ref/type");
}

// Of at most 8 instructions, whatever its keywords' subschemas hold.
void a_long_target_is_jumped_to() {
    constexpr std::string_view eight = R"({
        "$defs": {"t": {"type": "array", "minItems": 1, "maxItems": 2, "uniqueItems": true,
                        "items": {"maximum": 1}, "contains": {"maximum": 1}}},
        "not": {"$ref": "#/$defs/t"}
    })";
    constexpr std::string_view nine = R"({
        "$defs": {"t": {"type": "array", "minItems": 1, "maxItems": 2, "uniqueItems": true,
                        "items": {"maximum": 1}, "contains": {"maximum": 1}, "enum": [[1], [0]]}},
        "not": {"$ref": "#/$defs/t"}
    })";
    BOOST_TEST(!has(plan(eight, true), "jump"));
    BOOST_TEST(has(plan(nine, true), "jump"));
    for (const std::string_view text : {eight, nine}) {
        agrees(text, "[1]", false);
        agrees(text, "[2]", true);
    }
}

// Each jump gives place once to what its target holds then, so a tree takes itself in.
void a_target_that_reaches_itself() {
    constexpr std::string_view text = R"({"type": ["array", "null"], "items": {"$ref": "#"}})";
    BOOST_TEST(!has(plan(text, true), "jump"));
    agrees(text, "[[], [null, [[]]]]", true);
    agrees(text, "[[], [null, [[1]]]]", false);
}

void a_target_that_reads_or_enters_keeps_its_frame() {
    constexpr std::string_view reads = R"({
        "$defs": {"t": {"properties": {"b": true}, "anyOf": [{"properties": {"c": true}}, true],
                        "unevaluatedProperties": false}},
        "properties": {"a": true}, "$ref": "#/$defs/t"
    })";
    BOOST_TEST(has(plan(reads, true), "jump"));
    agrees(reads, R"({"b": 1})", true);
    agrees(reads, R"({"a": 1, "b": 1})", false);
    constexpr std::string_view enters = R"({
        "$id": "urn:outer", "$ref": "urn:list",
        "$defs": {
            "strings": {"$dynamicAnchor": "item", "type": "string"},
            "list": {"$id": "urn:list", "items": {"$dynamicRef": "#item"},
                     "$defs": {"any": {"$dynamicAnchor": "item"}}}
        }
    })";
    BOOST_TEST(has(plan(enters, true), "jump"));
    agrees(enters, R"(["a"])", true);
    agrees(enters, "[1]", false);
}

// ---- several members of an allOf, and the property loops of one object

/** How many instructions named `op` `text` has. */
std::size_t count(std::string_view text, std::string_view op) {
    const std::string word = " " + std::string(op) + " ";
    std::size_t found = 0;
    for (std::size_t at = text.find(word); at != std::string_view::npos;
         at = text.find(word, at + 1)) {
        ++found;
    }
    return found;
}

// Every member of an allOf gives place to its instructions, when all do and there are few.
void several_members_are_taken_in() {
    constexpr std::string_view text = R"({
        "allOf": [{"minimum": 1}, {"maximum": 3}, {"type": "integer"}]
    })";
    BOOST_TEST_EQ(plan(text, true),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type_and_guard integer 2 ; urn:webcpp:root#/allOf/2/type\n"
                  "  1 assert_minimum 1 ; urn:webcpp:root#/allOf/0/minimum\n"
                  "  2 assert_maximum 3 ; urn:webcpp:root#/allOf/1/maximum\n"
                  "  3 ret\n");
    agrees(text, "2", true);
    agrees(text, "0", false);
    agrees(text, "4", false);
    agrees(text, "1.5", false);
    const std::string few = R"({"allOf": [)" + chain(30) + ", " + chain(30) + "]}";
    const std::string many = R"({"allOf": [)" + chain(31) + ", " + chain(32) + "]}";
    BOOST_TEST(!has(plan(few, true), "all_of"));
    BOOST_TEST(has(plan(many, true), "all_of"));
    agrees(many, "1", true);
    agrees(many, "0", false);
}

/** A base with a discriminator, and one that extends it. */
constexpr std::string_view extended = R"({
    "$defs": {"base": {
        "type": "object", "required": ["kind"],
        "properties": {"kind": {"type": "string"}, "id": {"type": "integer"}}
    }},
    "allOf": [{"$ref": "#/$defs/base"}],
    "required": ["size"],
    "properties": {"kind": {"const": "box"}, "size": {"minimum": 1}, "name": {"type": "string"}}
})";

// One loop looks each member up once, in the names of both; a name of both has the checks of both.
void the_loops_of_a_schema_and_its_base_are_one() {
    const std::string p = plan(extended, true);
    BOOST_TEST_EQ(count(p, "loop_properties"), 1U);
    BOOST_TEST(has(p, "loop_properties names 4 patterns 0 additional none required 2"));
    BOOST_TEST(!has(p, "assert_required"));
    BOOST_TEST_EQ(count(plan(extended, true, plan_list::record), "loop_properties"), 2U);
    agrees(extended, R"({"kind": "box", "size": 2, "id": 1, "name": "n", "other": null})", true);
    agrees(extended, R"({"size": 2, "kind": "box"})", true);
    agrees(extended, R"({"kind": "bag", "size": 2})", false);
    agrees(extended, R"({"kind": 1, "size": 2})", false);
    agrees(extended, R"({"kind": "box", "size": 0})", false);
    agrees(extended, R"({"kind": "box", "size": 2, "id": "x"})", false);
    agrees(extended, R"({"kind": "box", "size": 2, "name": 1})", false);
    agrees(extended, R"({"kind": "box"})", false);
    agrees(extended, R"({"size": 2})", false);
    agrees(extended, "[]", false);
}

// Each loop may ask for names of its own, whichever comes first.
void the_required_names_of_both_loops() {
    constexpr std::string_view text = R"({
        "allOf": [{"properties": {"a": true, "c": true}},
                  {"required": ["b", "c"], "properties": {"b": true, "c": true}}]
    })";
    BOOST_TEST(
        has(plan(text, true), "loop_properties names 3 patterns 0 additional none required 2"));
    agrees(text, R"({"b": 1, "c": 2})", true);
    agrees(text, R"({"a": 1, "c": 2})", false);
    agrees(text, R"({"a": 1, "b": 2})", false);
}

// A loop that marks what it evaluates for one that reads it elsewhere is merged all the same.
void a_loop_that_marks_and_one_that_does_not() {
    constexpr std::string_view text = R"({
        "$defs": {"t": {"properties": {"a": {"type": "integer"}}}},
        "properties": {
            "p": {"properties": {"b": true}, "allOf": [{"$ref": "#/$defs/t"}]},
            "q": {"anyOf": [{"$ref": "#/$defs/t"}, {"type": "object"}],
                  "unevaluatedProperties": false}
        }
    })";
    BOOST_TEST_EQ(count(plan(text, true), "loop_properties"), 3U);  // the root's, p's and t's
    agrees(text, R"({"p": {"a": 1, "b": 2}, "q": {"a": 1}})", true);
    agrees(text, R"({"p": {"a": "x"}})", false);
    agrees(text, R"({"q": {"b": 1}})", false);
}

// The checks of a name of both are in a block of its own, unless one of the two has none.
void a_name_of_both_loops() {
    constexpr std::string_view text = R"({
        "allOf": [{"properties": {"a": {"minimum": 1}, "b": true, "c": {"type": "string"}, "d": {}}},
                  {"properties": {"a": {"maximum": 3}, "b": {"type": "null"}, "c": true, "d": true}}]
    })";
    const std::string p = plan(text, true);
    BOOST_TEST_EQ(count(p, "loop_properties"), 1U);
    BOOST_TEST(p.find("  1 assert_minimum 1 ; urn:webcpp:root#/allOf/0/properties/a/minimum\n"
                      "  2 assert_maximum 3 ; urn:webcpp:root#/allOf/1/properties/a/maximum\n") !=
               std::string::npos);
    agrees(text, R"({"a": 2, "b": null, "c": "x", "d": 1})", true);
    agrees(text, R"({"a": 0})", false);
    agrees(text, R"({"a": 4})", false);
    agrees(text, R"({"b": 1})", false);
    agrees(text, R"({"c": 1})", false);
    BOOST_TEST_NE(p.find("block 11 "), std::string::npos);  // the one added is for `a`
    BOOST_TEST_EQ(p.find("block 12 "), std::string::npos);
    // two long ones are jumped to, one after the other
    const std::string both = R"({"allOf": [{"properties": {"a": )" + chain(20) +
                             R"(}}, {"properties": {"a": )" + chain(21) + "}}]}";
    BOOST_TEST_EQ(count(plan(both, true), "jump"), 2U);
    agrees(both, R"({"a": 1})", true);
    agrees(both, R"({"a": 0})", false);
    // the same one twice is one
    constexpr std::string_view same = R"({
        "$defs": {"t": {"properties": {"a": {"minimum": 1}}}},
        "allOf": [{"$ref": "#/$defs/t"}, {"$ref": "#/$defs/t"}]
    })";
    BOOST_TEST_EQ(count(plan(same, true), "assert_minimum"), 1U);
    agrees(same, R"({"a": 0})", false);
}

// What one loop applies to the members it does not list, a name of the other alone has too.
void what_a_loop_applies_to_the_others() {
    constexpr std::string_view closed = R"({
        "allOf": [{"properties": {"a": {"minimum": 1}, "b": true}, "additionalProperties": false},
                  {"properties": {"a": {"maximum": 3}, "c": true}}]
    })";
    BOOST_TEST(has(plan(closed, true), "loop_properties names 3 patterns 0 additional 5"));
    agrees(closed, R"({"a": 2, "b": 1})", true);
    agrees(closed, R"({"a": 4})", false);
    agrees(closed, R"({"c": 1})", false);
    agrees(closed, R"({"d": 1})", false);
    constexpr std::string_view typed = R"({
        "allOf": [{"properties": {"a": true}, "additionalProperties": {"type": "integer"}},
                  {"properties": {"b": {"minimum": 1}}, "additionalProperties": {"maximum": 3}}]
    })";
    BOOST_TEST_EQ(count(plan(typed, true), "loop_properties"), 1U);
    agrees(typed, R"({"a": 2, "b": 5, "c": 3})", true);
    agrees(typed, R"({"a": 4})", false);
    agrees(typed, R"({"b": 0})", false);
    agrees(typed, R"({"b": 1.5})", false);
    agrees(typed, R"({"c": 4})", false);
    agrees(typed, R"({"c": 1.5})", false);
    agrees(typed, R"({"a": "x"})", true);  // a string has no maximum
}

// Only a run knows which names a pattern finds, so the members no other loop lists stay with
// theirs.
void patterns_of_both_loops() {
    constexpr std::string_view text = R"({
        "allOf": [{"properties": {"a": true}, "patternProperties": {"^x": {"type": "integer"}}},
                  {"patternProperties": {"y$": {"minimum": 1}, "^x": {"maximum": 3}}}]
    })";
    BOOST_TEST(has(plan(text, true), "loop_properties names 1 patterns 3 additional none"));
    agrees(text, R"({"x": 2, "xy": 3, "ay": 7, "z": "s"})", true);
    agrees(text, R"({"x": "s"})", false);
    agrees(text, R"({"x": 4})", false);
    agrees(text, R"({"xy": 0})", false);
    constexpr std::string_view rest = R"({
        "allOf": [{"patternProperties": {"^x": true}, "additionalProperties": false},
                  {"properties": {"xa": {"type": "integer"}, "b": true}}]
    })";
    BOOST_TEST_EQ(count(plan(rest, true), "loop_properties"), 2U);
    agrees(rest, R"({"xa": 1, "xb": "s"})", true);
    agrees(rest, R"({"xa": "s"})", false);
    agrees(rest, R"({"b": 1})", false);
}

// One loop is all an unevaluated keyword reads then, so no mark is left.
void what_a_base_evaluates_needs_no_marks() {
    constexpr std::string_view text = R"({
        "allOf": [{"properties": {"a": {"type": "integer"}}}, {"patternProperties": {"^x": true}}],
        "properties": {"b": true}, "unevaluatedProperties": false
    })";
    const std::string p = plan(text, true);
    BOOST_TEST(has(p, "loop_properties names 2 patterns 1 additional 4"));
    BOOST_TEST(!has(p, "loop_unevaluated_properties"));
    BOOST_TEST(!has(p, "marks"));
    agrees(text, R"({"a": 1, "b": 2, "x1": 3})", true);
    agrees(text, R"({"a": "x"})", false);
    agrees(text, R"({"c": 1})", false);
}

/** `count` schemas in an allOf, each with a property of its own and one they share. */
std::string many_loops(int count) {
    std::string text;
    for (int i = 0; i < count; ++i) {
        text += (i == 0 ? "" : ", ") + (R"({"properties": {"p)" + std::to_string(i)) +
                R"(": {"type": "integer"}, "all": {"minimum": )" + std::to_string(i) + "}}}";
    }
    return R"({"allOf": [)" + text + "]}";
}

// Of at most 8 loops one is made, with at most 8 names that need a block of their own: a few
// references to long lists of names do not make a large plan.
void many_loops_are_not_all_merged() {
    BOOST_TEST_EQ(count(plan(many_loops(8), true), "loop_properties"), 1U);
    BOOST_TEST_EQ(count(plan(many_loops(10), true), "loop_properties"), 3U);
    for (const int loops : {8, 10}) {
        const std::string text = many_loops(loops);
        agrees(text, R"({"p0": 1, "p7": 2, "all": 9})", true);
        agrees(text, R"({"p7": "x"})", false);
        agrees(text, R"({"all": 6})", false);
    }
    const auto shared = [](int names) {
        std::string first;
        std::string second;
        for (int i = 0; i < names; ++i) {
            const std::string name = (i == 0 ? R"("n)" : R"(, "n)") + std::to_string(i) + R"(": )";
            first += name + R"({"minimum": 1})";
            second += name + R"({"maximum": 3})";
        }
        return R"({"allOf": [{"properties": {)" + first + R"(}}, {"properties": {)" + second +
               "}}]}";
    };
    BOOST_TEST_EQ(count(plan(shared(8), true), "loop_properties"), 1U);
    BOOST_TEST_EQ(count(plan(shared(9), true), "loop_properties"), 2U);
    for (const int names : {8, 9}) {
        agrees(shared(names), R"({"n0": 1, "n7": 3})", true);
        agrees(shared(names), R"({"n0": 0})", false);
        agrees(shared(names), R"({"n7": 4})", false);
    }
}

// The alternatives of a oneOf that fail do so by one member, as a rule, which the first loop finds.
void the_loops_of_an_alternative_stay() {
    constexpr std::string_view text = R"({"oneOf": [
        {"properties": {"kind": {"const": "a"}}, "allOf": [{"properties": {"n": {"minimum": 1}}}]},
        {"properties": {"kind": {"const": "b"}}, "allOf": [{"properties": {"n": {"minimum": 5}}}]}
    ]})";
    BOOST_TEST_EQ(count(plan(text, true), "loop_properties"), 4U);
    agrees(text, R"({"n": 1, "kind": "a"})", true);
    agrees(text, R"({"n": 1, "kind": "b"})", false);
}

// What is left of one loop is that loop's own additional or items block.
void an_unevaluated_keyword_of_one_loop() {
    constexpr std::string_view members = R"({
        "allOf": [{"properties": {"a": {"type": "integer"}}, "patternProperties": {"^x": true}}],
        "unevaluatedProperties": {"type": "string"}
    })";
    const std::string p = plan(members, true);
    BOOST_TEST(has(p, "loop_properties names 1 patterns 1 additional 2"));
    BOOST_TEST(!has(p, "loop_unevaluated_properties"));
    BOOST_TEST(!has(p, "marks"));
    BOOST_TEST(has(plan(members, true, plan_list::record), "marks"));
    agrees(members, R"({"a": 1, "x1": 2, "b": "c"})", true);
    agrees(members, R"({"a": "x", "b": "c"})", false);
    agrees(members, R"({"a": 1, "b": 2})", false);
    constexpr std::string_view items = R"({
        "prefixItems": [{"type": "integer"}, true], "unevaluatedItems": {"type": "string"}
    })";
    const std::string q = plan(items, true);
    BOOST_TEST(has(q, "loop_items prefix 2 rest 3"));
    BOOST_TEST(!has(q, "loop_unevaluated_items"));
    BOOST_TEST(!has(q, "marks"));
    agrees(items, R"([1, 2, "a"])", true);
    agrees(items, R"(["a"])", false);
    agrees(items, "[1, 2, 3]", false);
    // what `contains` matches are items, so it evaluates no member
    constexpr std::string_view matches = R"({
        "properties": {"a": true}, "contains": {"type": "string"}, "unevaluatedProperties": false
    })";
    BOOST_TEST(!has(plan(matches, true), "loop_unevaluated_properties"));
    agrees(matches, R"({"a": 1})", true);
    agrees(matches, R"({"b": 1})", false);
}

// The loop of a node taken in has its table copied, but not a long one: a schema that many nodes
// take in would have as many copies of it.
void a_long_table_is_not_copied() {
    const auto patterns = [](int count) {
        std::string text = R"({"patternProperties": {)";
        for (int i = 0; i < count; ++i) {
            text += (i == 0 ? R"("^)" : R"(, "^)") + std::to_string(100 + i) + R"(": true)";
        }
        return text + "}";
    };
    const std::string rest = R"("unevaluatedProperties": false})";
    const std::string few = R"({"allOf": [)" + patterns(31) + "}], " + rest;
    const std::string many = R"({"allOf": [)" + patterns(32) + "}], " + rest;
    const std::string own = patterns(32) + ", " + rest;
    BOOST_TEST(!has(plan(few, true), "loop_unevaluated_properties"));
    BOOST_TEST(has(plan(many, true), "loop_unevaluated_properties"));
    BOOST_TEST(!has(plan(own, true), "loop_unevaluated_properties"));
    for (const std::string_view text :
         {std::string_view(few), std::string_view(many), std::string_view(own)}) {
        agrees(text, R"({"100": 1})", true);
        agrees(text, R"({"a": 1})", false);
    }
}

/** `text`, with `count` alternatives that evaluate nothing in place of its `%`. */
std::string with_alternatives(std::string text, int count) {
    std::string all = R"({"minimum": 0})";
    for (int i = 1; i < count; ++i) {
        all += R"(, {"minimum": )" + std::to_string(i) + "}";
    }
    return text.replace(text.find('%'), 1, all);
}

// Nor are many alternatives of a node taken in, which every node that takes it in would read; those
// of the node itself are, once.
void many_shared_alternatives_are_not_searched() {
    const std::string shared = R"({
        "$defs": {"t": {"anyOf": [%]}}, "$ref": "#/$defs/t",
        "properties": {"a": true}, "unevaluatedProperties": false
    })";
    const std::string own = R"({
        "anyOf": [%], "properties": {"a": true}, "unevaluatedProperties": false
    })";
    BOOST_TEST(!has(plan(with_alternatives(shared, 64), true), "loop_unevaluated_properties"));
    BOOST_TEST(has(plan(with_alternatives(shared, 65), true), "loop_unevaluated_properties"));
    BOOST_TEST(!has(plan(with_alternatives(own, 65), true), "loop_unevaluated_properties"));
    for (const std::string& text : {with_alternatives(shared, 65), with_alternatives(own, 65)}) {
        agrees(text, R"({"a": 1})", true);
        agrees(text, R"({"b": 1})", false);
    }
}

// Nor is a long block read for a loop that marks: it is taken to hold one.
void a_long_block_is_not_searched() {
    const auto beside = [](int levels) {
        return R"({"properties": {"a": true}, "anyOf": [)" + chain(levels) +
               R"(], "unevaluatedProperties": false})";
    };
    BOOST_TEST(!has(plan(beside(62), true), "loop_unevaluated_properties"));
    BOOST_TEST(has(plan(beside(63), true), "loop_unevaluated_properties"));
    agrees(beside(63), R"({"a": 1})", true);
    agrees(beside(63), R"({"b": 1})", false);
}

// After a loop that evaluates every member or item, nothing is left to read.
void nothing_left_unevaluated() {
    constexpr std::string_view members = R"({
        "properties": {"a": true}, "additionalProperties": {"type": "integer"},
        "anyOf": [{"properties": {"b": true}}], "unevaluatedProperties": false
    })";
    BOOST_TEST(!has(plan(members, true), "loop_unevaluated_properties"));
    agrees(members, R"({"a": "x", "b": 1, "c": 2})", true);
    agrees(members, R"({"c": "x"})", false);
    constexpr std::string_view items = R"({
        "items": {"type": "integer"}, "contains": {"const": 1}, "unevaluatedItems": false
    })";
    BOOST_TEST(!has(plan(items, true), "loop_unevaluated_items"));
    agrees(items, "[1, 2]", true);
    agrees(items, "[2]", false);
    agrees(items, R"([1, "a"])", false);
}

// What another node, another loop or a match may have evaluated is known only as it runs.
void what_only_a_run_knows_is_marked() {
    constexpr std::string_view branch = R"({
        "properties": {"a": true}, "anyOf": [{"properties": {"b": {"type": "integer"}}}, true],
        "unevaluatedProperties": false
    })";
    BOOST_TEST(has(plan(branch, true), "loop_unevaluated_properties"));
    agrees(branch, R"({"a": 1, "b": 2})", true);
    agrees(branch, R"({"a": 1, "b": "x"})", false);
    constexpr std::string_view below = R"({
        "properties": {"a": true}, "anyOf": [{"oneOf": [{"properties": {"b": true}}, false]}],
        "unevaluatedProperties": false
    })";
    BOOST_TEST(has(plan(below, true), "loop_unevaluated_properties"));
    agrees(below, R"({"a": 1, "b": 2})", true);
    agrees(below, R"({"a": 1, "c": 2})", false);
    constexpr std::string_view two = R"({
        "allOf": [{"prefixItems": [{"type": "integer"}]}], "prefixItems": [true, true],
        "unevaluatedItems": false
    })";
    BOOST_TEST(has(plan(two, true), "loop_unevaluated_items"));
    agrees(two, R"([1, 2])", true);
    agrees(two, R"([1, 2, 3])", false);
    constexpr std::string_view matches = R"({
        "prefixItems": [true], "contains": {"type": "string"}, "unevaluatedItems": false
    })";
    BOOST_TEST(has(plan(matches, true), "loop_unevaluated_items"));
    agrees(matches, R"([1, "a"])", true);
    agrees(matches, R"([1, "a", 2])", false);
}

// Read from a node around it, a loop with the unevaluated keyword folded in evaluates it all.
void what_is_read_from_around_is_still_marked() {
    constexpr std::string_view members = R"({
        "anyOf": [{"properties": {"a": true}, "unevaluatedProperties": {"type": "integer"}}],
        "unevaluatedProperties": false
    })";
    BOOST_TEST(has(plan(members, true), "loop_properties names 1 patterns 0 additional 4 marks"));
    agrees(members, R"({"a": "x", "b": 1})", true);
    agrees(members, R"({"a": "x", "b": "y"})", false);
    constexpr std::string_view items = R"({
        "anyOf": [{"prefixItems": [true], "unevaluatedItems": {"type": "integer"}}],
        "unevaluatedItems": false
    })";
    BOOST_TEST(has(plan(items, true), "loop_items prefix 1 rest 4 marks"));
    agrees(items, R"(["x", 1])", true);
    agrees(items, R"(["x", "y"])", false);
}

// A failed member of an allOf evaluates nothing, and validate says so of its names.
void what_a_failed_member_leaves_is_reported() {
    constexpr std::string_view text = R"({
        "allOf": [{"properties": {"a": {"type": "string"}}}], "unevaluatedProperties": false
    })";
    agrees(text, R"({"a": 1})", false);
    const js::schema s = compiled(text, true);
    const auto outcome = s.validate(boost::json::parse(R"({"a": 1})"));
    BOOST_TEST(outcome->errors()[outcome->errors().size() - 1].kind() ==
               js::error_kind::unevaluated_properties);
}

}  // namespace

int main() {
    the_text();
    a_schema_explains_the_plan_is_valid_runs();
    unoptimized_plans_are_one();
    an_unchanged_block_is_shared();
    an_empty_list_hides_no_other();
    a_large_enum_is_hashed_in_both_plans();
    a_hashed_enum_holds_what_it_lists();
    two_values_of_one_hash();
    a_table_of_a_thousand_values();
    a_value_larger_than_every_one_is_not_read();
    a_type_and_its_guard_are_one_check();
    several_types_and_keywords();
    an_integer_is_a_number();
    true_and_false_are_folded();
    what_folds_folds_again();
    an_alternative_that_evaluates_is_kept();
    what_an_only_member_reads_stays_its_own();
    a_long_only_member_keeps_its_frame();
    the_cheapest_check_is_first();
    an_unevaluated_keyword_stays_the_last();
    required_names_are_checked_in_the_loop();
    the_other_required_names_stay();
    the_required_names_of_an_alternative_come_first();
    the_required_names_of_a_member_taken_in();
    what_many_nodes_share_is_not_copied();
    many_required_names();
    the_required_names_of_each_object();
    what_nothing_reaches_is_not_written();
    the_plan_of_validate_is_as_lowered();
    a_small_target_is_taken_in();
    a_long_target_is_jumped_to();
    a_target_that_reaches_itself();
    a_target_that_reads_or_enters_keeps_its_frame();
    several_members_are_taken_in();
    the_loops_of_a_schema_and_its_base_are_one();
    the_required_names_of_both_loops();
    a_loop_that_marks_and_one_that_does_not();
    a_name_of_both_loops();
    what_a_loop_applies_to_the_others();
    patterns_of_both_loops();
    what_a_base_evaluates_needs_no_marks();
    many_loops_are_not_all_merged();
    the_loops_of_an_alternative_stay();
    an_unevaluated_keyword_of_one_loop();
    a_long_table_is_not_copied();
    many_shared_alternatives_are_not_searched();
    a_long_block_is_not_searched();
    nothing_left_unevaluated();
    what_only_a_run_knows_is_marked();
    what_is_read_from_around_is_still_marked();
    what_a_failed_member_leaves_is_reported();
    return boost::report_errors();
}
