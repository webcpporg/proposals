// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The Boost.Locale hook: a template the catalogue translates, its parameters filled; one it does
// not, in English.

#include <webcpp/json_schema.hpp>
#include <webcpp/json_schema/output/locale.hpp>

#include "mo.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/locale.hpp>

#include <locale>
#include <string>
#include <string_view>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

// A pt_BR catalogue of the domain webcpp_json_schema that translates one template, type's, in its
// context, with its two parameters.
std::locale brazilian() {
    // tag::catalogue[]
    static const std::vector<char> catalogue = webcpp::test::mo({
        {
            std::string("type") + '\x04' + "Expected {expected} but found {received}.",
            "Esperado {expected}, encontrado {received}.",
        },
    });
    boost::locale::gnu_gettext::messages_info info;
    info.language = "pt";
    info.country = "BR";
    info.encoding = "UTF-8";
    info.paths.emplace_back("/");
    info.domains.emplace_back("webcpp_json_schema");
    info.callback = [](const std::string&, const std::string&) { return catalogue; };
    return {std::locale::classic(), boost::locale::gnu_gettext::create_messages_facet<char>(info)};
    // end::catalogue[]
}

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

}  // namespace

int main() {
    a_translated_template_is_filled();
    an_untranslated_template_stays_english();
    a_locale_without_the_domain_stays_english();
    return boost::report_errors();
}
