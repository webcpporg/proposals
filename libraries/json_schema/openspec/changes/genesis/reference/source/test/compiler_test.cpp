// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/json_schema/detail/compiler/compile.hpp>
#include <webcpp/json_schema/detail/compiler/explain.hpp>
#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

// The plan as lowered, before any optimization, whose tests are explain_test.cpp.
std::string plan(std::string_view schema, const js::compile_options& options = {}) {
    const auto document = validator.load(boost::json::parse(schema), options);
    const auto compiled = js::detail::compile_plan(*document, {}, options, false);
    if (!compiled) {
        return std::string(compiled.error().code.message()) + " " +
               std::string(compiled.error().where);
    }
    std::pmr::monotonic_buffer_resource scratch;
    return std::string(
        js::detail::explain(*document, *compiled, js::detail::plan_list::record, scratch));
}

// An opcode's number is fixed: one added takes a number of its own, and none is used again.
void the_numbers_of_the_opcodes() {
    constexpr auto first = std::to_array<std::string_view>({
        "ret",
        "type_guard",
        "fail",
        "assert_type",
        "assert_const",
        "assert_enum",
        "assert_multiple_of",
        "assert_maximum",
        "assert_exclusive_maximum",
        "assert_minimum",
        "assert_exclusive_minimum",
        "assert_length",
        "assert_pattern",
        "assert_item_count",
        "assert_unique",
        "assert_property_count",
        "assert_required",
        "assert_dependent_required",
        "all_of",
        "any_of",
        "one_of",
        "not",
        "if_then_else",
        "loop_properties",
        "loop_property_names",
        "loop_dependent_schemas",
        "loop_items",
        "loop_contains",
        "jump",
        "dynamic_jump",
    });
    constexpr auto later = std::to_array<std::pair<unsigned, std::string_view>>({
        {32, "annotate"},
        {34, "loop_unevaluated_properties"},
        {35, "loop_unevaluated_items"},
        {36, "assert_format"},
        {37, "call_user"},
        {38, "assert_content"},
        {39, "assert_enum_hash"},
        {40, "assert_type_and_guard"},
    });
    std::array<std::string_view, 256> names{};
    names.fill("unknown");
    std::ranges::copy(first, names.begin());
    for (const auto& [number, name] : later) {
        names.at(number) = name;
    }
    for (std::size_t n = 0; n < names.size(); ++n) {
        BOOST_TEST_EQ(js::detail::opcode_name(static_cast<js::detail::opcode>(n)), names.at(n));
    }
}

void assertions_are_guarded_by_type() {
    BOOST_TEST_EQ(plan(R"({"type": "string", "maxLength": 3})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type string ; urn:webcpp:root#/type\n"
                  "  1 type_guard string 1 ; urn:webcpp:root#/maxLength\n"
                  "  2 assert_length max 3 ; urn:webcpp:root#/maxLength\n"
                  "  3 ret\n");
}

void blocks_follow_a_breadth_first_walk() {
    BOOST_TEST_EQ(
        plan(
            R"({"properties": {"a": {"minLength": 1}}, "required": ["a"], "allOf": [true, {"maximum": 2}]})"),
        "block 0 urn:webcpp:root#\n"
        "  0 type_guard object 1 ; urn:webcpp:root#/properties\n"
        "  1 loop_properties names 1 patterns 0 additional none ; urn:webcpp:root#/properties\n"
        "  2 type_guard object 1 ; urn:webcpp:root#/required\n"
        "  3 assert_required \"a\" ; urn:webcpp:root#/required\n"
        "  4 all_of 2 3 ; urn:webcpp:root#/allOf\n"
        "  5 ret\n"
        "block 1 urn:webcpp:root#/properties/a\n"
        "  0 type_guard string 1 ; urn:webcpp:root#/properties/a/minLength\n"
        "  1 assert_length min 1 ; urn:webcpp:root#/properties/a/minLength\n"
        "  2 ret\n"
        "block 2 urn:webcpp:root#/allOf/0\n"
        "  0 ret\n"
        "block 3 urn:webcpp:root#/allOf/1\n"
        "  0 type_guard number 1 ; urn:webcpp:root#/allOf/1/maximum\n"
        "  1 assert_maximum 2 ; urn:webcpp:root#/allOf/1/maximum\n"
        "  2 ret\n");
}

// A jump is one instruction, and its target one block, however many jump to it.
void a_reference_is_a_jump() {
    BOOST_TEST_EQ(
        plan(
            R"({"allOf": [{"$ref": "#/$defs/a"}, {"$ref": "#/$defs/a"}], "$defs": {"a": {"items": {"$ref": "#"}}}})"),
        "block 0 urn:webcpp:root#\n"
        "  0 all_of 1 2 ; urn:webcpp:root#/allOf\n"
        "  1 ret\n"
        "block 1 urn:webcpp:root#/allOf/0\n"
        "  0 jump 3 ; urn:webcpp:root#/allOf/0/$ref\n"
        "  1 ret\n"
        "block 2 urn:webcpp:root#/allOf/1\n"
        "  0 jump 3 ; urn:webcpp:root#/allOf/1/$ref\n"
        "  1 ret\n"
        "block 3 urn:webcpp:root#/$defs/a\n"
        "  0 type_guard array 1 ; urn:webcpp:root#/$defs/a/items\n"
        "  1 loop_items prefix 0 rest 4 ; urn:webcpp:root#/$defs/a/items\n"
        "  2 ret\n"
        "block 4 urn:webcpp:root#/$defs/a/items\n"
        "  0 jump 0 ; urn:webcpp:root#/$defs/a/items/$ref\n"
        "  1 ret\n");
}

// A lookup names its anchor and the block of where it first resolves; a plain one is a jump. The
// blocks it may find are reserved with it, in the order of their resources.
void a_dynamic_reference_is_a_lookup_or_a_jump() {
    BOOST_TEST_EQ(plan(R"({"allOf": [{"$dynamicRef": "#t"}, {"$dynamicRef": "#/$defs/t"}],
                           "$defs": {"t": {"$dynamicAnchor": "t"},
                                     "o": {"$id": "urn:o", "$dynamicAnchor": "t"}}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 all_of 1 2 ; urn:webcpp:root#/allOf\n"
                  "  1 ret\n"
                  "block 1 urn:webcpp:root#/allOf/0\n"
                  "  0 dynamic_jump \"t\" 3 ; urn:webcpp:root#/allOf/0/$dynamicRef\n"
                  "  1 ret\n"
                  "block 2 urn:webcpp:root#/allOf/1\n"
                  "  0 jump 3 ; urn:webcpp:root#/allOf/1/$dynamicRef\n"
                  "  1 ret\n"
                  "block 3 urn:webcpp:root#/$defs/t\n"
                  "  0 ret\n"
                  "block 4 urn:o#\n"
                  "  0 ret\n");
}

void a_bad_pattern_is_refused_by_place() {
    BOOST_TEST_EQ(plan(R"({"properties": {"a": {"pattern": "("}}})"),
                  "the pattern is not a valid regular expression /properties/a/pattern");
    const auto document = validator.load(boost::json::parse(R"({"pattern": "("})"));
    BOOST_TEST_EQ(std::string(js::detail::compile_plan(*document, {}).error().what), "(");
}

void constants_are_unguarded() {
    BOOST_TEST_EQ(plan(R"({"const": {"a": 1}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_const ; urn:webcpp:root#/const\n"
                  "  1 ret\n");
    BOOST_TEST_EQ(plan(R"({"enum": [1, "a", null]})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_enum 3 ; urn:webcpp:root#/enum\n"
                  "  1 ret\n");
}

void numbers_are_guarded_by_number() {
    BOOST_TEST_EQ(
        plan(
            R"({"multipleOf": 0.5, "exclusiveMaximum": 10, "minimum": 0, "exclusiveMinimum": -3})"),
        "block 0 urn:webcpp:root#\n"
        "  0 type_guard number 1 ; urn:webcpp:root#/multipleOf\n"
        "  1 assert_multiple_of 0.5 ; urn:webcpp:root#/multipleOf\n"
        "  2 type_guard number 1 ; urn:webcpp:root#/exclusiveMaximum\n"
        "  3 assert_exclusive_maximum 10 ; urn:webcpp:root#/exclusiveMaximum\n"
        "  4 type_guard number 1 ; urn:webcpp:root#/minimum\n"
        "  5 assert_minimum 0 ; urn:webcpp:root#/minimum\n"
        "  6 type_guard number 1 ; urn:webcpp:root#/exclusiveMinimum\n"
        "  7 assert_exclusive_minimum -3 ; urn:webcpp:root#/exclusiveMinimum\n"
        "  8 ret\n");
}

void a_pattern_is_written_as_its_text() {
    BOOST_TEST_EQ(plan(R"({"pattern": "a+b"})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/pattern\n"
                  "  1 assert_pattern \"a+b\" ; urn:webcpp:root#/pattern\n"
                  "  2 ret\n");
}

// A pattern is written as a JSON string: a line break cannot split its line, nor can " ; " in it
// read as the separator before the location.
void patterns_are_json_strings() {
    BOOST_TEST_EQ(plan(R"({"pattern": "a\nb"})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/pattern\n"
                  "  1 assert_pattern \"a\\nb\" ; urn:webcpp:root#/pattern\n"
                  "  2 ret\n");
    BOOST_TEST_EQ(plan(R"({"pattern": "a ; b"})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/pattern\n"
                  "  1 assert_pattern \"a ; b\" ; urn:webcpp:root#/pattern\n"
                  "  2 ret\n");
    BOOST_TEST_EQ(plan(R"({"pattern": "^\\d\"$"})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/pattern\n"
                  "  1 assert_pattern \"^\\\\d\\\"$\" ; urn:webcpp:root#/pattern\n"
                  "  2 ret\n");
}

void counts_of_items_and_properties() {
    BOOST_TEST_EQ(plan(R"({"maxItems": 4, "minItems": 1, "maxProperties": 5, "minProperties": 2})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/maxItems\n"
                  "  1 assert_item_count max 4 ; urn:webcpp:root#/maxItems\n"
                  "  2 type_guard array 1 ; urn:webcpp:root#/minItems\n"
                  "  3 assert_item_count min 1 ; urn:webcpp:root#/minItems\n"
                  "  4 type_guard object 1 ; urn:webcpp:root#/maxProperties\n"
                  "  5 assert_property_count max 5 ; urn:webcpp:root#/maxProperties\n"
                  "  6 type_guard object 1 ; urn:webcpp:root#/minProperties\n"
                  "  7 assert_property_count min 2 ; urn:webcpp:root#/minProperties\n"
                  "  8 ret\n");
}

void unique_items_only_when_true() {
    BOOST_TEST_EQ(plan(R"({"uniqueItems": true})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/uniqueItems\n"
                  "  1 assert_unique ; urn:webcpp:root#/uniqueItems\n"
                  "  2 ret\n");
    BOOST_TEST_EQ(plan(R"({"uniqueItems": false})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 ret\n");
}

void dependent_required_counts_its_dependencies() {
    BOOST_TEST_EQ(plan(R"({"dependentRequired": {"a": ["b"], "c": ["d", "e"]}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/dependentRequired\n"
                  "  1 assert_dependent_required 2 ; urn:webcpp:root#/dependentRequired\n"
                  "  2 ret\n");
}

void any_of_one_of_and_not_name_their_blocks() {
    BOOST_TEST_EQ(
        plan(R"({"anyOf": [true, {"type": "null"}], "oneOf": [false, true], "not": true})"),
        "block 0 urn:webcpp:root#\n"
        "  0 any_of 1 2 ; urn:webcpp:root#/anyOf\n"
        "  1 one_of 3 4 ; urn:webcpp:root#/oneOf\n"
        "  2 not 5 ; urn:webcpp:root#/not\n"
        "  3 ret\n"
        "block 1 urn:webcpp:root#/anyOf/0\n"
        "  0 ret\n"
        "block 2 urn:webcpp:root#/anyOf/1\n"
        "  0 assert_type null ; urn:webcpp:root#/anyOf/1/type\n"
        "  1 ret\n"
        "block 3 urn:webcpp:root#/oneOf/0\n"
        "  0 fail\n"
        "  1 ret\n"
        "block 4 urn:webcpp:root#/oneOf/1\n"
        "  0 ret\n"
        "block 5 urn:webcpp:root#/not\n"
        "  0 ret\n");
}

void if_then_else_is_one_instruction() {
    BOOST_TEST_EQ(plan(R"({"if": true, "then": false, "else": true})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 if_then_else 1 2 3 ; urn:webcpp:root#/if\n"
                  "  1 ret\n"
                  "block 1 urn:webcpp:root#/if\n"
                  "  0 ret\n"
                  "block 2 urn:webcpp:root#/then\n"
                  "  0 fail\n"
                  "  1 ret\n"
                  "block 3 urn:webcpp:root#/else\n"
                  "  0 ret\n");
    // An absent branch is none; the blocks follow the keywords' order in the source.
    BOOST_TEST_EQ(plan(R"({"else": false, "if": true})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 if_then_else 2 none 1 ; urn:webcpp:root#/if\n"
                  "  1 ret\n"
                  "block 1 urn:webcpp:root#/else\n"
                  "  0 fail\n"
                  "  1 ret\n"
                  "block 2 urn:webcpp:root#/if\n"
                  "  0 ret\n");
    // then and else without if lower to nothing.
    BOOST_TEST_EQ(plan(R"({"then": false, "else": false})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 ret\n");
}

void properties_patterns_and_additional_are_one_loop() {
    BOOST_TEST_EQ(
        plan(
            R"({"properties": {"b": true, "a": true}, "patternProperties": {"x": false}, "additionalProperties": {"type": "null"}})"),
        "block 0 urn:webcpp:root#\n"
        "  0 type_guard object 1 ; urn:webcpp:root#/properties\n"
        "  1 loop_properties names 2 patterns 1 additional 4 ; urn:webcpp:root#/properties\n"
        "  2 ret\n"
        "block 1 urn:webcpp:root#/properties/b\n"
        "  0 ret\n"
        "block 2 urn:webcpp:root#/properties/a\n"
        "  0 ret\n"
        "block 3 urn:webcpp:root#/patternProperties/x\n"
        "  0 fail\n"
        "  1 ret\n"
        "block 4 urn:webcpp:root#/additionalProperties\n"
        "  0 assert_type null ; urn:webcpp:root#/additionalProperties/type\n"
        "  1 ret\n");
    BOOST_TEST_EQ(plan(R"({"additionalProperties": false})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/additionalProperties\n"
                  "  1 loop_properties names 0 patterns 0 additional 1 ; "
                  "urn:webcpp:root#/additionalProperties\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/additionalProperties\n"
                  "  0 fail\n"
                  "  1 ret\n");
}

void property_names_and_dependent_schemas_loop_over_objects() {
    BOOST_TEST_EQ(plan(R"({"propertyNames": {"maxLength": 3}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/propertyNames\n"
                  "  1 loop_property_names 1 ; urn:webcpp:root#/propertyNames\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/propertyNames\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/propertyNames/maxLength\n"
                  "  1 assert_length max 3 ; urn:webcpp:root#/propertyNames/maxLength\n"
                  "  2 ret\n");
    // The operands are (name, block) pairs: each name, then its block.
    BOOST_TEST_EQ(plan(R"({"dependentSchemas": {"b": true, "a": false}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/dependentSchemas\n"
                  "  1 loop_dependent_schemas \"b\" 1 \"a\" 2 ; urn:webcpp:root#/dependentSchemas\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/dependentSchemas/b\n"
                  "  0 ret\n"
                  "block 2 urn:webcpp:root#/dependentSchemas/a\n"
                  "  0 fail\n"
                  "  1 ret\n");
}

void prefix_items_and_items_are_one_loop() {
    BOOST_TEST_EQ(plan(R"({"prefixItems": [true, false], "items": {"type": "null"}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/prefixItems\n"
                  "  1 loop_items prefix 2 rest 3 ; urn:webcpp:root#/prefixItems\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/prefixItems/0\n"
                  "  0 ret\n"
                  "block 2 urn:webcpp:root#/prefixItems/1\n"
                  "  0 fail\n"
                  "  1 ret\n"
                  "block 3 urn:webcpp:root#/items\n"
                  "  0 assert_type null ; urn:webcpp:root#/items/type\n"
                  "  1 ret\n");
    BOOST_TEST_EQ(plan(R"({"items": false})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/items\n"
                  "  1 loop_items prefix 0 rest 1 ; urn:webcpp:root#/items\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/items\n"
                  "  0 fail\n"
                  "  1 ret\n");
    BOOST_TEST_EQ(plan(R"({"prefixItems": [true]})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/prefixItems\n"
                  "  1 loop_items prefix 1 rest none ; urn:webcpp:root#/prefixItems\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/prefixItems/0\n"
                  "  0 ret\n");
}

// The constants a node annotates are the last instructions of its block, whatever the order its
// keywords stand in.
void annotations_end_the_block() {
    const std::string_view mixed = R"({
        "title": "T",
        "contentEncoding": "base64",
        "contentSchema": true,
        "format": "a\"b",
        "$comment": "none",
        "type": "string"
    })";
    BOOST_TEST_EQ(plan(mixed),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type string ; urn:webcpp:root#/type\n"
                  "  1 annotate ; urn:webcpp:root#/title\n"
                  "  2 annotate string \"base64\" ; urn:webcpp:root#/contentEncoding\n"
                  "  3 annotate \"a\\\"b\" ; urn:webcpp:root#/format\n"
                  "  4 ret\n");
    BOOST_TEST_EQ(plan(R"({"contentSchema": true, "contentMediaType": "a/b"})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 annotate string ; urn:webcpp:root#/contentSchema\n"
                  "  1 annotate string \"a/b\" ; urn:webcpp:root#/contentMediaType\n"
                  "  2 ret\n");
}

// An asserting format is checked where it stands, and annotates at the end unless it failed.
void a_format_asserts_and_annotates() {
    const js::compile_options asserts{.format_assertion = true};
    BOOST_TEST_EQ(plan(R"({"format": "email", "type": "string"})", asserts),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/format\n"
                  "  1 assert_format \"email\" ; urn:webcpp:root#/format\n"
                  "  2 assert_type string ; urn:webcpp:root#/type\n"
                  "  3 annotate \"email\" ; urn:webcpp:root#/format\n"
                  "  4 ret\n");
    const std::string_view annotated =
        "block 0 urn:webcpp:root#\n"
        "  0 annotate \"none\" ; urn:webcpp:root#/format\n"
        "  1 ret\n";
    BOOST_TEST_EQ(plan(R"({"format": "none"})", asserts), annotated);
    BOOST_TEST_EQ(plan(R"({"format": "none"})"), annotated);
}

// The content keywords that assert are one instruction, where the first of them stands; each
// annotates at the end unless it failed.
void the_content_is_one_instruction() {
    const js::compile_options asserts{.content_assertion = true};
    const std::string_view every = R"({
        "contentSchema": {"type": "null"},
        "contentMediaType": "application/json",
        "minLength": 1,
        "contentEncoding": "base64"
    })";
    BOOST_TEST_EQ(plan(every, asserts),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/contentEncoding\n"
                  "  1 assert_content base64 json 1 ; urn:webcpp:root#/contentEncoding\n"
                  "  2 type_guard string 1 ; urn:webcpp:root#/minLength\n"
                  "  3 assert_length min 1 ; urn:webcpp:root#/minLength\n"
                  "  4 annotate string ; urn:webcpp:root#/contentSchema\n"
                  "  5 annotate string \"application/json\" ; urn:webcpp:root#/contentMediaType\n"
                  "  6 annotate string \"base64\" ; urn:webcpp:root#/contentEncoding\n"
                  "  7 ret\n"
                  "block 1 urn:webcpp:root#/contentSchema\n"
                  "  0 assert_type null ; urn:webcpp:root#/contentSchema/type\n"
                  "  1 ret\n");
    BOOST_TEST_EQ(plan(R"({"contentMediaType": "application/json"})", asserts),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/contentMediaType\n"
                  "  1 assert_content json none ; urn:webcpp:root#/contentMediaType\n"
                  "  2 annotate string \"application/json\" ; urn:webcpp:root#/contentMediaType\n"
                  "  3 ret\n");
    BOOST_TEST_EQ(plan(R"({"contentEncoding": "base64", "contentSchema": false})", asserts),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard string 1 ; urn:webcpp:root#/contentEncoding\n"
                  "  1 assert_content base64 none ; urn:webcpp:root#/contentEncoding\n"
                  "  2 annotate string \"base64\" ; urn:webcpp:root#/contentEncoding\n"
                  "  3 ret\n");
    // Without the option every encoding only annotates.
    BOOST_TEST_EQ(plan(R"({"contentEncoding": "gzip", "contentMediaType": "application/json"})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 annotate string \"gzip\" ; urn:webcpp:root#/contentEncoding\n"
                  "  1 annotate string \"application/json\" ; urn:webcpp:root#/contentMediaType\n"
                  "  2 ret\n");
}

// A keyword of a user vocabulary says the types it applies to; it annotates where it stands.
void a_user_keyword_is_called() {
    const auto check = [](const boost::json::value&) -> boost::system::result<void> { return {}; };
    const auto holds = [](const js::user_call&) -> boost::system::result<bool> { return true; };
    using types = js::ir::type_set;
    const std::array keywords{
        js::basic_user_keyword<js::default_traits>{
            .name = "x-even",
            .check = check,
            .validate = holds,
            .applies_to = types{types::integer | types::null},
            .annotates = true,
        },
        js::basic_user_keyword<js::default_traits>{
            .name = "x-any",
            .check = check,
            .validate = holds,
        },
    };
    const std::array vocabularies{
        js::basic_vocabulary<js::default_traits>{
            .uri = "urn:x",
            .keywords = keywords,
        },
    };
    BOOST_TEST_EQ(
        plan(R"({"x-any": 1, "x-even": 2, "title": "T"})", {.vocabularies = vocabularies}),
        "block 0 urn:webcpp:root#\n"
        "  0 call_user null|boolean|object|array|number|string|integer ; urn:webcpp:root#/x-any\n"
        "  1 call_user null|integer annotates ; urn:webcpp:root#/x-even\n"
        "  2 annotate ; urn:webcpp:root#/title\n"
        "  3 ret\n");
}

void contains_carries_its_bounds() {
    BOOST_TEST_EQ(plan(R"({"contains": {"type": "null"}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/contains\n"
                  "  1 loop_contains 1 min 1 max none indices ; urn:webcpp:root#/contains\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/contains\n"
                  "  0 assert_type null ; urn:webcpp:root#/contains/type\n"
                  "  1 ret\n");
    BOOST_TEST_EQ(plan(R"({"contains": true, "minContains": 0, "maxContains": 2})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/contains\n"
                  "  1 loop_contains 1 min 0 max 2 indices ; urn:webcpp:root#/contains\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/contains\n"
                  "  0 ret\n");
    // minContains and maxContains without contains lower to nothing.
    BOOST_TEST_EQ(plan(R"({"minContains": 2, "maxContains": 3})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 ret\n");
}

void the_table_joins_types_and_names() {
    BOOST_TEST_EQ(plan(R"({"type": ["string", "null"], "required": ["b", "a"]})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type null|string ; urn:webcpp:root#/type\n"
                  "  1 type_guard object 1 ; urn:webcpp:root#/required\n"
                  "  2 assert_required \"b\",\"a\" ; urn:webcpp:root#/required\n"
                  "  3 ret\n");
}

void if_then_without_else() {
    BOOST_TEST_EQ(plan(R"({"if": true, "then": false})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 if_then_else 1 2 none ; urn:webcpp:root#/if\n"
                  "  1 ret\n"
                  "block 1 urn:webcpp:root#/if\n"
                  "  0 ret\n"
                  "block 2 urn:webcpp:root#/then\n"
                  "  0 fail\n"
                  "  1 ret\n");
}

void pattern_properties_alone() {
    BOOST_TEST_EQ(plan(R"({"patternProperties": {"x": false}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/patternProperties\n"
                  "  1 loop_properties names 0 patterns 1 additional none ; "
                  "urn:webcpp:root#/patternProperties\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/patternProperties/x\n"
                  "  0 fail\n"
                  "  1 ret\n");
}

// The fused loops locate at the first keyword of their row present (properties, then
// patternProperties, then additionalProperties; prefixItems, then items), whatever the
// members' order; the child blocks keep the order the members stand in.
void fused_locations_ignore_member_order() {
    BOOST_TEST_EQ(plan(R"({"additionalProperties": {"type": "null"}, "properties": {"a": true}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/properties\n"
                  "  1 loop_properties names 1 patterns 0 additional 1 ; "
                  "urn:webcpp:root#/properties\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/additionalProperties\n"
                  "  0 assert_type null ; urn:webcpp:root#/additionalProperties/type\n"
                  "  1 ret\n"
                  "block 2 urn:webcpp:root#/properties/a\n"
                  "  0 ret\n");
    BOOST_TEST_EQ(plan(R"({"additionalProperties": false, "patternProperties": {"x": true}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/patternProperties\n"
                  "  1 loop_properties names 0 patterns 1 additional 1 ; "
                  "urn:webcpp:root#/patternProperties\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/additionalProperties\n"
                  "  0 fail\n"
                  "  1 ret\n"
                  "block 2 urn:webcpp:root#/patternProperties/x\n"
                  "  0 ret\n");
    BOOST_TEST_EQ(plan(R"({"items": {"type": "null"}, "prefixItems": [true]})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/prefixItems\n"
                  "  1 loop_items prefix 1 rest 1 ; urn:webcpp:root#/prefixItems\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/items\n"
                  "  0 assert_type null ; urn:webcpp:root#/items/type\n"
                  "  1 ret\n"
                  "block 2 urn:webcpp:root#/prefixItems/0\n"
                  "  0 ret\n");
}

// The spec's scenario: either order of the first two members gives one location, and the
// names are JSON strings, so a comma or an empty name reads unambiguously.
void names_are_json_strings_and_the_location_is_stable() {
    const std::string first =
        plan(R"({"additionalProperties": false, "properties": {}, "required": ["a,b", ""]})");
    const std::string second =
        plan(R"({"properties": {}, "additionalProperties": false, "required": ["a,b", ""]})");
    BOOST_TEST_EQ(first, second);
    BOOST_TEST(first.find("loop_properties names 0 patterns 0 additional 1 ; "
                          "urn:webcpp:root#/properties\n") != std::string::npos);
    BOOST_TEST(first.find("assert_required \"a,b\",\"\" ; ") != std::string::npos);
    BOOST_TEST_EQ(plan(R"({"dependentSchemas": {"q\"\\\n": true}})"),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/dependentSchemas\n"
                  "  1 loop_dependent_schemas \"q\\\"\\\\\\n\" 1 ; "
                  "urn:webcpp:root#/dependentSchemas\n"
                  "  2 ret\n"
                  "block 1 urn:webcpp:root#/dependentSchemas/q%22%5C%0A\n"
                  "  0 ret\n");
}

// The nodes in the scope of an unevaluated keyword mark what they evaluate, its anyOf runs every
// alternative, and the loop over what is unevaluated comes last; a node outside marks nothing.
void unevaluated_marks_its_scope() {
    const std::string_view schema = R"({
        "properties": {"a": true},
        "anyOf": [{"prefixItems": [true]}, {"contains": true}],
        "not": {"properties": {"n": true}},
        "unevaluatedProperties": false,
        "unevaluatedItems": false
    })";
    BOOST_TEST_EQ(plan(schema),
                  "block 0 urn:webcpp:root#\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/properties\n"
                  "  1 loop_properties names 1 patterns 0 additional none marks ; "
                  "urn:webcpp:root#/properties\n"
                  "  2 any_of 2 3 exhaustive ; urn:webcpp:root#/anyOf\n"
                  "  3 not 4 ; urn:webcpp:root#/not\n"
                  "  4 type_guard object 1 ; urn:webcpp:root#/unevaluatedProperties\n"
                  "  5 loop_unevaluated_properties 5 ; urn:webcpp:root#/unevaluatedProperties\n"
                  "  6 type_guard array 1 ; urn:webcpp:root#/unevaluatedItems\n"
                  "  7 loop_unevaluated_items 6 ; urn:webcpp:root#/unevaluatedItems\n"
                  "  8 ret\n"
                  "block 1 urn:webcpp:root#/properties/a\n"
                  "  0 ret\n"
                  "block 2 urn:webcpp:root#/anyOf/0\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/anyOf/0/prefixItems\n"
                  "  1 loop_items prefix 1 rest none marks ; urn:webcpp:root#/anyOf/0/prefixItems\n"
                  "  2 ret\n"
                  "block 3 urn:webcpp:root#/anyOf/1\n"
                  "  0 type_guard array 1 ; urn:webcpp:root#/anyOf/1/contains\n"
                  "  1 loop_contains 8 min 1 max none indices marks ; "
                  "urn:webcpp:root#/anyOf/1/contains\n"
                  "  2 ret\n"
                  "block 4 urn:webcpp:root#/not\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/not/properties\n"
                  "  1 loop_properties names 1 patterns 0 additional none ; "
                  "urn:webcpp:root#/not/properties\n"
                  "  2 ret\n"
                  "block 5 urn:webcpp:root#/unevaluatedProperties\n"
                  "  0 fail\n"
                  "  1 ret\n"
                  "block 6 urn:webcpp:root#/unevaluatedItems\n"
                  "  0 fail\n"
                  "  1 ret\n"
                  "block 7 urn:webcpp:root#/anyOf/0/prefixItems/0\n"
                  "  0 ret\n"
                  "block 8 urn:webcpp:root#/anyOf/1/contains\n"
                  "  0 ret\n"
                  "block 9 urn:webcpp:root#/not/properties/n\n"
                  "  0 ret\n");
    // a nested unevaluatedProperties marks every member for the outer one
    const std::string_view nested =
        R"({"allOf": [{"unevaluatedProperties": true}], "unevaluatedProperties": false})";
    BOOST_TEST_EQ(plan(nested),
                  "block 0 urn:webcpp:root#\n"
                  "  0 all_of 1 ; urn:webcpp:root#/allOf\n"
                  "  1 type_guard object 1 ; urn:webcpp:root#/unevaluatedProperties\n"
                  "  2 loop_unevaluated_properties 2 ; urn:webcpp:root#/unevaluatedProperties\n"
                  "  3 ret\n"
                  "block 1 urn:webcpp:root#/allOf/0\n"
                  "  0 type_guard object 1 ; urn:webcpp:root#/allOf/0/unevaluatedProperties\n"
                  "  1 loop_unevaluated_properties 3 marks ; "
                  "urn:webcpp:root#/allOf/0/unevaluatedProperties\n"
                  "  2 ret\n"
                  "block 2 urn:webcpp:root#/unevaluatedProperties\n"
                  "  0 fail\n"
                  "  1 ret\n"
                  "block 3 urn:webcpp:root#/allOf/0/unevaluatedProperties\n"
                  "  0 ret\n");
}

}  // namespace

int main() {
    the_numbers_of_the_opcodes();
    assertions_are_guarded_by_type();
    blocks_follow_a_breadth_first_walk();
    a_reference_is_a_jump();
    a_dynamic_reference_is_a_lookup_or_a_jump();
    a_bad_pattern_is_refused_by_place();
    constants_are_unguarded();
    numbers_are_guarded_by_number();
    a_pattern_is_written_as_its_text();
    patterns_are_json_strings();
    counts_of_items_and_properties();
    unique_items_only_when_true();
    dependent_required_counts_its_dependencies();
    any_of_one_of_and_not_name_their_blocks();
    if_then_else_is_one_instruction();
    properties_patterns_and_additional_are_one_loop();
    property_names_and_dependent_schemas_loop_over_objects();
    prefix_items_and_items_are_one_loop();
    annotations_end_the_block();
    a_format_asserts_and_annotates();
    the_content_is_one_instruction();
    a_user_keyword_is_called();
    contains_carries_its_bounds();
    the_table_joins_types_and_names();
    if_then_without_else();
    pattern_properties_alone();
    fused_locations_ignore_member_order();
    names_are_json_strings_and_the_location_is_stable();
    unevaluated_marks_its_scope();
    return boost::report_errors();
}
