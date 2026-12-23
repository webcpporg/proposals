// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// 2019-09's `$recursiveRef` as an instance is validated: the outermost resource with
// `"$recursiveAnchor": true` gives the target when the first one has it too, and otherwise it is a
// plain reference. The trees are 2019-09 core's own (8.2.4.2.2).

#include <webcpp/json_schema.hpp>

#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <string>
#include <string_view>
#include <utility>

namespace {

namespace js = webcpp::json_schema;

const js::validator_for<js::draft2019_09, js::draft2020_12> validator;

js::schema compiled(std::string_view text, js::registry* registry = nullptr) {
    auto schema = validator.compile(boost::json::parse(text), {.registry = registry});
    if (!schema) {
        BOOST_LIGHTWEIGHT_TEST_OSTREAM << text << ": " << schema.error().code.message() << " at "
                                       << schema.error().where << '\n';
    }
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    return *std::move(schema);
}

bool accepts(const js::schema& schema, std::string_view instance) {
    const boost::json::value v = boost::json::parse(instance);
    const bool valid = schema.is_valid(v);
    const auto outcome = schema.validate(v);
    webcpp::test::require(BOOST_TEST(outcome.has_value()));
    BOOST_TEST_EQ(outcome->valid(), valid);
    return valid;
}

// A tree of objects, and one that extends it with no other property at any level.
js::schema strict_tree(bool tree_anchored, bool strict_anchored) {
    const auto anchor = [](bool on) { return on ? R"("$recursiveAnchor": true,)" : ""; };
    js::registry registry;
    const std::string tree = std::string(R"({"$id": "https://example.com/tree",)") +
                             anchor(tree_anchored) + R"("type": "object", "properties": {
                                 "data": true,
                                 "children": {"type": "array", "items": {"$recursiveRef": "#"}}}})";
    BOOST_TEST(registry.add("https://example.com/tree", boost::json::parse(tree)).has_value());
    return compiled(std::string(R"({"$id": "https://example.com/strict-tree",)") +
                        anchor(strict_anchored) +
                        R"("$ref": "tree", "unevaluatedProperties": false})",
                    &registry);
}

void the_outermost_anchor_wins() {
    const js::schema strict = strict_tree(true, true);
    BOOST_TEST(accepts(strict, R"({"children": [{"data": 1, "children": []}]})"));
    BOOST_TEST(!accepts(strict, R"({"children": [{"daat": 1}]})"));
    BOOST_TEST(!accepts(strict, R"({"children": [{"children": [{"daat": 1}]}]})"));
}

// Either anchor missing, what recurs is the tree the reference is in.
void without_both_anchors_it_is_a_plain_reference() {
    for (const auto& [tree, strict] :
         {std::pair(true, false), std::pair(false, true), std::pair(false, false)}) {
        const js::schema schema = strict_tree(tree, strict);
        BOOST_TEST(accepts(schema, R"({"children": [{"daat": 1}]})"));
        BOOST_TEST(!accepts(schema, R"({"children": [1]})"));
        BOOST_TEST(!accepts(schema, R"({"daat": 1})"));
    }
}

// An error names the path through the keyword as the schema spells it.
void where_an_error_is() {
    const js::schema schema = compiled(R"({"$recursiveAnchor": true, "type": "array",
                                           "items": {"$recursiveRef": "#"}})");
    const auto outcome = schema.validate(boost::json::parse("[[1]]"));
    webcpp::test::require(BOOST_TEST(outcome.has_value()));
    bool found = false;
    for (const auto& error : outcome->errors()) {
        found =
            found || error.keyword_location() == "/items/$recursiveRef/items/$recursiveRef/type";
    }
    BOOST_TEST(found);
}

// One that stays on one value never ends, and is refused as a `$ref` is.
void a_cycle_on_one_value() {
    for (const char* text : {
             R"({"$recursiveRef": "#"})",
             R"({"$recursiveAnchor": true, "allOf": [{"$recursiveRef": "#"}]})",
         }) {
        const auto schema = validator.compile(boost::json::parse(text));
        BOOST_TEST(!schema.has_value() && schema.error().code == js::errc::reference_cycle);
    }
}

// 2019-09's meta-schema is written with it, so that a schema checked against it needs it.
void the_meta_schema_checks_a_schema() {
    const auto wrong = validator.compile(
        boost::json::parse(R"({"properties": {"a": {"not": {"minLength": -1}}}})"));
    if (BOOST_TEST(!wrong.has_value())) {
        BOOST_TEST(wrong.error().code == js::errc::meta_schema_violation);
        BOOST_TEST_EQ(wrong.error().where, "/properties/a/not/minLength");
    }
}

}  // namespace

int main() {
    the_outermost_anchor_wins();
    without_both_anchors_it_is_a_plain_reference();
    where_an_error_is();
    a_cycle_on_one_value();
    the_meta_schema_checks_a_schema();
    return boost::report_errors();
}
