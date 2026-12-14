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

}  // namespace

int main() {
    deep_text_is_refused_as_a_value();
    a_deep_schema_is_refused_and_freed();
    deep_instances_never_reach_the_stack();
    hostile_patterns_are_values();
    return boost::report_errors();
}
