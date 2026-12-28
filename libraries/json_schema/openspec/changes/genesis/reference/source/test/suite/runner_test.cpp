// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "runner.hpp"

#include "../require.hpp"

#include <webcpp/json_schema/validator/validator.hpp>

#include <optional>
#include <string_view>

namespace js = webcpp::json_schema;
namespace suite = webcpp::test::suite;

namespace {

void exact_refusals() {
    const suite::test_id id{
        .file = "optional/bignum.json",
        .case_description = "minimum integer comparison",
        .test_description = "comparison works for very negative numbers",
    };
    const suite::run_options normal{
        .root = {},
        .dialect = "draft7",
        .known_failures = {},
    };
    auto record = normal;
    record.record = true;
    const auto refused =
        js::detail::make_diagnostic(js::errc::invalid_number, "/minimum", "minimum");

    suite::ledger recorded;
    suite::note_refusal(recorded, record, id, refused);
    BOOST_TEST_EQ(recorded.unexpected, 0);
    webcpp::test::require(BOOST_TEST_EQ(recorded.recorded.size(), 1U));
    const auto expected = suite::read_known(recorded.recorded);
    if (!expected) {
        BOOST_ERROR("the recorded list is not read again");
        return;
    }
    suite::ledger run{.known = *expected, .seen = {}, .recorded = {}};
    suite::note_refusal(run, normal, id, refused);
    BOOST_TEST_EQ(run.matched, 1);
    BOOST_TEST_EQ(run.unexpected, 0);

    for (const auto& changed : {
             js::detail::make_diagnostic(js::errc::unknown_keyword, "/minimum", "minimum"),
             js::detail::make_diagnostic(js::errc::invalid_number, "/maximum", "minimum"),
             js::detail::make_diagnostic(js::errc::invalid_number, "/minimum", "maximum"),
         }) {
        suite::ledger changed_run{.known = *expected, .seen = {}, .recorded = {}};
        suite::note_refusal(changed_run, normal, id, changed);
        BOOST_TEST_EQ(changed_run.matched, 0);
        BOOST_TEST_EQ(changed_run.unexpected, 1);

        suite::ledger changed_record;
        suite::note_refusal(changed_record, record, id, changed);
        BOOST_TEST(changed_record.recorded.empty());
        BOOST_TEST_EQ(suite::report(changed_record, record), 1);
    }
    suite::ledger emitting;
    suite::note_refusal(emitting, record, id, refused, "emit_refusal");
    BOOST_TEST(emitting.recorded.empty());
    BOOST_TEST_EQ(emitting.unexpected, 1);

    suite::ledger stale{.known = *expected, .seen = {}, .recorded = {}};
    BOOST_TEST_EQ(suite::report(stale, normal), 1);
    stale.seen[id] = true;
    BOOST_TEST_EQ(suite::report(stale, normal), 1);

    auto duplicate = recorded.recorded;
    duplicate.push_back(recorded.recorded.front());
    BOOST_TEST(!suite::read_known(duplicate));
    auto& entry = recorded.recorded.front().as_object();
    entry.at("failure").as_object()["kind"] = "verdict";
    BOOST_TEST(!suite::read_known(recorded.recorded));
    entry.erase("failure");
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
               "basic report fails the output schema");

    const suite::test_id id{
        .file = "optional/cross-draft.json",
        .case_description = "refs to historic drafts are processed as historic drafts",
        .test_description = "first item not a string is valid",
    };
    auto fixture = test;
    fixture["description"] = id.test_description;
    const boost::json::object c{
        {"description", id.case_description},
        {"schema", true},
        {"tests", boost::json::array{fixture}},
    };
    const suite::expected_refusal expected{
        .code = js::errc::unknown_dialect,
        .where = "http://localhost:1234/draft2019-09/ignore-prefixItems.json#/$schema",
        .what = "https://json-schema.org/draft/2019-09/schema",
    };
    js::basic_registry<decltype(validator)::traits_type> registry;
    for (const bool recording : {false, true}) {
        const suite::run_options options{
            .root = {},
            .dialect = "draft2020-12",
            .known_failures = {},
            .record = recording,
        };
        suite::ledger run{.known = {{id, expected}}, .seen = {}, .recorded = {}};
        suite::run_case(validator, options, registry, id.file, c, &*rejected_output, run);
        BOOST_TEST_EQ(run.unexpected, 1);
        BOOST_TEST_EQ(run.matched, 0);
        BOOST_TEST(run.recorded.empty());
        BOOST_TEST_EQ(suite::report(run, options), 1);
    }
}

// Each dialect's list holds the exact refusals its reasons account for, and no other failure: a
// dialect is no reason.
void reasons_of_each_dialect() {
    const auto reason = [](std::string_view dialect, std::string_view file, std::string_view of,
                           std::string_view test, const js::diagnostic& error) {
        const suite::test_id id{
            .file = std::string(file),
            .case_description = std::string(of),
            .test_description = std::string(test),
        };
        return suite::recordable_reason(dialect, id, error, "compile_refusal");
    };
    const auto option = [](std::string_view name) {
        return js::detail::make_diagnostic(js::errc::invalid_keyword_value, "options", name);
    };
    const auto bound = js::detail::make_diagnostic(js::errc::invalid_number, "/minimum", "minimum");
    constexpr std::string_view integers = "minimum integer comparison";
    constexpr std::string_view negative = "comparison works for very negative numbers";
    for (const std::string_view dialect :
         {"draft2020-12", "draft2019-09", "draft7", "draft6", "draft4"}) {
        BOOST_TEST_EQ(
            reason(dialect, "optional/format/uri.json", "c", "t", option("format_assertion")), "");
        BOOST_TEST(reason(dialect, "optional/bignum.json", integers, negative, bound)
                       .starts_with("permanent: decimal64_t"));
        BOOST_TEST_EQ(reason(dialect, "type.json", "c", "t", bound), "");
        BOOST_TEST_EQ(
            reason(dialect, "optional/content.json", "c", "t", option("content_assertion")), "");
    }
}

// The one document of another dialect the 2020-12 suite reaches: 2019-09 leaves its `prefixItems`
// unknown, and 2020-12 would read it.
void a_document_of_another_dialect() {
    const suite::test_id id{
        .file = "optional/cross-draft.json",
        .case_description = "refs to historic drafts are processed as historic drafts",
        .test_description = "first item not a string is valid",
    };
    const auto reason = [&id](std::string_view dialect, std::string_view where,
                              std::string_view what, std::string_view kind) {
        return suite::recordable_reason(
            dialect, id, js::detail::make_diagnostic(js::errc::unrepresentable, where, what), kind);
    };
    constexpr std::string_view where = "/$defs/__resource0";
    BOOST_TEST(reason("draft2020-12", where, "prefixItems", "emit_refusal")
                   .starts_with("permanent while the emitter writes one dialect"));
    BOOST_TEST_EQ(reason("draft2020-12", where, "prefixItems", "compile_refusal"), "");
    BOOST_TEST_EQ(reason("draft2020-12", where, "items", "emit_refusal"), "");
    BOOST_TEST_EQ(reason("draft2020-12", "", "prefixItems", "emit_refusal"), "");
    BOOST_TEST_EQ(reason("draft7", where, "prefixItems", "emit_refusal"), "");
}

// The one schema of the 2020-12 suite whose vocabulary makes `format` assert.
void a_vocabulary_that_asserts() {
    const suite::test_id id{
        .file = "optional/format-assertion.json",
        .case_description = "schema that uses custom metaschema with format-assertion: true",
        .test_description = "format-assertion: true: valid string",
    };
    const auto reason = [&id](std::string_view dialect, std::string_view where,
                              std::string_view what, std::string_view kind) {
        return suite::recordable_reason(
            dialect, id, js::detail::make_diagnostic(js::errc::unrepresentable, where, what), kind);
    };
    BOOST_TEST(reason("draft2020-12", "", "format", "emit_refusal")
                   .starts_with("permanent until the IR names a resource's meta-schema"));
    BOOST_TEST_EQ(reason("draft2020-12", "", "format", "compile_refusal"), "");
    BOOST_TEST_EQ(reason("draft2020-12", "/a", "format", "emit_refusal"), "");
    BOOST_TEST_EQ(reason("draft2020-12", "", "type", "emit_refusal"), "");
    BOOST_TEST_EQ(reason("draft2019-09", "", "format", "emit_refusal"), "");
}

// The one case whose meta-schema leaves the validation vocabulary out, in the suites of the two
// dialects that have vocabularies.
void a_vocabulary_switched_off() {
    const suite::test_id id{
        .file = "vocabulary.json",
        .case_description = "schema that uses custom metaschema with with no validation vocabulary",
        .test_description = "no validation: valid number",
    };
    const auto reason = [&id](std::string_view dialect) {
        return suite::recordable_reason(
            dialect, id,
            js::detail::make_diagnostic(js::errc::unrepresentable, "/properties/numberProperty",
                                        "minimum"),
            "emit_refusal");
    };
    BOOST_TEST(reason("draft2020-12").starts_with("permanent until the IR names a resource's"));
    BOOST_TEST_EQ(reason("draft2019-09"), reason("draft2020-12"));
    BOOST_TEST_EQ(reason("draft7"), "");
}

// The draft 4 cases that mean the same in OpenAPI 3.0: the Schema Object's keywords, wherever a
// schema is, and references inside the schema alone.
void draft_4_cases_of_openapi() {
    const auto only = [](std::string_view schema) {
        return suite::schema_object_only(boost::json::parse(schema));
    };
    for (const std::string_view kept : {
             "{}",
             R"({"properties":{"definitions":{"type":"string"}},"additionalProperties":false})",
             R"({"allOf":[{"$ref":"#"}],"items":{"not":{"enum":[{"id":1}]}}})",
             R"({"maximum":3,"exclusiveMaximum":true,"default":{"$schema":1}})",
         }) {
        BOOST_TEST(only(kept));
    }
    for (const std::string_view left : {
             R"({"definitions":{}})",
             R"({"properties":{"a":{"patternProperties":{}}}})",
             R"({"items":[{}]})",
             R"({"type":["string","null"]})",
             R"({"not":{"type":"null"}})",
             R"({"anyOf":[{"id":"a"}]})",
             R"({"additionalProperties":{"dependencies":{}}})",
             R"({"$ref":"http://localhost:1234/draft4/integer.json"})",
         }) {
        BOOST_TEST(!only(left));
    }
}

// A case that names where its schema fails the meta-schema passes when it fails right there.
void openapi_refusals() {
    const js::validator validator;
    const auto outcome = [&](const boost::json::value& schema, std::string_view where) {
        suite::ledger l;
        suite::run_refusal(validator, {.root = {}, .dialect = "openapi3-0", .known_failures = {}},
                           "f.json", {{"description", "c"}, {"schema", schema}, {"refused", where}},
                           l);
        BOOST_TEST_EQ(l.seen.size(), 1U);
        BOOST_TEST_EQ(l.passed + l.unexpected, 1);
        return l.passed == 1;
    };
    BOOST_TEST(outcome(boost::json::parse(R"({"const":1})"), "/const"));
    BOOST_TEST(!outcome(boost::json::parse(R"({"const":1})"), "/other"));
    BOOST_TEST(!outcome(boost::json::parse(R"({"type":"string"})"), ""));
}

// A renderer that substitutes one report while the other formats still render normally.
struct changed_report {
    const js::outcome& outcome;
    js::output_format format;
    const boost::json::value& replacement;

    [[nodiscard]] bool valid() const { return outcome.valid(); }

    [[nodiscard]] js::result<boost::json::value> to_json(js::output_format requested) const {
        if (requested == format) {
            return boost::json::value(replacement);
        }
        return outcome.to_json(requested);
    }
};

struct changed_schema {
    changed_report report;

    [[nodiscard]] std::optional<changed_report> validate(
        const boost::json::value& /*data*/, const js::validate_options& /*options*/) const {
        return report;
    }
};

void malformed_reports_fail_even_under_a_permissive_schema() {
    const js::validator_for<js::draft2020_12> validator;
    const boost::json::value instance(1);
    const auto accepts_anything = validator.compile(boost::json::value(true));
    const auto rejects_instance = validator.compile(boost::json::value(false));
    webcpp::test::require(BOOST_TEST(accepts_anything && rejects_instance));
    const auto valid = accepts_anything->validate(instance, {.what = js::collect::everything});
    const auto invalid = rejects_instance->validate(instance, {.what = js::collect::everything});
    webcpp::test::require(BOOST_TEST(valid && invalid));

    using format = js::output_format;
    const auto check = [&](const js::outcome& outcome, format which, std::string_view replacement) {
        const auto value = boost::json::parse(replacement);
        const changed_schema schema{
            .report = {.outcome = outcome, .format = which, .replacement = value},
        };
        return suite::reports_of(schema, instance, outcome.valid(), *accepts_anything);
    };
    BOOST_TEST(check(*invalid, format::basic, R"({"valid": true})") ==
               "basic report at \"/valid\": does not match the expected verdict");
    BOOST_TEST(check(*invalid, format::basic, R"({"valid": false, "errors": "broken"})") ==
               "basic report at \"/errors\": expected an array");
    BOOST_TEST(check(*invalid, format::basic, R"({"valid": false, "errors": [{}]})") ==
               "basic report at \"/errors/0/valid\": expected a Boolean");
    BOOST_TEST(check(*invalid, format::detailed, R"({"valid": false})") ==
               "detailed report at \"/keywordLocation\": expected a location string");
    BOOST_TEST(check(*valid, format::verbose, R"({"valid": true})") ==
               "verbose report at \"/keywordLocation\": expected a location string");
    BOOST_TEST(check(*valid, format::verbose, R"({
        "valid": true,
        "keywordLocation": "",
        "absoluteKeywordLocation": "urn:webcpp:root#",
        "instanceLocation": "",
        "annotations": [{
            "valid": true,
            "keywordLocation": "/anyOf/0",
            "absoluteKeywordLocation": "urn:webcpp:root#/anyOf/0",
            "instanceLocation": "",
            "annotations": [{}]
        }]
    })") == "verbose report at \"/annotations/0/annotations/0/valid\": expected a Boolean");
}

// The round-trip mode: a schema the emitter refuses is a failure of its own kind, listed by it and
// matched only as that kind; one that is written and read again passes.
void round_trip_mode() {
    const js::validator_for<js::draft2020_12> validator;
    const suite::test_id id{
        .file = "vocabulary.json",
        .case_description = "schema that uses custom metaschema with with no validation vocabulary",
        .test_description = "applicator vocabulary still works",
    };
    suite::run_options normal;
    normal.dialect = "draft2020-12";
    auto record = normal;
    record.record = true;
    const auto refused = js::detail::make_diagnostic(js::errc::unrepresentable,
                                                     "/properties/numberProperty", "minimum");

    suite::ledger recorded;
    suite::note_refusal(recorded, record, id, refused, "emit_refusal");
    BOOST_TEST_EQ(recorded.unexpected, 0);
    webcpp::test::require(BOOST_TEST_EQ(recorded.recorded.size(), 1U));
    const auto expected = suite::read_known(recorded.recorded);
    if (!expected) {
        BOOST_ERROR("the recorded list is not read again");
        return;
    }
    BOOST_TEST_EQ(expected->at(id).kind, "emit_refusal");
    suite::ledger as_emit;
    as_emit.known = *expected;
    suite::note_refusal(as_emit, normal, id, refused, "emit_refusal");
    BOOST_TEST_EQ(as_emit.matched, 1);
    suite::ledger as_compile;
    as_compile.known = *expected;
    suite::note_refusal(as_compile, normal, id, refused);
    BOOST_TEST_EQ(as_compile.matched, 0);
    BOOST_TEST_EQ(as_compile.unexpected, 1);

    // a refusal elsewhere, of another keyword or of another kind, or of another test, is not the
    // one the reason accounts for
    const auto not_recorded = [&record](const suite::test_id& of, const js::diagnostic& error,
                                        std::string_view kind) {
        suite::ledger changed;
        suite::note_refusal(changed, record, of, error, kind);
        BOOST_TEST(changed.recorded.empty());
        BOOST_TEST_EQ(changed.unexpected, 1);
    };
    not_recorded(id,
                 js::detail::make_diagnostic(js::errc::unrepresentable, "/properties/a", "minimum"),
                 "emit_refusal");
    not_recorded(id,
                 js::detail::make_diagnostic(js::errc::unrepresentable,
                                             "/properties/numberProperty", "maximum"),
                 "emit_refusal");
    not_recorded(id, refused, "compile_refusal");
    suite::test_id another = id;
    another.test_description = "a test the suite adds";
    not_recorded(another, refused, "emit_refusal");

    const boost::json::object test{{"description", "t"}, {"data", 1}, {"valid", true}};
    const auto case_of = [&test](const boost::json::value& schema) {
        return boost::json::object{
            {"description", "case"},
            {"schema", schema},
            {"tests", boost::json::array{test}},
        };
    };
    js::basic_registry<decltype(validator)::traits_type> registry;
    // written and read again
    suite::run_options again = normal;
    again.round_trip = js::dialect::draft2020_12;
    suite::ledger passes;
    suite::run_case(validator, again, registry, "f.json",
                    case_of(boost::json::parse(R"({"type":"integer"})")), nullptr, passes);
    BOOST_TEST_EQ(passes.passed, 1);
    BOOST_TEST_EQ(passes.unexpected, 0);
    // a schema the target has no form for
    again.round_trip = js::dialect::draft7;
    suite::ledger refuses;
    suite::run_case(validator, again, registry, "f.json",
                    case_of(boost::json::parse(R"({"unevaluatedItems":false})")), nullptr, refuses);
    BOOST_TEST_EQ(refuses.passed, 0);
    BOOST_TEST_EQ(refuses.unexpected, 1);
}

// What a round trip finds: the reload refused, the graph changed, the verdict changed.
void round_trip_findings() {
    const js::validator_for<js::draft2020_12> validator;
    using options_type = js::validator_for<js::draft2020_12>::compile_options;
    const auto annotated = validator.compile(boost::json::parse(R"({"foo":1,"type":"string"})"));
    webcpp::test::require(BOOST_TEST(annotated.has_value()));

    const auto same =
        suite::round_trip(validator, *annotated, js::dialect::draft2020_12, options_type{});
    BOOST_TEST(same.why.empty());
    BOOST_TEST(same.reloaded.has_value());
    // the options of the reload read `foo` as ignored, which the first graph held as an annotation
    options_type ignoring;
    ignoring.unknown = js::unknown_keywords::ignore;
    const auto changed =
        suite::round_trip(validator, *annotated, js::dialect::draft2020_12, ignoring);
    BOOST_TEST_EQ(changed.why, "not equivalent");
    // a validator that reads 2020-12 only has no dialect to read draft 7 in
    const auto refused =
        suite::round_trip(validator, *annotated, js::dialect::draft7, options_type{});
    BOOST_TEST(refused.why.starts_with("reload refused"));
    BOOST_TEST(!refused.refused.has_value());

    const auto valid = validator.compile(boost::json::value(true));
    const auto invalid = validator.compile(boost::json::value(false));
    webcpp::test::require(BOOST_TEST(valid.has_value()));
    webcpp::test::require(BOOST_TEST(invalid.has_value()));
    BOOST_TEST(suite::same_verdict(*valid, *valid, boost::json::value(1)));
    BOOST_TEST(!suite::same_verdict(*valid, *invalid, boost::json::value(1)));
}

// A validator that loses the definitions of what it compiles, as an emitter that forgot to embed
// the documents a schema refers to would.
struct without_definitions {
    using compile_options = js::validator_for<js::draft2020_12>::compile_options;

    js::validator_for<js::draft2020_12> validator;

    [[nodiscard]] auto compile(const boost::json::value& schema,
                               const compile_options& options = {}) const {
        boost::json::object rest = schema.as_object();
        rest.erase("$defs");
        return validator.compile(rest, options);
    }
};

// The schema is read again alone: a document that only the registry of the first compile holds
// must have come with it.
void a_reload_has_no_registry() {
    const without_definitions losing;
    js::basic_registry<decltype(losing.validator)::traits_type> registry;
    webcpp::test::require(BOOST_TEST(
        registry.add("urn:ext", boost::json::parse(R"({"type":"integer"})")).has_value()));
    without_definitions::compile_options options;
    options.registry = &registry;
    const auto schema =
        losing.validator.compile(boost::json::parse(R"({"$ref":"urn:ext"})"), options);
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    const auto whole =
        suite::round_trip(losing.validator, *schema, js::dialect::draft2020_12, options);
    BOOST_TEST_EQ(whole.why, "");
    const auto lost = suite::round_trip(losing, *schema, js::dialect::draft2020_12, options);
    BOOST_TEST_EQ(lost.why, "reload refused: /$ref urn:ext");
}

// Only a reference into the components is moved, wherever it is.
void references_into_components() {
    boost::json::value schema = boost::json::parse(R"({
        "$ref": "#/components/schemas/a",
        "allOf": [{"not": {"$ref": "#/components/schemas/b"}}, {"$ref": "#/definitions/a"}],
        "properties": {"$ref": {"title": "#/components/schemas/c"}}
    })");
    suite::point_into(schema, "urn:u");
    BOOST_TEST_EQ(schema, boost::json::parse(R"({
        "$ref": "urn:u#/components/schemas/a",
        "allOf": [{"not": {"$ref": "urn:u#/components/schemas/b"}}, {"$ref": "#/definitions/a"}],
        "properties": {"$ref": {"title": "#/components/schemas/c"}}
    })"));
}

// OpenAPI 3.0 is read again with its components, and with nothing but them.
void a_reload_has_the_components() {
    const js::validator validator;
    const js::compile_options options{.default_dialect = js::dialect::openapi3_0};
    const auto schema = validator.compile(boost::json::parse(R"({
        "properties": {"child": {"$ref": "#"}, "names": {"type": "array"}},
        "additionalProperties": false
    })"),
                                          options);
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    const auto whole = suite::round_trip(validator, *schema, js::dialect::openapi3_0, options);
    BOOST_TEST_EQ(whole.why, "");
    if (!whole.reloaded || !*whole.reloaded) {
        BOOST_ERROR("the schema is not compiled again");
        return;
    }
    const js::schema& again = **whole.reloaded;
    BOOST_TEST(again.is_valid(boost::json::parse(R"({"child": {"names": []}})")));
    BOOST_TEST(!again.is_valid(boost::json::parse(R"({"child": {"a": []}})")));

    auto out = js::emit(schema->ir(), js::dialect::openapi3_0);
    webcpp::test::require(BOOST_TEST(out.has_value()));
    BOOST_TEST(!out->components.empty());
    out->components.clear();
    BOOST_TEST(!suite::reload(validator, *out, js::dialect::openapi3_0, options).has_value());
}

}  // namespace

int main() {
    exact_refusals();
    compiled_failures();
    reasons_of_each_dialect();
    a_document_of_another_dialect();
    a_vocabulary_that_asserts();
    a_vocabulary_switched_off();
    draft_4_cases_of_openapi();
    openapi_refusals();
    malformed_reports_fail_even_under_a_permissive_schema();
    round_trip_mode();
    round_trip_findings();
    a_reload_has_no_registry();
    references_into_components();
    a_reload_has_the_components();
    return boost::report_errors();
}
