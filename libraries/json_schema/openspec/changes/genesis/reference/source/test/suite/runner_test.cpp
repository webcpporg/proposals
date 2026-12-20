// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "runner.hpp"

#include "../require.hpp"

#include <webcpp/json_schema/validator/validator.hpp>

namespace js = webcpp::json_schema;
namespace suite = webcpp::test::suite;

namespace {

void exact_refusals() {
    const suite::test_id id{"optional/format/example.json", "case", "test"};
    const suite::run_options normal{.dialect = "draft2020-12"};
    auto record = normal;
    record.record = true;
    const auto refused =
        js::detail::make_diagnostic(js::errc::invalid_keyword_value, "options", "format_assertion");

    suite::ledger recorded;
    suite::note_refusal(recorded, record, id, refused);
    BOOST_TEST_EQ(recorded.unexpected, 0);
    webcpp::test::require(BOOST_TEST_EQ(recorded.recorded.size(), 1U));
    const auto expected = suite::read_known(recorded.recorded);
    webcpp::test::require(BOOST_TEST(expected.has_value()));
    suite::ledger run{.known = *expected};
    suite::note_refusal(run, normal, id, refused);
    BOOST_TEST_EQ(run.matched, 1);
    BOOST_TEST_EQ(run.unexpected, 0);

    for (const auto& changed : {
             js::detail::make_diagnostic(js::errc::unknown_keyword, "options", "format_assertion"),
             js::detail::make_diagnostic(js::errc::invalid_keyword_value, "/format",
                                         "format_assertion"),
             js::detail::make_diagnostic(js::errc::invalid_keyword_value, "options", "format"),
         }) {
        suite::ledger changed_run{.known = *expected};
        suite::note_refusal(changed_run, normal, id, changed);
        BOOST_TEST_EQ(changed_run.matched, 0);
        BOOST_TEST_EQ(changed_run.unexpected, 1);

        suite::ledger changed_record;
        suite::note_refusal(changed_record, record, id, changed);
        BOOST_TEST(changed_record.recorded.empty());
        BOOST_TEST_EQ(suite::report(changed_record, record), 1);
    }

    suite::ledger stale{.known = *expected};
    BOOST_TEST_EQ(suite::report(stale, normal), 1);
    stale.seen[id] = true;
    BOOST_TEST_EQ(suite::report(stale, normal), 1);

    auto duplicate = recorded.recorded;
    duplicate.push_back(recorded.recorded.front());
    BOOST_TEST(!suite::read_known(duplicate));
    recorded.recorded.front().as_object().at("failure").as_object()["kind"] = "verdict";
    BOOST_TEST(!suite::read_known(recorded.recorded));
    recorded.recorded.front().as_object().erase("failure");
    BOOST_TEST(!suite::read_known(recorded.recorded));
}

void compiled_failures() {
    const js::validator_for<js::draft2020_12> validator;
    const auto schema = validator.compile(boost::json::value(true));
    const auto rejected_output = validator.compile(boost::json::value(false));
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    webcpp::test::require(BOOST_TEST(rejected_output.has_value()));
    const boost::json::object test{{"description", "test"}, {"data", 1}, {"valid", false}};
    BOOST_TEST(suite::reports_of(*schema, test.at("data"), false, *schema) ==
               "collecting everything changes the outcome");
    BOOST_TEST(suite::check_test(*schema, test, &*schema) == "expected invalid");
    BOOST_TEST(suite::check_test(*schema, test, &*rejected_output) ==
               "a report fails the output schema");

    const suite::test_id id{"optional/cross-draft.json",
                            "refs to historic drafts are processed as historic drafts",
                            "first item not a string is valid"};
    auto fixture = test;
    fixture["description"] = id.test_description;
    const boost::json::object c{
        {"description", id.case_description},
        {"schema", true},
        {"tests", boost::json::array{fixture}},
    };
    const suite::expected_refusal expected{
        js::errc::unknown_dialect,
        "http://localhost:1234/draft2019-09/ignore-prefixItems.json#/$schema",
        "https://json-schema.org/draft/2019-09/schema",
    };
    js::basic_registry<typename decltype(validator)::traits_type> registry;
    for (const bool recording : {false, true}) {
        const suite::run_options options{.dialect = "draft2020-12", .record = recording};
        suite::ledger run{.known = {{id, expected}}};
        suite::run_case(validator, options, registry, id.file, c, &*rejected_output, run);
        BOOST_TEST_EQ(run.unexpected, 1);
        BOOST_TEST_EQ(run.matched, 0);
        BOOST_TEST(run.recorded.empty());
        BOOST_TEST_EQ(suite::report(run, options), 1);
    }
}

}  // namespace

int main() {
    exact_refusals();
    compiled_failures();
    return boost::report_errors();
}
