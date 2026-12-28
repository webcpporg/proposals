// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// validate: the errors with their places and details, the two modes agreeing, the plan run at
// most twice (sink.hpp, P4), a depth error's place, the depth limit inside `not`, and a text that
// is not UTF-8.

#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/parse_options.hpp>
#include <boost/json/value.hpp>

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
    // The square of the depth, which the errors' locations take to write, and not 2^64.
    BOOST_TEST(outcome->state().steps < std::uint64_t{16} * 65 * 65);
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

// A validation that reaches the depth limit or a pattern's step budget is invalid, wherever it
// does, and says so with the limit's error; one decided before it, in the order `is_valid` takes,
// is not touched. The two modes agree on each, and the document that a limit refused may be valid
// with a higher one.
void a_limit_rejects_the_document() {
    struct entry {
        std::string_view schema;
        std::string_view instance;
        std::size_t max_depth = 0;
        std::size_t budget = 0;
        bool valid = false;
        std::string_view place{};  // the keyword location of the limit's error
        std::string_view where{};  // its instance location
    };

    const std::array cases{
        // a limit under `not`
        entry{
            .schema = R"({"not": {"items": {"type": "integer"}}})",
            .instance = R"([1])",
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
            .schema = R"({"not": {"not": {"items": true}}})",
            .instance = R"([1])",
            .place = "/not/not/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"not": {"pattern": "a$"}})",
            .instance = R"("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa")",
            .max_depth = 64,
            .budget = 20,
            .place = "/not/pattern",
            .where = "",
        },
        entry{
            .schema = R"({"not": {"patternProperties": {"a$": true}}})",
            .instance = R"({"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa": 1})",
            .max_depth = 64,
            .budget = 20,
            .place = "/not/patternProperties",
            .where = "",
        },
        entry{
            .schema = R"({"not": {"propertyNames": {"maxLength": 9}}})",
            .instance = R"({"ab": 1})",
            .place = "/not/propertyNames",
            .where = "/ab",
        },
        // a limit in an alternative, also when another one passes after it
        entry{
            .schema = R"({"oneOf": [{"type": "array"}, {"items": {"type": "integer"}}]})",
            .instance = R"([1])",
            .place = "/oneOf/1/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"anyOf": [{"items": {"type": "integer"}}, {"type": "array"}]})",
            .instance = R"([1])",
            .place = "/anyOf/0/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"anyOf": [{"items": {"type": "integer"}}, {"type": "string"}]})",
            .instance = R"([1])",
            .place = "/anyOf/0/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"oneOf": [{"type": "string"}, {"pattern": "a$"}]})",
            .instance = R"("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa")",
            .max_depth = 64,
            .budget = 20,
            .place = "/oneOf/1/pattern",
            .where = "",
        },
        // a limit in a condition
        entry{
            .schema = R"({"if": {"items": {"type": "integer"}}, "then": {"maxItems": 0}})",
            .instance = R"([1])",
            .place = "/if/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"if": {"items": {"type": "integer"}}})",
            .instance = R"([1])",
            .place = "/if/items",
            .where = "/0",
        },
        entry{
            .schema = R"({"if": {"pattern": "a$"}, "then": false})",
            .instance = R"("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa")",
            .max_depth = 64,
            .budget = 20,
            .place = "/if/pattern",
            .where = "",
        },
        // a limit in an item `contains` counts
        entry{
            .schema = R"({"contains": {"items": true}, "maxContains": 1})",
            .instance = R"([[], [1]])",
            .max_depth = 1,
            .place = "/contains/items",
            .where = "/1/0",
        },
        entry{
            .schema = R"({"contains": true})",
            .instance = R"([1])",
            .place = "/contains",
            .where = "/0",
        },
        entry{
            .schema = R"({"contains": {"pattern": "a$"}, "minContains": 0, "maxContains": 0})",
            .instance = R"(["aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"])",
            .max_depth = 64,
            .budget = 20,
            .place = "/contains/pattern",
            .where = "/0",
        },
        // decided before the limit: the document holds whatever the limit hides
        entry{
            .schema = R"({"anyOf": [{"type": "array"}, {"items": {"type": "integer"}}]})",
            .instance = R"([1])",
            .valid = true,
        },
        entry{
            .schema = R"({"not": {"type": "string", "items": true}})",
            .instance = R"([1])",
            .valid = true,
        },
        entry{
            .schema = R"({"not": {"oneOf": [true, true, {"items": true}]}})",
            .instance = R"([1])",
            .valid = true,
        },
        entry{
            .schema = R"({"contains": true, "minContains": 0})",
            .instance = R"([1])",
            .valid = true,
        },
        entry{
            .schema = R"({"contains": {"items": true}})",
            .instance = R"([[], [1]])",
            .max_depth = 1,
            .valid = true,
        },
    };
    for (const entry& c : cases) {
        const auto schema = validator.compile(boost::json::parse(c.schema),
                                              js::compile_options{.regex_step_budget = c.budget});
        const auto instance = boost::json::parse(c.instance);
        const js::validate_options options{.max_depth = c.max_depth};
        bool as_expected = BOOST_TEST_EQ(schema->is_valid(instance, options), c.valid);
        const auto outcome = schema->validate(instance, options);
        as_expected = BOOST_TEST_EQ(outcome->valid(), c.valid) && as_expected;
        as_expected = BOOST_TEST_EQ(outcome->errors().empty(), c.valid) && as_expected;
        std::size_t limits = 0;
        for (const js::error& e : outcome->errors()) {
            const bool depth = e.kind() == js::error_kind::depth_limit;
            if (depth || e.kind() == js::error_kind::pattern_limit) {
                ++limits;
                BOOST_TEST_EQ(depth, c.budget == 0);
                BOOST_TEST_EQ(e.keyword_location(), c.place);
                BOOST_TEST_EQ(e.instance_location(), c.where);
                if (depth) {
                    BOOST_TEST_EQ(std::get<std::uint64_t>(e.details().value), c.max_depth);
                }
            }
        }
        as_expected = BOOST_TEST_EQ(limits, c.valid ? 0U : 1U) && as_expected;
        if (!as_expected) {
            BOOST_TEST_EQ(c.schema, "");  // names the case
        }
    }
}

// The caller raises the limit that refused a document, and it is judged on its content.
void a_raised_limit_judges_the_document() {
    const auto one = validator.compile(
        boost::json::parse(R"({"oneOf": [{"type": "array"}, {"items": {"type": "integer"}}]})"));
    const auto passing = boost::json::parse(R"(["a"])");
    const auto failing = boost::json::parse("[1]");
    BOOST_TEST(!one->validate(passing, {.max_depth = 0})->valid());
    BOOST_TEST(one->validate(passing, {.max_depth = 1})->valid());
    const auto judged = one->validate(failing, {.max_depth = 1});
    BOOST_TEST(!judged->valid());
    BOOST_TEST(judged->errors()[0].kind() == js::error_kind::one_of);

    const auto text = boost::json::value(std::string(40, 'a'));
    const auto pattern = boost::json::parse(R"({"pattern": "a$"})");
    BOOST_TEST(!validator.compile(pattern, {.regex_step_budget = 20})->validate(text)->valid());
    BOOST_TEST(validator.compile(pattern)->validate(text)->valid());
}

// A string or a name that is not UTF-8, which a program may build and a parser may be told to let
// through, is never given to a pattern: it could read past the text's end. It rejects the instance
// wherever a pattern asks for it, as a limit does, and nowhere else.
void a_text_that_is_not_utf8_rejects_the_document() {
    const std::string cut = std::string(63, 'a') + "\xF0";
    const boost::json::value text(cut);
    boost::json::value name;
    name.emplace_object()[cut] = 1;
    const boost::json::value list(boost::json::array{text});

    struct entry {
        std::string_view schema;
        const boost::json::value& instance;
        std::string_view place;  // the keyword location of the error; empty for a valid instance
    };

    const auto cases = std::to_array<entry>({
        {R"({"pattern": "b$"})", text, "/pattern"},
        {R"({"pattern": "a"})", text, "/pattern"},
        {R"({"not": {"pattern": "b$"}})", text, "/not/pattern"},
        {R"({"anyOf": [{"pattern": "b$"}, {"type": "string"}]})", text, "/anyOf/0/pattern"},
        {R"({"oneOf": [true, {"pattern": "b$"}]})", text, "/oneOf/1/pattern"},
        {R"({"if": {"pattern": "b$"}, "then": false})", text, "/if/pattern"},
        {R"({"contains": {"pattern": "b$"}, "minContains": 0, "maxContains": 0})", list,
         "/contains/pattern"},
        {R"({"propertyNames": {"pattern": "a"}})", name, "/propertyNames/pattern"},
        {R"({"patternProperties": {"b$": false, "a": true}})", name, "/patternProperties"},
        {R"({"not": {"patternProperties": {"b$": true}}})", name, "/not/patternProperties"},
        {R"({"patternProperties": {"b$": true}, "additionalProperties": false,
             "unevaluatedProperties": false})",
         name, "/patternProperties"},
        // where no pattern asks for the text, or only one that is_valid does not reach
        {R"({"anyOf": [{"type": "string"}, {"pattern": "b$"}]})", text, ""},
        {R"({"contains": {"pattern": "b$"}, "minContains": 0})", list, ""},
        {R"({"maxLength": 64, "type": "string"})", text, ""},
        {R"({"pattern": "b$"})", name, ""},
        {R"({"additionalProperties": true, "propertyNames": {"maxLength": 64}})", name, ""},
    });
    for (const entry& c : cases) {
        const auto schema = validator.compile(boost::json::parse(c.schema));
        const bool valid = c.place.empty();
        bool as_expected = BOOST_TEST_EQ(schema->is_valid(c.instance), valid);
        for (const auto what : {js::collect::errors, js::collect::everything}) {
            const auto outcome = schema->validate(c.instance, {.what = what});
            as_expected = BOOST_TEST_EQ(outcome->valid(), valid) && as_expected;
            std::size_t found = 0;
            for (const js::error& e : outcome->errors()) {
                if (e.kind() == js::error_kind::invalid_utf8) {
                    ++found;
                    BOOST_TEST_EQ(e.keyword_location(), c.place);
                }
                BOOST_TEST(e.kind() != js::error_kind::pattern_limit);
                BOOST_TEST(e.kind() != js::error_kind::additional_properties);
                BOOST_TEST(e.kind() != js::error_kind::unevaluated_properties);
            }
            as_expected = BOOST_TEST_EQ(found, valid ? 0U : 1U) && as_expected;
        }
        if (!as_expected) {
            BOOST_TEST_EQ(c.schema, "");  // names the case
        }
    }
}

// Every way for a text not to be UTF-8, at its end, its start and alone, where a lookbehind steps
// back over its first bytes; and one that is.
void every_text_that_is_not_utf8_is_refused() {
    const auto schema =
        validator.compile(boost::json::parse(R"({"not": {"pattern": "(?<=x)b$"}})"));
    for (const std::string_view bad : {"\xF0", "\xF0\x9F", "\xF0\x9F\x90", "\xE2\x82", "\xC3",
                                       "\x80", "\xBF\xBF", "\xFF", "\xC0\xAF", "\xED\xA0\x80"}) {
        for (const std::string& text :
             {std::string(bad), std::string(40, 'a').append(bad), std::string(bad) + "b"}) {
            const boost::json::value instance(text);
            BOOST_TEST(!schema->is_valid(instance));
            const auto outcome = schema->validate(instance);
            BOOST_TEST(!outcome->valid());
            BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::invalid_utf8);
        }
    }
    BOOST_TEST(schema->is_valid(boost::json::value("\xF0\x9F\x90\xB2")));
}

// The error of a keyword names a member once, however many of its schemas the member fails.
void a_member_is_named_once() {
    const auto schema = validator.compile(boost::json::parse(R"({
        "properties": {"ab": false},
        "patternProperties": {"a": false, "b": true, "^a": false, "b$": false}
    })"));
    for (const js::collect what : {js::collect::errors, js::collect::everything}) {
        const auto outcome =
            schema->validate(boost::json::parse(R"({"ab": 1, "b": 2, "ac": 3})"), {.what = what});
        std::string named;
        for (const js::error& e : outcome->errors()) {
            if (const auto* const names =
                    std::get_if<std::span<const std::string_view>>(&e.details().value)) {
                named += e.kind() == js::error_kind::properties ? "properties:" : "patterns:";
                for (const std::string_view name : *names) {
                    named += " " + std::string(name);
                }
                named += ";";
            }
        }
        BOOST_TEST_EQ(named, "properties: ab;patterns: ab b ac;");
    }
}

}  // namespace

int main() {
    errors_carry_their_places_and_details();
    the_two_modes_agree();
    a_failing_any_of_reports_every_alternative();
    nested_failing_alternatives_run_the_plan_at_most_twice();
    a_depth_error_names_its_place();
    a_limit_rejects_the_document();
    a_raised_limit_judges_the_document();
    a_text_that_is_not_utf8_rejects_the_document();
    every_text_that_is_not_utf8_is_refused();
    reordered_members_keep_their_error_places();
    a_member_is_named_once();
    return boost::report_errors();
}
