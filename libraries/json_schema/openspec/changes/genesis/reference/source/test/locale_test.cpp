// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The Boost.Locale hook fills translated templates and falls back to English for missing
// translations or text that is not UTF-8.

#include <webcpp/json_schema.hpp>
#include <webcpp/json_schema/output/locale.hpp>

#include "mo.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/locale.hpp>
#include <boost/system/error_code.hpp>

#include <locale>
#include <string>
#include <string_view>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

// A pt_BR catalogue with distinct translations for two contexts that share a message ID.
// tag::catalogue[]
std::locale brazilian(const char* encoding = "UTF-8") {
    static const std::vector<char> catalogue = webcpp::test::mo({
        {
            std::string("type") + '\x04' + "Expected {expected} but found {received}.",
            "Esperado {expected}, encontrado {received}.",
        },
        {
            std::string("const_value") + '\x04' + "Expected {expected} but found {received}.",
            "Recebido {received}, esper\xC3\xA1vamos {expected}.",
        },
    });
    boost::locale::gnu_gettext::messages_info info;
    info.language = "pt";
    info.country = "BR";
    info.encoding = encoding;
    info.paths.emplace_back("/");
    info.domains.emplace_back("webcpp_json_schema");
    info.callback = [](const std::string&, const std::string&) { return catalogue; };
    return {std::locale::classic(), boost::locale::gnu_gettext::create_messages_facet<char>(info)};
}

// end::catalogue[]

// The message of the first error of kind, under hook.
std::string message_of(std::string_view schema, std::string_view instance, js::error_kind kind,
                       const js::locale_messages<>& hook) {
    const js::validator_for<js::draft2020_12> validator;
    const auto compiled = validator.compile(boost::json::parse(schema));
    const js::validate_options options{
        .messages = js::basic_message_hook<js::default_traits>(hook),
    };
    // the outcome refers to the instance, which outlives it
    const boost::json::value value = boost::json::parse(instance);
    const auto outcome = compiled->validate(value, options);
    for (const auto& e : outcome->errors()) {
        if (e.kind() == kind) {
            return std::string(outcome->message(e));
        }
    }
    return "no such error";
}

void a_translated_template_is_filled() {
    const js::locale_messages<> hook(brazilian());
    BOOST_TEST_EQ(message_of(R"({"properties": {"a": {"type": "string"}}})", R"({"a": 1})",
                             js::error_kind::type, hook),
                  "Esperado string, encontrado integer.");
}

void an_untranslated_template_stays_english() {
    const js::locale_messages<> hook(brazilian());
    BOOST_TEST_EQ(
        message_of(R"({"required": ["b"]})", R"({"a": 1})", js::error_kind::required, hook),
        "Required properties \"b\" are missing.");
}

void a_locale_without_the_domain_stays_english() {
    const js::locale_messages<> hook(std::locale::classic());
    BOOST_TEST_EQ(message_of(R"({"maxLength": 2})", R"("abcd")", js::error_kind::max_length, hook),
                  "Expected at most 2 characters but found 4.");
}

void message_and_report_use_utf8(const char* encoding, std::string_view expected) {
    const js::locale_messages<> hook(brazilian(encoding));
    const js::validator_for<js::draft2020_12> validator;
    const auto schema = validator.compile(boost::json::parse(R"({"const": "caf\u00e9"})"));
    if (!BOOST_TEST(schema.has_value())) {
        return;
    }
    const boost::json::value instance = boost::json::parse(R"("ch\u00e1")");
    const auto outcome =
        schema->validate(instance, {.messages = js::basic_message_hook<js::default_traits>(hook)});
    if (!BOOST_TEST(outcome.has_value()) || !BOOST_TEST_EQ(outcome->errors().size(), 1U)) {
        return;
    }
    BOOST_TEST_EQ(std::string(outcome->message(outcome->errors().front())), expected);
    const auto report = outcome->to_json(js::output_format::basic);
    if (!BOOST_TEST(report.has_value())) {
        return;
    }
    boost::system::error_code parse_error;
    const auto parsed = boost::json::parse(boost::json::serialize(*report), parse_error);
    if (BOOST_TEST(!parse_error)) {
        const auto& errors = parsed.at("errors").as_array();
        const auto& message = errors.front().at("error");
        BOOST_TEST_EQ(message.as_string(), expected);
    }
}

}  // namespace

int main() {
    a_translated_template_is_filled();
    an_untranslated_template_stays_english();
    a_locale_without_the_domain_stays_english();
    message_and_report_use_utf8("UTF-8",
                                "Recebido \"ch\xC3\xA1\", esper\xC3\xA1vamos \"caf\xC3\xA9\".");
    message_and_report_use_utf8("ISO-8859-1", "Expected \"caf\xC3\xA9\" but found \"ch\xC3\xA1\".");
    return boost::report_errors();
}
