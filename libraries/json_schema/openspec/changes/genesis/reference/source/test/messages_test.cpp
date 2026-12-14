// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The English messages: one template per error kind, filled from the error, cut on a code point,
// and replaced whole by a hook.

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <cstddef>
#include <memory_resource>
#include <string>
#include <string_view>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

std::string first_message(std::string_view schema, const boost::json::value& instance,
                          const js::validate_options& options = js::validate_options()) {
    const auto s = validator.compile(boost::json::parse(schema));
    const auto outcome = s->validate(instance, options);
    return std::string(outcome->message(outcome->errors()[0]));
}

// A literal, not a std::string_view: a literal converts to boost::json::value as well.
std::string first_message(std::string_view schema, const char* instance) {
    return first_message(schema, boost::json::parse(instance));
}

void the_table_is_whole() {
    const auto table = js::detail::message_table();
    BOOST_TEST_EQ(table.size(), 43U);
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

}  // namespace

int main() {
    the_table_is_whole();
    templates_are_filled();
    a_cut_never_splits_a_code_point();
    a_hook_replaces_the_templates();
    return boost::report_errors();
}
