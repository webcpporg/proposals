// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// validate: the errors with their places and details, the two modes agreeing, the plan run at
// most twice (sink.hpp, P4), a depth error's place, and the depth limit inside `not`.

#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/parse_options.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

void errors_carry_their_places_and_details() {
    const auto schema = validator.compile(boost::json::parse(R"({
        "properties": {
            "a/b": {"maxLength": 1},
            "~": {"type": "integer"},
            "": {"minimum": 3}
        },
        "required": ["x", "y"]
    })"));
    const auto instance = boost::json::parse(R"({"a/b": "xyz", "~": "s", "": 1})");
    const auto outcome = schema->validate(instance);
    // three assertions in source order, then properties' own error, then required's
    if (!BOOST_TEST(outcome.has_value()) || !BOOST_TEST_EQ(outcome->errors().size(), 5U)) {
        return;
    }
    const js::error& first = outcome->errors()[0];
    BOOST_TEST(first.kind() == js::error_kind::max_length);
    BOOST_TEST_EQ(first.instance_location(), "/a~1b");
    BOOST_TEST_EQ(first.keyword_location(), "/properties/a~1b/maxLength");
    BOOST_TEST_EQ(first.absolute_keyword_location(), "urn:webcpp:root#/properties/a~1b/maxLength");
    BOOST_TEST(&first.received() == &instance.at("a/b"));
    BOOST_TEST_EQ(first.expected(), 1);
    // the code points measured
    BOOST_TEST_EQ(std::get<std::uint64_t>(first.details().value), 3U);
    BOOST_TEST_EQ(outcome->errors()[1].instance_location(), "/~0");
    BOOST_TEST_EQ(outcome->errors()[2].instance_location(), "/");
    BOOST_TEST(outcome->errors()[3].kind() == js::error_kind::properties);
    BOOST_TEST_EQ(outcome->errors()[3].keyword_location(), "/properties");
    using names = std::span<const std::string_view>;
    BOOST_TEST_EQ(std::get<names>(outcome->errors()[3].details().value).size(), 3U);
    BOOST_TEST_EQ(std::get<names>(outcome->errors()[4].details().value).size(), 2U);
}

void the_two_modes_agree() {
    struct pair {
        std::string_view schema;
        std::string_view instance;
    };

    const std::array cases{
        pair{.schema = R"({"anyOf": [{"type": "string"}, {"minimum": 3}]})", .instance = "1"},
        pair{.schema = R"({"anyOf": [{"type": "string"}, {"minimum": 3}]})", .instance = "4"},
        pair{.schema = R"({"oneOf": [{"minimum": 0}, {"maximum": 5}]})", .instance = "3"},
        pair{.schema = R"({"not": {"contains": {"const": 1}}})", .instance = "[2, 1]"},
    };
    for (const pair& c : cases) {
        const auto schema = validator.compile(boost::json::parse(c.schema));
        const auto instance = boost::json::parse(c.instance);
        BOOST_TEST_EQ(schema->is_valid(instance), schema->validate(instance)->valid());
    }
}

void a_failing_any_of_reports_every_alternative() {
    const auto schema =
        validator.compile(boost::json::parse(R"({"anyOf": [{"type": "string"}, {"minimum": 3}]})"));
    const auto outcome = schema->validate(boost::json::parse("1"));
    BOOST_TEST_EQ(outcome->errors().size(), 3U);  // type, minimum, then anyOf
    BOOST_TEST(outcome->errors()[2].kind() == js::error_kind::any_of);
    BOOST_TEST_EQ(outcome->state().runs, 2U);
    const auto passing = schema->validate(boost::json::parse("4"));
    BOOST_TEST(passing->valid());
    BOOST_TEST_EQ(passing->errors().size(), 0U);
    BOOST_TEST_EQ(passing->state().runs, 1U);
}

void nested_failing_alternatives_run_the_plan_at_most_twice() {
    std::string schema = R"({"type": "string"})";
    for (int i = 0; i < 64; ++i) {
        schema.insert(0, R"({"anyOf": [)");
        schema += "]}";
    }
    boost::json::parse_options deep;
    deep.max_depth = 200;  // Boost.JSON's default is 32 levels
    const auto compiled =
        validator.compile(boost::json::parse(schema, {}, deep), {.max_schema_depth = 200});
    const auto instance = boost::json::parse("1");
    const auto outcome = compiled->validate(instance);
    BOOST_TEST(!outcome->valid());
    BOOST_TEST_EQ(outcome->errors().size(), 65U);  // the type error, then each anyOf's own
    BOOST_TEST_EQ(outcome->state().runs, 2U);
    BOOST_TEST(outcome->state().steps < std::uint64_t{4} * 65 * 3);  // linear, not 2^64
}

void a_depth_error_names_its_place() {
    const auto schema =
        validator.compile(boost::json::parse(R"({"items": {"items": {"items": {"items": {}}}}})"));
    const auto outcome = schema->validate(boost::json::parse("[[[[1]]]]"), {.max_depth = 3});
    BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::depth_limit);
    BOOST_TEST_EQ(outcome->errors()[0].instance_location(), "/0/0/0/0");
}

// The keyword locations of the errors of `instance` against `schema`, each followed by a space.
std::string places_of(std::string_view schema, std::string_view instance) {
    const auto compiled = validator.compile(boost::json::parse(schema));
    const auto value = boost::json::parse(instance);
    const auto outcome = compiled->validate(value);
    std::string places;
    for (const js::error& e : outcome->errors()) {
        places.append(e.keyword_location()).push_back(' ');
    }
    return places;
}

// A fused loop's errors name the keyword that failed, whatever order its members stand in; the
// order changes only the order of the errors.
void reordered_members_keep_their_error_places() {
    const std::array schemas{
        std::string_view(R"({"properties": {"a": {"type": "null"}}, "additionalProperties": false,
                             "prefixItems": [{"type": "null"}], "items": false})"),
        std::string_view(R"({"items": false, "prefixItems": [{"type": "null"}],
                             "additionalProperties": false, "properties": {"a": {"type": "null"}}})"),
    };
    for (const std::string_view schema : schemas) {
        const std::string object = places_of(schema, R"({"a": 1, "b": 2})");
        const std::string array = places_of(schema, "[1, 2]");
        for (const std::string_view place :
             {"/properties/a/type ", "/properties ", "/additionalProperties "}) {
            BOOST_TEST(object.find(place) != std::string::npos);
        }
        for (const std::string_view place : {"/prefixItems/0/type ", "/prefixItems ", "/items "}) {
            BOOST_TEST(array.find(place) != std::string::npos);
        }
    }
}

// A `not` whose operand failed only because the depth limit refused a child fails too, with the
// limit's error at its own place; an operand that fails for another reason, whatever the order of
// its keywords, satisfies it, and the two modes agree on each.
void the_depth_limit_reaches_through_not() {
    struct entry {
        std::string_view schema;
        std::string_view instance;
        std::size_t max_depth = 0;
        bool valid = false;
        std::string_view place{};  // the keyword location of the depth error, or none
        std::string_view where{};  // its instance location
    };

    const std::array cases{
        entry{
            .schema = R"({"not": {"items": {"type": "integer"}}})",
            .instance = "[1]",
            .place = "/not/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"not": {"items": {"type": "integer"}}})",
            .instance = R"(["a"])",
            .max_depth = 1,
            .valid = true,
        },
        entry{
            .schema = R"({"not": {"type": "string", "items": true}})",
            .instance = "[1]",
            .valid = true,
        },
        entry{
            .schema = R"({"not": {"items": true, "type": "string"}})",
            .instance = "[1]",
            .valid = true,
        },
        entry{
            .schema = R"({"not": {"allOf": [{"items": true}, {"type": "string"}]}})",
            .instance = "[1]",
            .valid = true,
        },
        entry{
            .schema = R"({"not": {"allOf": [{"items": true}, {"type": "array"}]}})",
            .instance = "[1]",
            .place = "/not/allOf/0/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"not": {"anyOf": [{"items": true}, {"type": "string"}]}})",
            .instance = "[1]",
            .place = "/not/anyOf/0/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"not": {"anyOf": [{"items": true}, true]}})",
            .instance = "[1]",
        },
        entry{
            .schema = R"({"not": {"oneOf": [{"items": true}, true, true]}})",
            .instance = "[1]",
            .valid = true,
        },
        entry{
            .schema = R"({"not": {"if": {"items": true}, "else": false}})",
            .instance = "[1]",
            .place = "/not/if/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"not": {"contains": true}})",
            .instance = "[1]",
            .place = "/not/contains",
            .where = "/0",
        },
        entry{
            .schema = R"({"not": {"contains": {"items": true}}})",
            .instance = "[[], [1], 2]",
            .max_depth = 1,
        },
        entry{
            .schema = R"({"not": {"contains": {"type": "array", "items": true}}})",
            .instance = "[2, [1]]",
            .max_depth = 1,
            .place = "/not/contains/items",
            .where = "/1/0",
        },
        entry{
            .schema = R"({"not": {"not": {"items": true}}})",
            .instance = "[1]",
            .place = "/not/not/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"not": {"not": {"items": true, "type": "string"}}})",
            .instance = "[1]",
        },
        entry{
            .schema = R"({"anyOf": [{"type": "string"}, {"not": {"items": true}}]})",
            .instance = "[1]",
            .place = "/anyOf/1/not/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"not": {"properties": {"a": {"items": true}}}})",
            .instance = R"({"a": [1]})",
            .max_depth = 1,
            .place = "/not/properties/a/items",
            .where = "/a/0",
        },
        entry{
            .schema = R"({"not": {"propertyNames": {"maxLength": 9}}})",
            .instance = R"({"ab": 1})",
            .place = "/not/propertyNames",
            .where = "/ab",
        },
        entry{
            .schema = R"({"not": {"dependentSchemas": {"a": {"properties": {"a": true}}}}})",
            .instance = R"({"a": 1})",
            .place = "/not/dependentSchemas/a/properties",
            .where = "/a",
        },
        entry{
            .schema =
                R"({"not": {"allOf": [{"contains": {"items": true}}, {"items": {"items": true}}]}})",
            .instance = "[[1], []]",
            .max_depth = 1,
            .place = "/not/allOf/1/items/items",
            .where = "/0/0",
        },
        // `minContains: 0` asks nothing of the items, but the limit refuses them all the same
        entry{
            .schema = R"({"contains": true, "minContains": 0})",
            .instance = "[1]",
            .place = "/contains",
            .where = "/0",
        },
        entry{
            .schema = R"({"contains": true, "minContains": 0})",
            .instance = "[]",
            .valid = true,
        },
        entry{
            .schema = R"({"not": {"contains": true, "minContains": 0}})",
            .instance = "[1]",
            .place = "/not/contains",
            .where = "/0",
        },
        // a refusal in an alternative that another one makes good is not why the operand failed
        entry{
            .schema =
                R"({"not": {"allOf": [{"anyOf": [{"prefixItems": [true]}, true]}, {"items": true}]}})",
            .instance = "[1]",
            .place = "/not/allOf/1/items",
            .where = "/0",
        },
    };
    for (const entry& c : cases) {
        const auto schema = validator.compile(boost::json::parse(c.schema));
        const auto instance = boost::json::parse(c.instance);
        const js::validate_options options{.max_depth = c.max_depth};
        BOOST_TEST_EQ(schema->is_valid(instance, options), c.valid);
        const auto outcome = schema->validate(instance, options);
        BOOST_TEST_EQ(outcome->valid(), c.valid);
        BOOST_TEST_EQ(outcome->errors().empty(), c.valid);
        std::size_t limits = 0;
        for (const js::error& e : outcome->errors()) {
            if (e.kind() == js::error_kind::depth_limit) {
                ++limits;
                BOOST_TEST_EQ(e.keyword_location(), c.place);
                BOOST_TEST_EQ(e.instance_location(), c.where);
                BOOST_TEST_EQ(std::get<std::uint64_t>(e.details().value), c.max_depth);
            }
        }
        if (!BOOST_TEST_EQ(limits, c.place.empty() ? 0U : 1U)) {
            BOOST_TEST_EQ(c.schema, "");  // names the case
        }
    }
}

}  // namespace

int main() {
    errors_carry_their_places_and_details();
    the_two_modes_agree();
    a_failing_any_of_reports_every_alternative();
    nested_failing_alternatives_run_the_plan_at_most_twice();
    a_depth_error_names_its_place();
    the_depth_limit_reaches_through_not();
    reordered_members_keep_their_error_places();
    return boost::report_errors();
}
