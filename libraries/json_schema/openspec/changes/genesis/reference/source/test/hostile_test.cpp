// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Hostile input as values, never a crash (spec 16.5, the deep-input ruling, the reviewer's
// reproductions): text nested deeper than the parser's bound, a schema nested past the compile's,
// instances nested 100,000 levels, and runaway or deeply nested patterns. Every deep value is
// built in code, never parsed from text deeper than the bound.

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

/** `{"key": {"key": ... {}}}`, `depth` levels, in `storage`. */
boost::json::value nested(boost::json::monotonic_resource& storage, const char* key,
                          std::size_t depth) {
    boost::json::value v = boost::json::object(&storage);
    for (std::size_t i = 0; i < depth; ++i) {
        boost::json::object outer(&storage);
        outer[key] = std::move(v);
        v = std::move(outer);
    }
    return v;
}

void deep_text_is_refused_as_a_value() {
    // reproductions: 100,000 '[' crashed natively, 1,124 levels of {"items": ...} trapped on wasip2
    const std::string brackets(100000, '[');
    BOOST_TEST(js::parse(brackets).error().code == boost::json::error::too_deep);
    std::string items;
    for (int i = 0; i < 1124; ++i) {
        items += R"({"items": )";
    }
    items += "true" + std::string(1124, '}');
    BOOST_TEST(js::parse(items).error().code == boost::json::error::too_deep);
}

void a_deep_schema_is_refused_and_freed() {
    boost::json::monotonic_resource storage;
    const auto schema = nested(storage, "not", 100000);
    BOOST_TEST(validator.load(schema).error().code == js::errc::schema_too_deep);
    const auto four_hundred = nested(storage, "items", 400);  // the recursive copy trapped here
    BOOST_TEST(validator.compile(four_hundred, {.validate_schema = false, .max_schema_depth = 1000})
                   .has_value());
}

void deep_instances_never_reach_the_stack() {
    boost::json::monotonic_resource storage;
    // A value, not an array: an array given where a value is taken would be copied, recursively.
    boost::json::value pair = boost::json::array(&storage);
    pair.get_array().push_back(nested(storage, "a", 100000));
    pair.get_array().push_back(nested(storage, "a", 100000));
    const auto unique = validator.compile(boost::json::parse(R"({"uniqueItems": true})"));
    BOOST_TEST(!unique->is_valid(pair));  // the two copies are equal, compared iteratively
    const std::size_t levels = js::default_max_depth + 100;
    // validate_schema off: the meta-schema check would itself stop at the instance depth limit
    const auto descending =
        validator.compile(nested(storage, "additionalProperties", levels),
                          {.validate_schema = false, .max_schema_depth = levels + 1});
    const auto outcome = descending->validate(pair.at(0));
    BOOST_TEST(!outcome->valid());
    BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::depth_limit);
    BOOST_TEST_EQ(outcome->errors()[0].instance_location().size(), 2 * (js::default_max_depth + 1));
    // deep received, copied iteratively
    const auto report = outcome->to_json(js::output_format::basic, &storage);
    BOOST_TEST(report.has_value());
}

void hostile_patterns_are_values() {
    const auto runaway = validator.compile(boost::json::parse(R"({"pattern": "^(\\w+\\s?)*$"})"));
    const boost::json::value sentence =
        "A long sentence of words that ends with something refused!";
    BOOST_TEST(!runaway->is_valid(sentence));
    BOOST_TEST(runaway->validate(sentence)->errors()[0].kind() == js::error_kind::pattern_limit);
    // Valid ECMA-262 nested past lexical's ceiling: unsupported, never invalid (design D5).
    const std::string groups = std::string(10000, '(') + "a" + std::string(10000, ')');
    boost::json::object schema;
    schema["pattern"] = groups;
    BOOST_TEST(validator.compile(schema).error().code == js::errc::unsupported_regex);
}

/** A schema whose root refers to the first of `length` references, each to the next. */
boost::json::value chain_of(boost::json::monotonic_resource& storage, std::size_t length) {
    boost::json::object defs(&storage);
    for (std::size_t i = 1; i < length; ++i) {
        defs["d" + std::to_string(i)] =
            boost::json::object{{"$ref", "#/$defs/d" + std::to_string(i + 1)}};
    }
    defs["d" + std::to_string(length)] = boost::json::object{{"type", "integer"}};
    boost::json::object schema(&storage);
    schema["$defs"] = std::move(defs);
    schema["$ref"] = "#/$defs/d1";
    return schema;
}

// A failing validate records an error for each reference of a chain, each with its whole path, so
// a compile bounds the chain; a program that raises the bound gets a schema that runs on the heap.
void a_long_chain_of_references_is_bounded() {
    boost::json::monotonic_resource storage;
    constexpr std::size_t most = js::default_max_schema_depth;
    const auto longest = validator.compile(chain_of(storage, most), {.validate_schema = false});
    if (BOOST_TEST(longest.has_value())) {
        const boost::json::value text = "x";
        const auto outcome = longest->validate(text);
        BOOST_TEST_EQ(outcome->errors().size(), most + 1);
    }
    for (const std::size_t length : {most + 1, std::size_t{100000}}) {
        const auto refused =
            validator.compile(chain_of(storage, length), {.validate_schema = false});
        BOOST_TEST(refused.error().code == js::errc::schema_too_deep);
    }
    const auto raised = validator.compile(chain_of(storage, 100000),
                                          {.validate_schema = false, .max_schema_depth = 100000});
    if (BOOST_TEST(raised.has_value())) {
        BOOST_TEST(raised->is_valid(boost::json::value(1)));
        BOOST_TEST(!raised->is_valid(boost::json::value("x")));
    }
}

void a_recursive_schema_meets_a_deep_instance() {
    boost::json::monotonic_resource storage;
    boost::json::value deep = boost::json::array(&storage);
    for (int i = 0; i < 100000; ++i) {
        boost::json::array outer(&storage);
        outer.push_back(std::move(deep));
        deep = std::move(outer);
    }
    const auto recursive = validator.compile(boost::json::parse(R"({"items": {"$ref": "#"}})"));
    const auto outcome = recursive->validate(deep);
    BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::depth_limit);
}

// As many references as there are anchors they may find: the search for a cycle reads each once.
void many_dynamic_references_and_anchors() {
    boost::json::monotonic_resource storage;
    boost::json::object defs(&storage);
    boost::json::array all(&storage);
    for (int i = 0; i < 20000; ++i) {
        defs["d" + std::to_string(i)] = boost::json::object{
            {"$id", "urn:r" + std::to_string(i)},
            {"$dynamicAnchor", "t"},
        };
        all.push_back(boost::json::object{{"$dynamicRef", "urn:r0#t"}});
    }
    boost::json::object schema(&storage);
    schema["$defs"] = std::move(defs);
    schema["allOf"] = std::move(all);
    const auto many = validator.compile(schema, {.validate_schema = false});
    BOOST_TEST(many.has_value() && many->is_valid(boost::json::value(1)));
}

// A cycle as long as the schema is refused as a value, its text cut.
void a_long_cycle_is_a_value() {
    boost::json::monotonic_resource storage;
    boost::json::object defs(&storage);
    constexpr int length = 100000;
    for (int i = 0; i < length; ++i) {
        defs["d" + std::to_string(i)] =
            boost::json::object{{"$ref", "#/$defs/d" + std::to_string((i + 1) % length)}};
    }
    boost::json::object schema(&storage);
    schema["$defs"] = std::move(defs);
    const auto cycle = validator.compile(schema, {.validate_schema = false});
    const js::diagnostic refusal = cycle.error();
    BOOST_TEST(refusal.code == js::errc::reference_cycle);
    const std::string_view what = refusal.what;
    BOOST_TEST_EQ(what.size(), decltype(js::diagnostic::what)::static_capacity);
    BOOST_TEST(what.ends_with("..."));
}

// Each schema refers to the next twice: 2^60 ways through them, and the search takes each once.
void many_ways_to_one_schema() {
    boost::json::object defs;
    for (int i = 0; i < 60; ++i) {
        const boost::json::object next{{"$ref", "#/$defs/d" + std::to_string(i + 1)}};
        defs["d" + std::to_string(i)] = boost::json::object{{"anyOf", {next, next}}};
    }
    defs["d60"] = true;
    const auto ways = validator.compile(boost::json::object{{"$defs", std::move(defs)}});
    BOOST_TEST(ways.has_value());
}

}  // namespace

int main() {
    deep_text_is_refused_as_a_value();
    a_deep_schema_is_refused_and_freed();
    deep_instances_never_reach_the_stack();
    hostile_patterns_are_values();
    a_long_chain_of_references_is_bounded();
    a_recursive_schema_meets_a_deep_instance();
    many_dynamic_references_and_anchors();
    a_long_cycle_is_a_value();
    many_ways_to_one_schema();
    return boost::report_errors();
}
