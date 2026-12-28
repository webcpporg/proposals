// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// User vocabularies: where a keyword of one is read and where it is not, what its functions are
// asked, what an instance that fails it says, and what an error of its own does.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"
#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/monotonic_resource.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/value.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

using namespace std::string_view_literals;

using keyword = js::basic_user_keyword<js::default_traits>;
using vocabulary = js::basic_vocabulary<js::default_traits>;

const js::validator validator;

// The error of a keyword's own that the tests look for: no code of json_schema's.
boost::system::error_code own_error() {
    return boost::system::errc::make_error_code(boost::system::errc::operation_not_permitted);
}

boost::system::result<void> an_integer(const boost::json::value& v) {
    if (v.is_int64()) {
        return {};
    }
    return own_error();
}

boost::system::result<void> anything(const boost::json::value& /*v*/) {
    return {};
}

// Whether the instance is a multiple of the value; 13 is an error, and no answer.
boost::system::result<bool> divisible(const js::user_call& call) {
    const auto number = call.instance.try_to_number<std::int64_t>();
    if (!number || *number == 13) {
        return own_error();
    }
    return *number % call.value.as_int64() == 0;
}

boost::system::result<bool> passes(const js::user_call& /*call*/) {
    return true;
}

boost::system::result<bool> fails(const js::user_call& /*call*/) {
    return false;
}

boost::system::result<bool> errs(const js::user_call& /*call*/) {
    return own_error();
}

constexpr js::ir::type_set integers{js::ir::type_set::integer};

const std::array divisible_by{
    keyword{
        .name = "x-divisibleBy"sv,
        .check = an_integer,
        .validate = divisible,
        .applies_to = integers,
        .annotates = true,
    },
};

const std::array always{vocabulary{.uri = "urn:example:vocab"sv, .keywords = divisible_by}};

const std::array when_declared{
    vocabulary{
        .uri = "urn:example:vocab"sv,
        .keywords = divisible_by,
        .active = js::activation::when_declared,
    },
};

// What a load or a compile refuses, as `<code> <where> <what>`; "" for what it takes.
template <class Result>
std::string refusal(const Result& r) {
    if (r.has_value()) {
        return "";
    }
    return r.error().code.message() + " | " + std::string(r.error().where) + " | " +
           std::string(r.error().what);
}

std::string refusal_of(js::errc code, std::string_view where, std::string_view what) {
    return make_error_code(code).message() + " | " + std::string(where) + " | " + std::string(what);
}

js::schema compiled(std::string_view text, const js::compile_options& options) {
    auto schema = validator.compile(boost::json::parse(text), options);
    if (!schema) {
        BOOST_LIGHTWEIGHT_TEST_OSTREAM << text << ": " << refusal(schema) << '\n';
    }
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    return *std::move(schema);
}

// The verdict on `instance`, which `is_valid` and `validate` agree on: "valid", "invalid", or
// "error" for a keyword's own.
std::string verdict(const js::schema& s, const boost::json::value& instance) {
    const auto outcome = s.validate(instance);
    const bool holds = s.is_valid(instance);
    if (!outcome) {
        BOOST_TEST(outcome.error().code == own_error());
        BOOST_TEST(!holds);
        return "error";
    }
    BOOST_TEST_EQ(outcome->valid(), holds);
    return holds ? "valid" : "invalid";
}

std::string verdict(std::string_view schema, std::string_view instance,
                    const js::compile_options& options = {.vocabularies = always}) {
    return verdict(compiled(schema, options), boost::json::parse(instance));
}

// It decides the values of its types, and any other passes; an integer is one by its value.
void a_keyword_of_ones_own() {
    const std::string_view text = R"({"x-divisibleBy": 3})";
    BOOST_TEST_EQ(verdict(text, "9"), "valid");
    BOOST_TEST_EQ(verdict(text, "10"), "invalid");
    BOOST_TEST_EQ(verdict(text, "9.0"), "valid");
    BOOST_TEST_EQ(verdict(text, "10.0"), "invalid");
    for (const std::string_view other : {"10.5", "\"text\"", "null", "true", "[10]", "{}"}) {
        BOOST_TEST_EQ(verdict(text, other), "valid");
    }
    // Without the vocabulary it is an unknown keyword.
    BOOST_TEST_EQ(verdict(text, "10", {}), "valid");
}

// Every type of a set, and no other, is asked.
void the_types_it_applies_to() {
    using types = js::ir::type_set;

    struct type_case {
        std::uint8_t type;
        std::string_view instance;
    };

    const std::array cases{
        type_case{.type = types::null, .instance = "null"},
        type_case{.type = types::boolean, .instance = "true"},
        type_case{.type = types::object, .instance = "{}"},
        type_case{.type = types::array, .instance = "[]"},
        type_case{.type = types::string, .instance = "\"\""},
        type_case{.type = types::number, .instance = "1.5"},
    };
    for (const type_case& applies : cases) {
        const std::array never{
            keyword{
                .name = "never",
                .check = anything,
                .validate = fails,
                .applies_to = types{applies.type},
            },
        };
        const std::array v{vocabulary{.uri = "urn:never", .keywords = never}};
        const js::schema s = compiled(R"({"never": 1})", {.vocabularies = v});
        for (const type_case& c : cases) {
            BOOST_TEST_EQ(verdict(s, boost::json::parse(c.instance)),
                          c.type == applies.type ? "invalid" : "valid");
        }
    }
    const std::array never{keyword{.name = "never", .check = anything, .validate = fails}};
    const std::array v{vocabulary{.uri = "urn:never", .keywords = never}};
    for (const type_case& c : cases) {
        BOOST_TEST_EQ(verdict(R"({"never": 1})", c.instance, {.vocabularies = v}), "invalid");
    }
}

// Wherever a schema is, and on the names of an object.
void wherever_a_schema_is() {
    BOOST_TEST_EQ(verdict(R"({"items": {"x-divisibleBy": 3}})", "[3, 6]"), "valid");
    BOOST_TEST_EQ(verdict(R"({"items": {"x-divisibleBy": 3}})", "[3, 7]"), "invalid");
    BOOST_TEST_EQ(verdict(R"({"not": {"x-divisibleBy": 3}})", "7"), "valid");
    BOOST_TEST_EQ(verdict(R"({"$ref": "#/x-kept/a", "x-kept": {"a": {"x-divisibleBy": 3}}})", "7"),
                  "invalid");
    const std::array never{keyword{.name = "never", .check = anything, .validate = fails}};
    const std::array v{vocabulary{.uri = "urn:never", .keywords = never}};
    const js::compile_options options{.vocabularies = v};
    BOOST_TEST_EQ(verdict(R"({"propertyNames": {"never": 1}})", R"({"a": 1})", options), "invalid");
    BOOST_TEST_EQ(verdict(R"({"propertyNames": {"never": 1}})", "{}", options), "valid");
}

// Its value is data: nothing in it is a schema, a reference or a resource.
void its_value_is_data() {
    const std::array data{keyword{.name = "data", .check = anything, .validate = passes}};
    const std::array v{vocabulary{.uri = "urn:data", .keywords = data}};
    const std::string_view text =
        R"({"data": {"$ref": "urn:nowhere", "$id": "no uri", "type": 7, "data": 1}})";
    BOOST_TEST_EQ(verdict(text, "1", {.vocabularies = v}), "valid");
}

// What the validation says of a keyword that failed, before its parent's own error.
void the_error() {
    const js::schema s =
        compiled(R"({"properties": {"a": {"x-divisibleBy": 3}}})", {.vocabularies = always});
    const boost::json::value v = boost::json::parse(R"({"a": 10})");
    const auto outcome = s.validate(v);
    webcpp::test::require(BOOST_TEST(outcome.has_value() && outcome->errors().size() == 2));
    BOOST_TEST(outcome->errors()[1].kind() == js::error_kind::properties);
    const js::error& e = outcome->errors()[0];
    BOOST_TEST(e.kind() == js::error_kind::user);
    BOOST_TEST_EQ(e.keyword(), "x-divisibleBy");
    BOOST_TEST_EQ(e.instance_location(), "/a");
    BOOST_TEST_EQ(e.keyword_location(), "/properties/a/x-divisibleBy");
    BOOST_TEST_EQ(e.absolute_keyword_location(), "urn:webcpp:root#/properties/a/x-divisibleBy");
    BOOST_TEST_EQ(e.expected(), boost::json::value(3));
    BOOST_TEST(&e.received() == &v.at("a"));
}

// An error of its own ends the validation, which has no verdict: a result's error at the keyword,
// and an instance `is_valid` does not take, whatever the schema around it makes of a failure.
void an_error_of_its_own() {
    const auto fault = [](std::string_view schema, std::string_view instance) {
        const js::schema s = compiled(schema, {.vocabularies = always});
        const auto outcome = s.validate(boost::json::parse(instance));
        BOOST_TEST(outcome.has_error() && outcome.error().code == own_error());
        BOOST_TEST(!s.is_valid(boost::json::parse(instance)));
        return outcome.has_error()
                   ? std::string(outcome.error().where) + " | " + std::string(outcome.error().what)
                   : std::string();
    };
    BOOST_TEST_EQ(fault(R"({"x-divisibleBy": 3})", "13"), "/x-divisibleBy | x-divisibleBy");
    BOOST_TEST_EQ(fault(R"({"not": {"x-divisibleBy": 3}})", "13"),
                  "/not/x-divisibleBy | x-divisibleBy");
    BOOST_TEST_EQ(fault(R"({"anyOf": [{"x-divisibleBy": 3}, {"minimum": 1}]})", "13"),
                  "/anyOf/0/x-divisibleBy | x-divisibleBy");
    BOOST_TEST_EQ(fault(R"({"contains": {"x-divisibleBy": 3}})", "[1, 13, 3]"),
                  "/contains/x-divisibleBy | x-divisibleBy");
    // In another resource its URI comes first, as in every other diagnostic.
    BOOST_TEST_EQ(fault(R"({
        "$ref": "urn:b",
        "$defs": {"b": {"$id": "urn:b", "additionalProperties": {"x-divisibleBy": 3}}}
    })",
                        R"({"a": 13})"),
                  "urn:b#/additionalProperties/x-divisibleBy | x-divisibleBy");
    // `is_valid` stops where the verdict is known, before the keyword that errs, and an alternative
    // that is `true` is known before any other.
    for (const std::string_view text : {
             R"({"anyOf": [{"type": "integer"}, {"x-divisibleBy": 3}]})",
             R"({"anyOf": [{"x-divisibleBy": 3}, true]})",
         }) {
        const js::schema late = compiled(text, {.vocabularies = always});
        BOOST_TEST(late.is_valid(boost::json::value(13)));
        BOOST_TEST(late.validate(boost::json::value(13)).has_error());
    }
    // One that answers otherwise each time errs in the second run, which keeps what the
    // alternatives said, and that is an error too.
    int calls = 0;
    auto turns = [&calls](const js::user_call& /*call*/) -> boost::system::result<bool> {
        if (++calls == 1) {
            return false;
        }
        return own_error();
    };
    const std::array turning{keyword{.name = "x-turns", .check = anything, .validate = turns}};
    const std::array v{vocabulary{.uri = "urn:turning", .keywords = turning}};
    const js::schema twice = compiled(R"({"anyOf": [{"x-turns": 1}]})", {.vocabularies = v});
    BOOST_TEST(twice.validate(boost::json::value(1)).has_error());
    BOOST_TEST_EQ(calls, 2);
    // It is not the instance's, so what else is wrong with that is not said.
    BOOST_TEST(compiled(R"({"type": "string", "x-divisibleBy": 3})", {.vocabularies = always})
                   .validate(boost::json::value(13))
                   .has_error());
}

// An object with fewer members than its schema asks for by name fails before any is looked at.
void what_a_short_object_is_not_asked() {
    int calls = 0;
    auto counts = [&calls](const js::user_call& /*call*/) -> boost::system::result<bool> {
        ++calls;
        return true;
    };
    const std::array counting{keyword{.name = "x-counts", .check = anything, .validate = counts}};
    const std::array v{vocabulary{.uri = "urn:counting", .keywords = counting}};
    const js::schema s =
        compiled(R"({"properties": {"a": {"x-counts": 1}, "b": true}, "required": ["a", "b"]})",
                 {.vocabularies = v});
    BOOST_TEST(!s.is_valid(boost::json::parse(R"({"a": 1})")));
    BOOST_TEST_EQ(calls, 0);
    BOOST_TEST(s.is_valid(boost::json::parse(R"({"a": 1, "b": 1})")));
    BOOST_TEST_EQ(calls, 1);
}

// Its value is checked by the load, which names it.
void a_value_it_refuses() {
    const js::compile_options options{.vocabularies = always};
    const boost::json::value schema =
        boost::json::parse(R"({"properties": {"a": {"x-divisibleBy": "3"}}})");
    const std::string refused =
        refusal_of(js::errc::invalid_keyword_value, "/properties/a/x-divisibleBy", "x-divisibleBy");
    BOOST_TEST_EQ(refusal(validator.load(schema, options)), refused);
    BOOST_TEST_EQ(refusal(validator.compile(schema, options)), refused);
}

// The annotations, as `<location> <value>;`.
std::string annotations_of(const js::schema& s, std::string_view instance) {
    const auto outcome =
        s.validate(boost::json::parse(instance), {.what = js::collect::errors_and_annotations});
    webcpp::test::require(BOOST_TEST(outcome.has_value()));
    std::string said;
    for (const js::annotation& a : outcome->annotations()) {
        said += std::string(a.keyword_location()) + " " + boost::json::serialize(a.value()) + ";";
    }
    return said;
}

// The verbose report's units at `location`: whether each holds, and its annotation.
std::string reported_of(const js::schema& s, std::string_view instance, std::string_view location) {
    const auto outcome =
        s.validate(boost::json::parse(instance), {.what = js::collect::everything});
    webcpp::test::require(BOOST_TEST(outcome.has_value()));
    const auto report = outcome->to_json(js::output_format::verbose);
    webcpp::test::require(BOOST_TEST(report.has_value()));
    std::string said;
    std::vector<const boost::json::value*> units{&*report};
    while (!units.empty()) {
        const auto& unit = units.back()->as_object();
        units.pop_back();
        if (unit.at("keywordLocation").as_string() == location) {
            said += unit.at("valid").as_bool() ? "holds" : "fails";
            const auto* value = unit.if_contains("annotation");
            said += value == nullptr ? ";" : " " + boost::json::serialize(*value) + ";";
        }
        for (const char* list : {"annotations", "errors"}) {
            if (const auto* inside = unit.if_contains(list)) {
                for (const boost::json::value& item : inside->as_array()) {
                    units.push_back(&item);
                }
            }
        }
    }
    return said;
}

// One that annotates does on a value of its types that passes, and the report has one unit for it.
void what_it_annotates() {
    const js::schema s =
        compiled(R"({"x-divisibleBy": 3, "maximum": 20})", {.vocabularies = always});
    BOOST_TEST_EQ(annotations_of(s, "9"), "/x-divisibleBy 3;");
    BOOST_TEST_EQ(annotations_of(s, "10"), "");
    BOOST_TEST_EQ(annotations_of(s, "21"), "");
    BOOST_TEST_EQ(annotations_of(s, "\"text\""), "");
    BOOST_TEST_EQ(reported_of(s, "9", "/x-divisibleBy"), "holds 3;");
    BOOST_TEST_EQ(reported_of(s, "10", "/x-divisibleBy"), "fails;");
    BOOST_TEST_EQ(reported_of(s, "\"text\"", "/x-divisibleBy"), "");

    const std::array quiet{
        keyword{.name = "quiet", .check = anything, .validate = passes},
        keyword{.name = "loud", .check = anything, .validate = passes, .annotates = true},
    };
    const std::array v{vocabulary{.uri = "urn:quiet", .keywords = quiet}};
    const js::schema both = compiled(R"({"quiet": 1, "loud": [2]})", {.vocabularies = v});
    BOOST_TEST_EQ(annotations_of(both, "1"), "/loud [2];");
    BOOST_TEST_EQ(reported_of(both, "1", "/quiet"), "holds;");
    // A name is no value of the instance.
    const js::schema names = compiled(R"({"propertyNames": {"loud": 1}})", {.vocabularies = v});
    BOOST_TEST_EQ(annotations_of(names, R"({"a": 1})"), "");
    BOOST_TEST_EQ(reported_of(names, R"({"a": 1})", "/propertyNames/loud"), "holds;");
}

// `validate` is asked once for a value, however much the validation collects.
void it_is_asked_once() {
    int asked = 0;
    auto count = [&asked](const js::user_call& /*call*/) -> boost::system::result<bool> {
        ++asked;
        return asked != 2;
    };
    const std::array counted{
        keyword{
            .name = "counted",
            .check = anything,
            .validate = count,
            .annotates = true,
        },
    };
    const std::array v{vocabulary{.uri = "urn:counted", .keywords = counted}};
    const js::schema s = compiled(R"({"counted": 1})", {.vocabularies = v});
    BOOST_TEST_EQ(asked, 0);
    for (const bool holds : {true, false, true}) {
        const auto outcome = s.validate(boost::json::value(1), {.what = js::collect::everything});
        BOOST_TEST(outcome.has_value() && outcome->valid() == holds);
    }
    BOOST_TEST_EQ(asked, 3);
}

// At a depth limit, and with alternatives that failed, `validate` runs three times, and never more.
void it_is_asked_three_times_at_most() {
    int asked = 0;
    auto count = [&asked](const js::user_call& /*call*/) -> boost::system::result<bool> {
        ++asked;
        return true;
    };
    const std::array counted{keyword{.name = "counted", .check = anything, .validate = count}};
    const std::array v{vocabulary{.uri = "urn:counted", .keywords = counted}};
    const js::schema s = compiled(R"({
        "counted": true, "anyOf": [{"type": "string"}], "not": {"items": {"items": true}}
    })",
                                  {.vocabularies = v});
    const auto outcome = s.validate(boost::json::parse("[[1]]"), {.max_depth = 1});
    BOOST_TEST(outcome.has_value() && !outcome->valid());
    BOOST_TEST_EQ(asked, 3);
}

std::string meta(std::string_view uri, std::string_view vocabularies,
                 std::string_view dialect = "https://json-schema.org/draft/2020-12/schema") {
    return R"({"$schema": ")" + std::string(dialect) + R"(", "$id": ")" + std::string(uri) +
           R"(", "$vocabulary": {)" + std::string(vocabularies) + "}}";
}

constexpr std::string_view core = R"("https://json-schema.org/draft/2020-12/vocab/core": true)";
constexpr std::string_view validation =
    R"("https://json-schema.org/draft/2020-12/vocab/validation": true)";

// One active when declared is read where the resource's meta-schema lists it, with either value.
void active_only_where_declared() {
    js::registry registry;
    const auto add = [&registry](std::string_view uri, const std::string& schema) {
        BOOST_TEST(registry.add(uri, *js::parse(schema)).has_value());
    };
    const std::string listed(core);
    add("urn:required", meta("urn:required", listed + R"(, "urn:example:vocab": true)"));
    add("urn:optional", meta("urn:optional", listed + R"(, "urn:example:vocab": false)"));
    add("urn:silent", meta("urn:silent", listed));
    add("urn:none", R"({"$schema": "https://json-schema.org/draft/2020-12/schema"})");
    // Draft 7 has no `$vocabulary`, whatever its meta-schema writes there.
    add("urn:draft7", meta("urn:draft7", R"("urn:example:vocab": true)",
                           "http://json-schema.org/draft-07/schema#"));
    const auto under = [&registry](std::string_view uri, std::span<const vocabulary> v) {
        return verdict(R"({"$schema": ")" + std::string(uri) + R"(", "x-divisibleBy": 3})", "10",
                       {.registry = &registry, .vocabularies = v});
    };
    BOOST_TEST_EQ(under("urn:required", when_declared), "invalid");
    BOOST_TEST_EQ(under("urn:optional", when_declared), "invalid");
    BOOST_TEST_EQ(under("urn:silent", when_declared), "valid");
    BOOST_TEST_EQ(under("urn:none", when_declared), "valid");
    BOOST_TEST_EQ(under("urn:draft7", when_declared), "valid");
    BOOST_TEST_EQ(under("https://json-schema.org/draft/2020-12/schema", when_declared), "valid");
    for (const std::string_view uri : {"urn:required", "urn:silent", "urn:none", "urn:draft7"}) {
        BOOST_TEST_EQ(under(uri, always), "invalid");
    }
    // A resource inside another is read as its own `$schema` says.
    BOOST_TEST_EQ(verdict(R"({
        "x-divisibleBy": 5,
        "$ref": "urn:inside",
        "$defs": {"a": {"$schema": "urn:required", "$id": "urn:inside", "x-divisibleBy": 3}}
    })",
                          "3", {.registry = &registry, .vocabularies = when_declared}),
                  "valid");
    // One the options do not have is unknown, and refused where it is required.
    const std::array other{vocabulary{.uri = "urn:other", .keywords = divisible_by}};
    BOOST_TEST_EQ(refusal(validator.load(boost::json::parse(R"({"$schema": "urn:required"})"),
                                         {.registry = &registry, .vocabularies = other})),
                  refusal_of(js::errc::unknown_vocabulary,
                             "urn:required#/$vocabulary/urn:example:vocab", "urn:example:vocab"));
}

// The refusal of `schema` when the vocabulary `v` has the keywords `names`, active always.
std::string conflict(std::string_view schema, std::span<const std::string_view> names,
                     js::compile_options options = {}) {
    std::vector<keyword> keywords;
    for (const std::string_view name : names) {
        keywords.push_back({.name = name, .check = anything, .validate = passes});
    }
    const std::array v{vocabulary{.uri = "urn:v", .keywords = keywords}};
    options.vocabularies = v;
    const boost::json::value text = boost::json::parse(schema);
    const std::string loaded = refusal(validator.load(text, options));
    BOOST_TEST_EQ(refusal(validator.compile(text, options)), loaded);
    return loaded;
}

std::string taken(std::string_view name) {
    return refusal_of(js::errc::vocabulary_conflict, "options", name);
}

// A name an active keyword has in a dialect the schema uses is refused, whatever the schema holds.
void names_that_are_taken() {
    const auto one = [](std::string_view schema, std::string_view name,
                        const js::compile_options& options = {}) {
        return conflict(schema, std::span(&name, 1), options);
    };
    for (const std::string_view name : {
             "minimum",
             "$ref",
             "$schema",
             "$id",
             "$anchor",
             "$dynamicAnchor",
             "$vocabulary",
             "$defs",
             "definitions",
             "dependencies",
             "title",
             "format",
         }) {
        BOOST_TEST_EQ(one("{}", name), taken(name));
    }
    BOOST_TEST_EQ(one("true", "minimum"), taken("minimum"));
    // The conflict is the program's, and comes before what is wrong with the schema.
    BOOST_TEST_EQ(one(R"({"type": 7})", "type"), taken("type"));
    // What a dialect does not read is free in it, and so is an old name that the options leave out.
    BOOST_TEST_EQ(one("{}", "nullable"), "");
    BOOST_TEST_EQ(one("{}", "$recursiveRef"), "");
    BOOST_TEST_EQ(one("{}", "definitions", {.compatibility_keywords = false}), "");
    const js::compile_options draft7{.default_dialect = js::dialect::draft7};
    BOOST_TEST_EQ(one("{}", "prefixItems", draft7), "");
    BOOST_TEST_EQ(one("{}", "id", draft7), "");
    BOOST_TEST_EQ(one("{}", "$id", draft7), taken("$id"));
    BOOST_TEST_EQ(one("{}", "nullable", {.default_dialect = js::dialect::openapi3_0}),
                  taken("nullable"));
    // Another resource's dialect counts too, once the schema has one.
    BOOST_TEST_EQ(one(R"({"$defs": {"a": {
        "$id": "urn:a", "$schema": "http://json-schema.org/draft-07/schema#"
    }}})",
                      "additionalItems"),
                  taken("additionalItems"));

    const std::array twice{"x-a"sv, "x-b"sv, "x-a"sv};
    BOOST_TEST_EQ(conflict("{}", twice), taken("x-a"));
}

// Two vocabularies may share a name where one alone is active, and a name whose own vocabulary is
// off is free.
void names_that_are_free_where_the_other_is_off() {
    js::registry registry;
    const auto add = [&registry](std::string_view uri, const std::string& vocabularies) {
        BOOST_TEST(registry.add(uri, *js::parse(meta(uri, vocabularies))).has_value());
    };
    add("urn:both", std::string(core) + R"(, "urn:one": true, "urn:two": true)");
    add("urn:first", std::string(core) + R"(, "urn:one": true)");
    add("urn:core", std::string(core) + R"(, "urn:minimum": true)");
    add("urn:validation",
        std::string(core) + ", " + std::string(validation) + R"(, "urn:minimum": true)");
    const std::array passing{keyword{.name = "x-a", .check = anything, .validate = passes}};
    const std::array failing{keyword{.name = "x-a", .check = anything, .validate = fails}};
    const std::array minimum{keyword{.name = "minimum", .check = anything, .validate = fails}};
    constexpr auto declared = js::activation::when_declared;
    const std::array v{
        vocabulary{.uri = "urn:two", .keywords = passing, .active = declared},
        vocabulary{.uri = "urn:one", .keywords = failing, .active = declared},
        vocabulary{.uri = "urn:minimum", .keywords = minimum, .active = declared},
    };
    const js::compile_options options{.registry = &registry, .vocabularies = v};
    BOOST_TEST_EQ(verdict(R"({"x-a": 1})", "1", options), "valid");
    BOOST_TEST_EQ(verdict(R"({"$schema": "urn:first", "x-a": 1})", "1", options), "invalid");
    BOOST_TEST_EQ(
        refusal(validator.load(boost::json::parse(R"({"$schema": "urn:both"})"), options)),
        taken("x-a"));
    BOOST_TEST_EQ(verdict(R"({"$schema": "urn:core", "minimum": 1})", "5", options), "invalid");
    BOOST_TEST_EQ(
        refusal(validator.load(boost::json::parse(R"({"$schema": "urn:validation"})"), options)),
        taken("minimum"));
}

// Up to draft 7 a `$ref` hides it, as any keyword; and in OpenAPI 3.0 the definition of a Schema
// Object admits a name of `x-` alone.
void in_the_older_dialects() {
    const js::compile_options draft7{
        .default_dialect = js::dialect::draft7,
        .vocabularies = always,
    };
    const std::string_view beside =
        R"({"$ref": "#/$defs/a", "x-divisibleBy": 3, "$defs": {"a": true}})";
    BOOST_TEST_EQ(verdict(beside, "10", draft7), "valid");
    BOOST_TEST_EQ(verdict(beside, "10"), "invalid");
    BOOST_TEST_EQ(verdict(R"({"x-divisibleBy": 3})", "10", draft7), "invalid");

    const std::array never{keyword{.name = "never", .check = anything, .validate = fails}};
    const std::array v{
        vocabulary{.uri = "urn:never", .keywords = never},
        always[0],
    };
    js::compile_options openapi{.default_dialect = js::dialect::openapi3_0, .vocabularies = v};
    BOOST_TEST_EQ(verdict(R"({"x-divisibleBy": 3})", "10", openapi), "invalid");
    BOOST_TEST(validator.compile(boost::json::parse(R"({"never": 1})"), openapi).error().code ==
               js::errc::meta_schema_violation);
    openapi.validate_schema = false;
    BOOST_TEST_EQ(verdict(R"({"never": 1})", "10", openapi), "invalid");
}

// A custom meta-schema is a schema: a keyword active always checks what it checks, and an error of
// its own refuses the schema, at the keyword.
void in_a_meta_schema() {
    js::registry registry;
    const auto meta_schema = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": "urn:m",
        "properties": {"default": {"type": "integer", "x-divisibleBy": 3}}
    })");
    BOOST_TEST(registry.add("urn:m", *meta_schema).has_value());
    const js::compile_options options{.registry = &registry, .vocabularies = always};
    const auto with_default = [&options](std::string_view value) {
        return refusal(validator.compile(
            boost::json::parse(R"({"$schema": "urn:m", "default": )" + std::string(value) + "}"),
            options));
    };
    BOOST_TEST_EQ(with_default("9"), "");
    BOOST_TEST_EQ(with_default("10"),
                  refusal_of(js::errc::meta_schema_violation, "/default", "x-divisibleBy"));
    const std::string own =
        own_error().message() + " | urn:m#/properties/default/x-divisibleBy" + " | x-divisibleBy";
    BOOST_TEST_EQ(with_default("13"), own);
    // What fails first leaves the short check before the keyword that errs; the full one meets it.
    const auto late = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": "urn:late",
        "properties": {"default": {"type": "string", "x-divisibleBy": 3}}
    })");
    BOOST_TEST(registry.add("urn:late", *late).has_value());
    BOOST_TEST(
        validator.compile(boost::json::parse(R"({"$schema": "urn:late", "default": 13})"), options)
            .error()
            .code == own_error());
}

// A document names a keyword by its place, so it is compiled with the vocabularies of its load.
void a_document_needs_its_vocabularies() {
    const auto document =
        validator.load(boost::json::parse(R"({"$defs": {"b": {"$id": "urn:b", "x-divisibleBy": 3}},
                               "$ref": "urn:b"})"),
                       {.vocabularies = always});
    webcpp::test::require(BOOST_TEST(document.has_value()));
    const auto kept = validator.compile(*document, {.vocabularies = always});
    BOOST_TEST(kept.has_value() && !kept->is_valid(boost::json::value(10)));

    const std::string unknown =
        refusal_of(js::errc::unknown_vocabulary, "urn:b#/x-divisibleBy", "x-divisibleBy");
    BOOST_TEST_EQ(refusal(validator.compile(*document)), unknown);
    const std::array named{keyword{.name = "x-other", .check = anything, .validate = passes}};
    const std::array other{vocabulary{.uri = "urn:example:vocab", .keywords = named}};
    BOOST_TEST_EQ(refusal(validator.compile(*document, {.vocabularies = other})), unknown);
    const std::array empty{vocabulary{.uri = "urn:example:vocab"}};
    BOOST_TEST_EQ(refusal(validator.compile(*document, {.vocabularies = empty})), unknown);
}

// Built in code, a keyword without a value has nothing its functions could be asked about.
void a_keyword_built_without_a_value() {
    js::ir::document document;
    const auto resource = document.add_resource({
        .uri = document.intern("urn:webcpp:root"),
        .source_dialect = js::dialect::draft2020_12,
        .root = js::ir::node_id{0},
        .parent = js::ir::resource_id{0},
    });
    const js::ir::node_id root = document.reserve(resource, js::ir::empty_pointer);
    constexpr js::ir::user_payload first;
    const std::array keywords{
        js::ir::keyword{
            .kind = js::ir::keyword_kind::user,
            .name = document.intern("x-divisibleBy"),
            .source = js::ir::no_value,
            .data = first,
        },
    };
    document.define(root, js::ir::node_kind::object, keywords);
    document.set_root(root);
    BOOST_TEST_EQ(refusal(validator.compile(document, {.vocabularies = always})),
                  refusal_of(js::errc::invalid_ir, "/x-divisibleBy", "x-divisibleBy"));
}

// The functions must outlive the schema, and the entries only the compile.
void only_the_functions_are_kept() {
    std::vector<keyword> keywords(divisible_by.begin(), divisible_by.end());
    std::vector<vocabulary> v{{.uri = "urn:example:vocab", .keywords = keywords}};
    const js::schema s = compiled(R"({"x-divisibleBy": 3})", {.vocabularies = v});
    keywords.front() = {.name = "none", .check = anything, .validate = errs};
    v.clear();
    BOOST_TEST_EQ(verdict(s, boost::json::value(9)), "valid");
    BOOST_TEST_EQ(verdict(s, boost::json::value(10)), "invalid");
}

// Asking a keyword takes no memory of its own.
void it_allocates_nothing() {
    webcpp::test::counting_resource validation;
    const std::pmr::polymorphic_allocator<std::byte> allocator(&validation);
    const js::schema s = compiled(R"({"items": {"x-divisibleBy": 3}})", {.vocabularies = always});
    BOOST_TEST(s.is_valid(boost::json::parse("[3, 6, 9]"), {}, allocator));
    BOOST_TEST(!s.is_valid(boost::json::parse("[3, 6, 10]"), {}, allocator));
    BOOST_TEST(!s.is_valid(boost::json::parse("[3, 6, 13]"), {}, allocator));
    BOOST_TEST_EQ(validation.allocations, 0U);
    // What a validation that ends in an error took, it gives back.
    BOOST_TEST(s.validate(boost::json::parse("[1, 13]"), {}, allocator).has_error());
    BOOST_TEST_EQ(validation.live, 0U);
}

using written = boost::system::result<boost::json::value>;

written as_multiple_of(const boost::json::value& v, js::dialect /*target*/,
                       const boost::json::storage_ptr& storage) {
    boost::json::value out(boost::json::object_kind, storage);
    out.get_object().emplace("multipleOf", v);
    return out;
}

written left_out(const boost::json::value& /*v*/, js::dialect /*target*/,
                 const boost::json::storage_ptr& storage) {
    return boost::json::value(boost::json::object_kind, storage);
}

written no_form(const boost::json::value& /*v*/, js::dialect /*target*/,
                const boost::json::storage_ptr& /*storage*/) {
    return own_error();
}

written no_object(const boost::json::value& v, js::dialect /*target*/,
                  const boost::json::storage_ptr& storage) {
    return boost::json::value(v, storage);
}

written the_report(const boost::json::value& /*v*/, js::dialect /*target*/,
                   const boost::json::storage_ptr& storage) {
    return boost::json::value({{"x-webcpp-dropped", "mine"}}, storage);
}

// The keyword `x-divisibleBy`, written by `write`.
keyword writing(decltype(keyword::write) write) {
    keyword k = divisible_by[0];
    k.write = write;
    return k;
}

// `schema`, a 2020-12 one, written for `target` by the vocabularies it was loaded with; or the
// refusal.
std::string emitted(std::string_view schema, const js::ir::document& document, js::dialect target,
                    const js::emit_options& options) {
    const auto out = js::emit(document, target, options);
    if (!out) {
        BOOST_TEST(!schema.empty());
        return refusal(out);
    }
    return boost::json::serialize(out->schema);
}

std::string rewritten(std::string_view schema, const keyword& k,
                      js::unrepresentable mode = js::unrepresentable::error,
                      js::dialect target = js::dialect::draft7) {
    const std::array v{vocabulary{.uri = "urn:v", .keywords = std::span(&k, 1)}};
    const auto document = validator.load(boost::json::parse(schema), {.vocabularies = v});
    webcpp::test::require(BOOST_TEST(document.has_value()));
    return emitted(schema, *document, target,
                   {.on_unrepresentable = mode, .write_schema_keyword = false, .vocabularies = v});
}

// The members its `write` gives take its place, after the node's others; without one, or without
// the vocabularies, it is copied.
void what_the_emitter_writes() {
    const std::string_view text = R"({"x-divisibleBy": 3, "maximum": 9})";
    BOOST_TEST_EQ(rewritten(text, writing(as_multiple_of)), R"({"maximum":9,"multipleOf":3})");
    BOOST_TEST_EQ(rewritten(text, writing(left_out)), R"({"maximum":9})");
    BOOST_TEST_EQ(rewritten(text, divisible_by[0]), R"({"x-divisibleBy":3,"maximum":9})");
    BOOST_TEST_EQ(rewritten(text, writing(as_multiple_of), js::unrepresentable::error,
                            js::dialect::openapi3_0),
                  R"({"maximum":9,"multipleOf":3})");
    BOOST_TEST_EQ(
        rewritten(R"({"$ref": "#/$defs/a", "x-divisibleBy": 3, "$defs": {"a": {}}})",
                  writing(as_multiple_of)),
        R"({"allOf":[{"$ref":"#/definitions/a"}],"definitions":{"a":{}},"multipleOf":3})");

    const auto document = validator.load(boost::json::parse(text), {.vocabularies = always});
    webcpp::test::require(BOOST_TEST(document.has_value()));
    BOOST_TEST_EQ(emitted(text, *document, js::dialect::draft7, {.write_schema_keyword = false}),
                  R"({"x-divisibleBy":3,"maximum":9})");
}

// `write` is given the keyword's value, the target and the output's storage, and what it answers
// from another is copied there.
void what_write_is_asked() {
    std::string asked;
    bool same_storage = false;
    const boost::json::storage_ptr storage =
        boost::json::make_shared_resource<boost::json::monotonic_resource>();
    auto write = [&](const boost::json::value& v, js::dialect target,
                     const boost::json::storage_ptr& given) -> written {
        asked += boost::json::serialize(v) + (target == js::dialect::draft6 ? " draft 6" : "");
        same_storage = *given == *storage;
        return boost::json::value({{"examples", {v, "2"}}});
    };
    const std::array keywords{writing(write)};
    const std::array v{vocabulary{.uri = "urn:v", .keywords = keywords}};
    const auto document =
        validator.load(boost::json::parse(R"({"x-divisibleBy": 3})"), {.vocabularies = v});
    webcpp::test::require(BOOST_TEST(document.has_value()));
    const auto out = js::emit(*document, js::dialect::draft6,
                              {
                                  .write_schema_keyword = false,
                                  .storage = storage,
                                  .vocabularies = v,
                              });
    webcpp::test::require(BOOST_TEST(out.has_value()));
    BOOST_TEST_EQ(boost::json::serialize(out->schema), R"({"examples":[3,"2"]})");
    BOOST_TEST_EQ(asked, "3 draft 6");
    BOOST_TEST(same_storage);
    BOOST_TEST(*out->schema.at("examples").storage() == *storage);
}

// What it answers may be of any depth, and never reaches the stack.
void what_write_answers_may_be_deep() {
    constexpr std::size_t depth = 100000;
    auto write = [](const boost::json::value& /*v*/, js::dialect /*target*/,
                    const boost::json::storage_ptr& storage) -> written {
        boost::json::value v(nullptr, storage);
        for (std::size_t i = 0; i < depth; ++i) {
            boost::json::array outer(storage);
            outer.push_back(std::move(v));
            v = std::move(outer);
        }
        boost::json::value out(boost::json::object_kind, storage);
        out.get_object().emplace("examples", std::move(v));
        return out;
    };
    const std::array keywords{writing(write)};
    const std::array v{vocabulary{.uri = "urn:v", .keywords = keywords}};
    const auto document =
        validator.load(boost::json::parse(R"({"x-divisibleBy": 3})"), {.vocabularies = v});
    webcpp::test::require(BOOST_TEST(document.has_value()));
    const auto out = js::emit(*document, js::dialect::draft7, {.vocabularies = v});
    webcpp::test::require(BOOST_TEST(out.has_value()));
    std::size_t levels = 0;
    for (const auto* at = &out->schema.at("examples"); at->is_array(); at = &at->get_array()[0]) {
        ++levels;
    }
    BOOST_TEST_EQ(levels, depth);
}

// What it cannot be written as has no form: refused, or left out and named.
void what_has_no_form() {
    constexpr auto drop = js::unrepresentable::drop;
    const std::string refused = refusal_of(js::errc::unrepresentable, "", "x-divisibleBy");
    for (const auto write : {no_form, no_object, the_report}) {
        BOOST_TEST_EQ(rewritten(R"({"x-divisibleBy": 3})", writing(write)), refused);
        BOOST_TEST_EQ(rewritten(R"({"x-divisibleBy": 3})", writing(write), drop),
                      R"({"x-webcpp-dropped":["x-divisibleBy"]})");
    }
    // A member the node has already, wherever that stands.
    for (const std::string_view clash :
         {R"({"x-divisibleBy": 3, "multipleOf": 2})", R"({"multipleOf": 2, "x-divisibleBy": 3})"}) {
        BOOST_TEST_EQ(rewritten(clash, writing(as_multiple_of)), refused);
        BOOST_TEST_EQ(rewritten(clash, writing(as_multiple_of), drop),
                      R"({"multipleOf":2,"x-webcpp-dropped":["x-divisibleBy"]})");
    }

    // Copied, a name must mean nothing to the target: in OpenAPI 3.0 an extension's, and in any
    // dialect no keyword's.
    const keyword rule{.name = "rule", .check = anything, .validate = passes};
    const std::string_view text = R"({"rule": 3})";
    constexpr auto openapi = js::dialect::openapi3_0;
    BOOST_TEST_EQ(rewritten(text, rule), R"({"rule":3})");
    BOOST_TEST_EQ(rewritten(text, rule, js::unrepresentable::error, openapi),
                  refusal_of(js::errc::unrepresentable, "", "rule"));
    const std::array prefix{keyword{.name = "prefixItems", .check = anything, .validate = passes}};
    const std::array v{vocabulary{.uri = "urn:v", .keywords = prefix}};
    const std::string_view older = R"({"prefixItems": 3})";
    const auto document = validator.load(
        boost::json::parse(older), {.default_dialect = js::dialect::draft7, .vocabularies = v});
    webcpp::test::require(BOOST_TEST(document.has_value()));
    const js::emit_options options{.write_schema_keyword = false, .vocabularies = v};
    BOOST_TEST_EQ(emitted(older, *document, js::dialect::draft7, options), R"({"prefixItems":3})");
    BOOST_TEST_EQ(emitted(older, *document, js::dialect::draft2020_12, options),
                  refusal_of(js::errc::unrepresentable, "", "prefixItems"));
}

// Vocabularies that are not those of the document's load are the program's mistake, which `drop`
// does not hide; and what is written reads back as it was with those that are.
void the_emitters_vocabularies() {
    const std::string_view text = R"({"items": {"x-divisibleBy": 3}})";
    const auto document = validator.load(boost::json::parse(text), {.vocabularies = always});
    webcpp::test::require(BOOST_TEST(document.has_value()));
    const std::array named{keyword{.name = "x-other", .check = anything, .validate = passes}};
    const std::array other{vocabulary{.uri = "urn:example:vocab", .keywords = named}};
    BOOST_TEST_EQ(emitted(text, *document, js::dialect::draft7,
                          {.on_unrepresentable = js::unrepresentable::drop, .vocabularies = other}),
                  refusal_of(js::errc::unknown_vocabulary, "/items", "x-divisibleBy"));

    const auto out = js::emit(*document, js::dialect::draft2020_12, {.vocabularies = always});
    webcpp::test::require(BOOST_TEST(out.has_value()));
    const auto back = validator.load(out->schema, {.vocabularies = always});
    BOOST_TEST(back.has_value() &&
               js::ir::equivalent(*document, document->root(), *back, back->root()));
}

}  // namespace

int main() {
    a_keyword_of_ones_own();
    the_types_it_applies_to();
    wherever_a_schema_is();
    its_value_is_data();
    the_error();
    an_error_of_its_own();
    what_a_short_object_is_not_asked();
    a_value_it_refuses();
    what_it_annotates();
    it_is_asked_once();
    it_is_asked_three_times_at_most();
    active_only_where_declared();
    names_that_are_taken();
    names_that_are_free_where_the_other_is_off();
    in_the_older_dialects();
    in_a_meta_schema();
    a_document_needs_its_vocabularies();
    a_keyword_built_without_a_value();
    only_the_functions_are_kept();
    it_allocates_nothing();
    what_the_emitter_writes();
    what_write_is_asked();
    what_write_answers_may_be_deep();
    what_has_no_form();
    the_emitters_vocabularies();
    return boost::report_errors();
}
