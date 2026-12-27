// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The English messages: one template per error kind, filled from the error, cut on a code point,
// and replaced whole by a hook.

#include <webcpp/json_schema.hpp>

#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <memory_resource>
#include <string>
#include <string_view>

namespace js = webcpp::json_schema;

namespace {

using namespace std::string_view_literals;

const js::validator_for<js::draft2020_12> validator;

boost::system::result<void> anything(const boost::json::value& /*v*/) {
    return {};
}

boost::system::result<bool> even(const js::user_call& call) {
    return call.instance.as_int64() % 2 == 0;
}

const std::array user_keywords{
    js::basic_user_keyword<js::default_traits>{
        .name = "x-even"sv,
        .check = anything,
        .validate = even,
    },
};

const std::array vocabularies{
    js::basic_vocabulary<js::default_traits>{
        .uri = "urn:even"sv,
        .keywords = user_keywords,
    },
};

std::string first_message(std::string_view schema, const boost::json::value& instance,
                          const js::validate_options& options = js::validate_options()) {
    const auto s = validator.compile(boost::json::parse(schema),
                                     {.format_assertion = true, .vocabularies = vocabularies});
    const auto outcome = s->validate(instance, options);
    return std::string(outcome->message(outcome->errors()[0]));
}

// A literal, not a std::string_view: a literal converts to boost::json::value as well.
std::string first_message(std::string_view schema, const char* instance) {
    return first_message(schema, boost::json::parse(instance));
}

void the_table_is_whole() {
    const auto table = js::detail::message_table();
    BOOST_TEST_EQ(table.size(), 45U);
    for (std::size_t i = 0; i < table.size(); ++i) {
        BOOST_TEST_EQ(static_cast<std::size_t>(table[i].kind), i + 1);  // error_kind order
        BOOST_TEST(table[i].text.ends_with('.'));
        // the .pot needs no escape
        BOOST_TEST(table[i].text.find_first_of("\"\\") == std::string_view::npos);
    }
}

void templates_are_filled() {
    BOOST_TEST_EQ(first_message(R"({"type": "string"})", "3"),
                  "Expected string but found integer.");
    BOOST_TEST_EQ(first_message(R"({"type": ["string", "null"]})", "1.5"),
                  "Expected string or null but found number.");
    BOOST_TEST_EQ(first_message(R"({"required": ["a", "b"]})", "{}"),
                  "Required properties \"a\", \"b\" are missing.");
    BOOST_TEST_EQ(first_message(R"({"maxLength": 2})", "\"abcd\""),
                  "Expected at most 2 characters but found 4.");
    BOOST_TEST_EQ(first_message(R"({"maxItems": 1})", "[1, 2]"),
                  "Expected an item count of at most 1, found 2.");
    BOOST_TEST_EQ(
        first_message(
            R"({"const": "a very long constant that goes on and on and on and on and on and on"})",
            "1"),
        "Expected \"a very long constant that goes on and on and on and on and o... but found 1.");
    BOOST_TEST_EQ(first_message(R"({"uniqueItems": true})", "[1, 2, 1]"),
                  "Expected unique items but items 0, 2 are equal.");
}

void content_has_its_own_message() {
    const auto s = validator.compile(boost::json::parse(R"({"contentEncoding": "base64"})"),
                                     {.content_assertion = true});
    webcpp::test::require(BOOST_TEST(s.has_value()));
    const auto outcome = s->validate(boost::json::value("!"));
    webcpp::test::require(BOOST_TEST(outcome.has_value() && !outcome->valid()));
    BOOST_TEST_EQ(std::string(outcome->message(outcome->errors()[0])),
                  "Expected content that decodes and matches its schema.");
}

// `1.0` is an integer but in draft 4, whose message must not find the type it asked for.
void the_received_type_is_never_the_expected_one() {
    const js::validator_for<js::draft4> draft4;
    const auto in_draft4 = [&](std::string_view schema, std::string_view instance) {
        const auto s = draft4.compile(boost::json::parse(schema));
        const auto outcome = s->validate(boost::json::parse(instance));
        return std::string(outcome->message(outcome->errors()[0]));
    };
    BOOST_TEST_EQ(in_draft4(R"({"type": "integer"})", "1.0"), "Expected integer but found number.");
    BOOST_TEST_EQ(in_draft4(R"({"type": ["null", "integer"]})", "1.0"),
                  "Expected null or integer but found number.");
    BOOST_TEST_EQ(in_draft4(R"({"type": "string"})", "1"), "Expected string but found integer.");
}

void a_cut_never_splits_a_code_point() {
    std::string dragons = "\"";
    for (int i = 0; i < 30; ++i) {
        dragons += "\xF0\x9F\x90\xB2";
    }
    dragons += '"';
    const std::string message = first_message(R"({"const": 1})", dragons.c_str());
    BOOST_TEST(message.find("\xF0\x9F\x90...") == std::string::npos);
    // the last whole dragon, then the ellipsis
    BOOST_TEST(message.find("\xB2...") != std::string::npos);
}

void a_hook_replaces_the_templates() {
    auto hook = [](const js::error& e, std::pmr::string& out) {
        out = "kind ";
        out += std::to_string(static_cast<int>(e.kind()));
    };
    const js::validate_options options{
        .messages = js::basic_message_hook<js::default_traits>(hook),
    };
    BOOST_TEST_EQ(first_message(R"({"type": "string"})", boost::json::value(3), options), "kind 2");
}

struct golden {
    const char* schema;
    const char* instance;
    const char* message;
};

// The message of each kind a 2020-12 schema raises where it fails: the outcome's first error.
void a_golden_per_kind_first() {
    constexpr auto first = std::to_array<golden>({
        {.schema = "false", .instance = "1", .message = "No value is allowed here."},
        {
            .schema = R"({"enum": [1, 2]})",
            .instance = "3",
            .message = "Expected one of [1,2] but found 3.",
        },
        {.schema = R"({"const": 1})", .instance = "2", .message = "Expected 1 but found 2."},
        {
            .schema = R"({"multipleOf": 2})",
            .instance = "3",
            .message = "Expected a multiple of 2 but found 3.",
        },
        {
            .schema = R"({"maximum": 2})",
            .instance = "3",
            .message = "Expected at most 2 but found 3.",
        },
        {
            .schema = R"({"exclusiveMaximum": 2})",
            .instance = "2",
            .message = "Expected less than 2 but found 2.",
        },
        {
            .schema = R"({"minimum": 2})",
            .instance = "1",
            .message = "Expected at least 2 but found 1.",
        },
        {
            .schema = R"({"exclusiveMinimum": 2})",
            .instance = "2",
            .message = "Expected more than 2 but found 2.",
        },
        {
            .schema = R"({"minLength": 2})",
            .instance = "\"a\"",
            .message = "Expected a length of at least 2, found 1.",
        },
        {
            .schema = R"({"pattern": "^a"})",
            .instance = "\"b\"",
            .message = R"(Expected a string matching "^a" but found "b".)",
        },
        {
            .schema = R"({"pattern": "^(\\w+\\s?)*$"})",
            .instance = "\"A long sentence of words that ends badly!\"",
            .message = "The pattern \"^(\\\\w+\\\\s?)*$\" is too costly to match against \"A long "
                       "sentence of words that ends badly!\".",
        },
        {
            .schema = R"({"format": "email"})",
            .instance = "\"nope\"",
            .message = R"(Expected a string of format "email" but found "nope".)",
        },
        {
            .schema = R"({"x-even": true})",
            .instance = "3",
            .message = "Expected the value to satisfy x-even.",
        },
        {
            .schema = R"({"minItems": 2})",
            .instance = "[1]",
            .message = "Expected an item count of at least 2, found 1.",
        },
        {
            .schema = R"({"uniqueItems": true})",
            .instance = "[1, 1]",
            .message = "Expected unique items but items 0, 1 are equal.",
        },
        {
            .schema = R"({"contains": {"const": 1}})",
            .instance = "[2]",
            .message = "Expected an item matching the contains schema but found none.",
        },
        {
            .schema = R"({"contains": true, "minContains": 2})",
            .instance = "[1]",
            .message = "Expected a match count of at least 2, found 1.",
        },
        {
            .schema = R"({"contains": true, "maxContains": 1})",
            .instance = "[1, 2]",
            .message = "Expected a match count of at most 1, found 2.",
        },
        {
            .schema = R"({"maxProperties": 0})",
            .instance = R"({"a": 1})",
            .message = "Expected a property count of at most 0, found 1.",
        },
        {
            .schema = R"({"minProperties": 1})",
            .instance = "{}",
            .message = "Expected a property count of at least 1, found 0.",
        },
        {
            .schema = R"({"dependentRequired": {"a": ["b"]}})",
            .instance = R"({"a": 1})",
            .message = "Required properties \"b\" are missing.",
        },
        {
            .schema = R"({"not": true})",
            .instance = "1",
            .message = "Expected the value not to match the not schema.",
        },
        {
            .schema = R"({"oneOf": [true, true]})",
            .instance = "1",
            .message = "Expected the value to match exactly one oneOf schema; matching: 0, 1.",
        },
    });
    for (const golden& g : first) {
        BOOST_TEST_EQ(first_message(g.schema, g.instance), std::string(g.message));
    }
}

// The message of each applicator's own error, which the outcome lists last.
void a_golden_per_kind_own() {
    constexpr auto own = std::to_array<golden>({
        {
            .schema = R"({"properties": {"a": false}})",
            .instance = R"({"a": 1})",
            .message = "Properties \"a\" do not match their schemas.",
        },
        {
            .schema = R"({"patternProperties": {"^a": false}})",
            .instance = R"({"ab": 1})",
            .message = "Properties \"ab\" do not match the schemas of their patterns.",
        },
        {
            .schema = R"({"additionalProperties": false})",
            .instance = R"({"x": 1})",
            .message = "Additional properties \"x\" are not allowed.",
        },
        {
            .schema = R"({"propertyNames": {"maxLength": 1}})",
            .instance = R"({"ab": 1})",
            .message = "Property names \"ab\" do not match the propertyNames schema.",
        },
        {
            .schema = R"({"dependentSchemas": {"a": false}})",
            .instance = R"({"a": 1})",
            .message = "The schemas required by properties \"a\" do not match.",
        },
        {
            .schema = R"({"prefixItems": [false]})",
            .instance = "[1]",
            .message = "Expected the first items to match their schemas; failing: 1.",
        },
        {
            .schema = R"({"items": false})",
            .instance = "[1, 2]",
            .message = "Expected every item to match the items schema; failing: 2.",
        },
        {
            .schema = R"({"unevaluatedItems": false})",
            .instance = "[1]",
            .message = "Unevaluated items are not allowed; found: 1.",
        },
        {
            .schema = R"({"unevaluatedProperties": false})",
            .instance = R"({"u": 1})",
            .message = "Unevaluated properties \"u\" are not allowed.",
        },
        {
            .schema = R"({"allOf": [false]})",
            .instance = "1",
            .message = "Expected the value to match every allOf schema.",
        },
        {
            .schema = R"({"anyOf": [false]})",
            .instance = "1",
            .message = "Expected the value to match at least one anyOf schema.",
        },
        {
            .schema = R"({"if": true, "then": false})",
            .instance = "1",
            .message = "Expected the value to match the schema its if selects.",
        },
        {
            .schema = R"({"$defs": {"s": false}, "$ref": "#/$defs/s"})",
            .instance = "1",
            .message = "Expected the value to match the referenced schema \"#/$defs/s\".",
        },
    });
    for (const golden& g : own) {
        const auto schema = validator.compile(boost::json::parse(g.schema));
        const boost::json::value instance = boost::json::parse(g.instance);
        const auto outcome = schema->validate(instance);
        BOOST_TEST_EQ(std::string(outcome->message(outcome->errors().back())),
                      std::string(g.message));
    }
}

// The limit's message: an instance deeper than max_depth.
void a_golden_for_the_depth_limit() {
    const auto deep = validator.compile(boost::json::parse(R"({"items": {"items": true}})"));
    const boost::json::value instance = boost::json::parse("[[1]]");
    const auto limited = deep->validate(instance, {.max_depth = 1});
    BOOST_TEST_EQ(std::string(limited->message(limited->errors()[0])),
                  "The value nests deeper than the limit of 1.");
}

// What a pattern is not given: the message does not repeat the text, which is not UTF-8.
void a_golden_for_a_text_that_is_not_utf8() {
    const auto schema = validator.compile(boost::json::parse(R"({"pattern": "a"})"));
    const boost::json::value instance("a\xF0");
    const auto outcome = schema->validate(instance);
    BOOST_TEST_EQ(std::string(outcome->message(outcome->errors()[0])),
                  "The value holds text that is not UTF-8, which no pattern can search.");
}
}  // namespace

int main() {
    the_table_is_whole();
    templates_are_filled();
    content_has_its_own_message();
    the_received_type_is_never_the_expected_one();
    a_cut_never_splits_a_code_point();
    a_hook_replaces_the_templates();
    a_golden_per_kind_first();
    a_golden_per_kind_own();
    a_golden_for_the_depth_limit();
    a_golden_for_a_text_that_is_not_utf8();
    return boost::report_errors();
}
