// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// `format`: an annotation unless the options or a vocabulary make it assert, checked by the set
// of the options, which is lexical's by default.

#include <webcpp/json_schema.hpp>
#include <webcpp/json_schema/formats/default_formats.hpp>

#include "counting_resource.hpp"
#include "require.hpp"

#include <webcpp/lexical/date_time.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory_resource>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

const js::validator validator;

js::schema compiled(std::string_view text, const js::compile_options& options) {
    auto schema = validator.compile(boost::json::parse(text), options);
    if (!schema) {
        BOOST_LIGHTWEIGHT_TEST_OSTREAM << text << ": " << schema.error().code.message() << " at "
                                       << schema.error().where << '\n';
    }
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    return *std::move(schema);
}

bool valid(std::string_view schema, std::string_view instance,
           const js::compile_options& options = {.format_assertion = true}) {
    const js::schema s = compiled(schema, options);
    const boost::json::value v = boost::json::parse(instance);
    const auto outcome = s.validate(v);
    const bool verdict = s.is_valid(v);
    BOOST_TEST(outcome.has_value() && outcome->valid() == verdict);
    return verdict;
}

std::string format_schema(std::string_view name) {
    return boost::json::serialize(boost::json::object{{"format", name}});
}

bool even_length(std::string_view s) noexcept {
    return s.size() % 2 == 0;
}

bool never(std::string_view /*s*/) noexcept {
    return false;
}

bool time_without_leap_seconds(std::string_view s) noexcept {
    return webcpp::lexical::is_time(s, webcpp::lexical::leap_seconds::refused);
}

struct sample {
    std::string_view format;
    std::string_view valid;
    std::string_view invalid;
};

// The default set, in its order, with a string of each format and one that is not.
constexpr auto samples = std::to_array<sample>({
    {.format = "date-time", .valid = "1963-06-19T08:30:06Z", .invalid = "1963-06-19"},
    {.format = "date", .valid = "2026-12-23", .invalid = "2026-13-01"},
    {.format = "time", .valid = "08:30:06Z", .invalid = "08:30:06"},
    {.format = "duration", .valid = "P4DT12H30M5S", .invalid = "4D"},
    {.format = "email", .valid = "a@b.example", .invalid = "nope"},
    {.format = "idn-email", .valid = "\xC3\xA9@b.example", .invalid = "nope"},
    {.format = "hostname", .valid = "www.example.com", .invalid = "-a"},
    {.format = "idn-hostname", .valid = "\xC3\xA9t\xC3\xA9.example", .invalid = "-a"},
    {.format = "ipv4", .valid = "192.168.0.1", .invalid = "192.168.0.256"},
    {.format = "ipv6", .valid = "::1", .invalid = "12345::"},
    {.format = "uri", .valid = "http://example.com/", .invalid = "/a"},
    {.format = "uri-reference", .valid = "/a", .invalid = "/\xC3\xA9"},
    {.format = "iri", .valid = "http://example.com/\xC3\xA9", .invalid = "/\xC3\xA9"},
    {.format = "iri-reference", .valid = "/\xC3\xA9", .invalid = "/a b"},
    {.format = "uuid", .valid = "2eb8aa08-aa98-11ea-b4aa-73b441d16380", .invalid = "2eb8aa08"},
    {.format = "uri-template", .valid = "http://example.com/{a}", .invalid = "http://a/{"},
    {.format = "json-pointer", .valid = "/a/~1", .invalid = "a"},
    {.format = "relative-json-pointer", .valid = "0/a", .invalid = "/a"},
    {.format = "regex", .valid = "^a+$", .invalid = "\\A"},
});

void the_default_set() {
    const js::format_set set = js::default_formats();
    BOOST_TEST(std::ranges::equal(set, samples, {}, &js::format_entry::name, &sample::format));
    BOOST_TEST(js::compile_options().formats.data() == set.data());
    for (std::size_t i = 0; i < std::min(set.size(), samples.size()); ++i) {
        BOOST_TEST(set[i].check(samples[i].valid));
        BOOST_TEST(!set[i].check(samples[i].invalid));
    }
}

// An annotation by default; with the option, every format of the set asserts, in every dialect.
void annotation_or_assertion() {
    js::registry registry;
    for (const js::dialect d : js::validator::dialects) {
        const js::compile_options annotates{.registry = &registry, .default_dialect = d};
        const js::compile_options asserts{
            .registry = &registry,
            .default_dialect = d,
            .format_assertion = true,
        };
        for (const sample& s : samples) {
            const std::string schema = format_schema(s.format);
            const std::string good = boost::json::serialize(boost::json::value(s.valid));
            const std::string bad = boost::json::serialize(boost::json::value(s.invalid));
            BOOST_TEST(valid(schema, bad, annotates));
            BOOST_TEST(valid(schema, good, asserts));
            if (!BOOST_TEST(!valid(schema, bad, asserts))) {
                BOOST_LIGHTWEIGHT_TEST_OSTREAM << s.format << '\n';
            }
        }
    }
}

// Where the drafts differ, the default set admits what the latest does, in every dialect.
void what_the_default_set_admits() {
    BOOST_TEST(valid(R"({"format": "time"})", "\"23:59:60Z\""));
    BOOST_TEST(valid(R"({"format": "date-time"})", "\"1998-12-31T23:59:60Z\""));
    BOOST_TEST(valid(R"({"format": "relative-json-pointer"})", "\"0+1/a\""));
}

// Strings only; and a name the set does not hold checks nothing.
void what_is_not_checked() {
    for (const std::string_view instance : {"12", "1.5", "true", "null", "[]", "{}"}) {
        BOOST_TEST(valid(R"({"format": "email"})", instance));
    }
    BOOST_TEST(valid(R"({"format": "no-such-format"})", "\"x\""));
    BOOST_TEST(valid(R"({"format": "Email"})", "\"nope\""));
    BOOST_TEST(
        valid(R"({"format": "email"})", "\"nope\"", {.format_assertion = true, .formats = {}}));
}

// The names of an object are strings too, and so is what an applicator leads to.
void wherever_a_string_is() {
    BOOST_TEST(!valid(R"({"propertyNames": {"format": "date"}})", R"({"2026-13-01": 1})"));
    BOOST_TEST(valid(R"({"propertyNames": {"format": "date"}})", R"({"2026-12-23": 1})"));
    BOOST_TEST(!valid(R"({"items": {"format": "ipv4"}})", R"(["127.0.0.1", "x"])"));
    BOOST_TEST(valid(R"({"not": {"format": "ipv4"}})", R"("x")"));
    BOOST_TEST(valid(R"({"anyOf": [{"format": "ipv4"}, {"format": "ipv6"}]})", R"("::1")"));
}

// A set of the program's own replaces the default one, and only its functions must outlive the
// schema: the entries may go.
void a_set_of_ones_own() {
    std::vector<js::format_entry> mine{{.name = "even", .check = even_length}};
    const js::schema s =
        compiled(R"({"format": "even"})", {.format_assertion = true, .formats = mine});
    mine.front() = {.name = "none", .check = never};
    mine.clear();
    mine.shrink_to_fit();
    BOOST_TEST(s.is_valid(boost::json::value("ab")));
    BOOST_TEST(!s.is_valid(boost::json::value("abc")));
    const std::array<js::format_entry, 1> even{{{.name = "even", .check = even_length}}};
    BOOST_TEST(
        valid(R"({"format": "email"})", "\"nope\"", {.format_assertion = true, .formats = even}));
}

// The first entry of a name is the one used, so a program puts its own before the default ones.
void the_first_entry_of_a_name() {
    std::vector<js::format_entry> set{
        {.name = "time", .check = time_without_leap_seconds},
        {.name = "even", .check = even_length},
    };
    set.insert(set.end(), js::default_formats().begin(), js::default_formats().end());
    const js::compile_options options{.format_assertion = true, .formats = set};
    BOOST_TEST(!valid(R"({"format": "time"})", "\"23:59:60Z\"", options));
    BOOST_TEST(valid(R"({"format": "time"})", "\"23:59:59Z\"", options));
    BOOST_TEST(!valid(R"({"format": "even"})", "\"a\"", options));
    BOOST_TEST(!valid(R"({"format": "email"})", "\"nope\"", options));
}

// An IRI past lexical's inline buffer is mapped in the validation's resource, any other nowhere.
void a_long_iri_is_mapped_in_the_validations_resource() {
    webcpp::test::counting_resource validation;
    const std::pmr::polymorphic_allocator<std::byte> allocator(&validation);
    for (const std::string_view format : {"iri", "iri-reference"}) {
        const js::schema s = compiled(format_schema(format), {.format_assertion = true});
        std::string iri = "http://example.com/";
        BOOST_TEST(s.is_valid(boost::json::value(iri), {}, allocator));
        BOOST_TEST_EQ(validation.allocations, 0U);
        for (int i = 0; i < 600; ++i) {
            iri += "\xC3\xA9";
        }
        BOOST_TEST(s.is_valid(boost::json::value(iri), {}, allocator));
        BOOST_TEST(validation.allocations > 0);
        BOOST_TEST_EQ(validation.live, 0U);
        iri += '\xC3';  // not UTF-8
        BOOST_TEST(!s.is_valid(boost::json::value(iri), {}, allocator));
        validation.allocations = 0;
    }
}

// What the validation says of a format that failed.
void the_error() {
    const js::schema s =
        compiled(R"({"properties": {"a": {"format": "email"}}})", {.format_assertion = true});
    const boost::json::value v = boost::json::parse(R"({"a": "nope"})");
    const auto outcome = s.validate(v);
    webcpp::test::require(BOOST_TEST(outcome.has_value() && !outcome->errors().empty()));
    const js::error& e = outcome->errors()[0];
    BOOST_TEST(e.kind() == js::error_kind::format);
    BOOST_TEST_EQ(e.keyword(), "format");
    BOOST_TEST_EQ(e.instance_location(), "/a");
    BOOST_TEST_EQ(e.keyword_location(), "/properties/a/format");
    BOOST_TEST_EQ(e.expected(), boost::json::value("email"));
    BOOST_TEST(&e.received() == &v.at("a"));
}

std::string annotations_of(const js::schema& s, const boost::json::value& v) {
    const auto outcome = s.validate(v, {.what = js::collect::errors_and_annotations});
    webcpp::test::require(BOOST_TEST(outcome.has_value()));
    std::string said;
    for (const js::annotation& a : outcome->annotations()) {
        said += std::string(a.keyword_location()) + " " + boost::json::serialize(a.value()) + ";";
    }
    return said;
}

// The verbose report's unit for each `format` at `location`: whether it holds, and its annotation.
std::string reported_of(const js::schema& s, const boost::json::value& v,
                        std::string_view location = "/format") {
    const auto outcome = s.validate(v, {.what = js::collect::everything});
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

// A format that asserts annotates too, on a value of any type, unless it failed.
void an_asserting_format_annotates() {
    const std::string_view text = R"({"title": "T", "format": "email", "minLength": 9})";
    const js::schema s = compiled(text, {.format_assertion = true});
    BOOST_TEST_EQ(annotations_of(s, "me@b.example"), R"(/title "T";/format "email";)");
    BOOST_TEST_EQ(annotations_of(s, 1), R"(/title "T";/format "email";)");
    BOOST_TEST_EQ(annotations_of(s, "nope"), "");
    BOOST_TEST_EQ(reported_of(s, "me@b.example"), reported_of(compiled(text, {}), "me@b.example"));
    BOOST_TEST_EQ(reported_of(s, 1), reported_of(compiled(text, {}), 1));
    BOOST_TEST_EQ(reported_of(s, "a@b"), reported_of(compiled(text, {}), "a@b"));
    BOOST_TEST_EQ(reported_of(compiled(text, {}), "nope"), R"(holds "email";)");
    BOOST_TEST_EQ(reported_of(s, "nope"), "fails;");
    // A format that checks nothing annotates in a node that failed, whatever the node around it
    // has.
    const js::schema inside =
        compiled(R"({"format": "email", "properties": {"a": {"format": "none", "minLength": 9}}})",
                 {.format_assertion = true});
    BOOST_TEST_EQ(
        reported_of(inside, boost::json::parse(R"({"a": "nope"})"), "/properties/a/format"),
        R"(holds "none";)");
    // A name is no value of the instance, so that its format holds without an annotation.
    const js::schema names =
        compiled(R"({"propertyNames": {"format": "date"}})", {.format_assertion = true});
    BOOST_TEST_EQ(
        reported_of(names, boost::json::parse(R"({"2026-12-23": 1})"), "/propertyNames/format"),
        "holds;");
}

// The option and the set are the compiler's: a load takes them and reads neither, and the
// document it gives is compiled with those of the compile.
void a_document_compiled_with_formats() {
    const js::compile_options asserts{.format_assertion = true};
    const auto document = validator.load(boost::json::parse(R"({"format": "email"})"), asserts);
    webcpp::test::require(BOOST_TEST(document.has_value()));
    const auto annotating = validator.compile(*document);
    const auto asserting = validator.compile(*document, asserts);
    webcpp::test::require(BOOST_TEST(annotating.has_value() && asserting.has_value()));
    BOOST_TEST(annotating->is_valid(boost::json::value("nope")));
    BOOST_TEST(!asserting->is_valid(boost::json::value("nope")));
}

}  // namespace

int main() {
    the_default_set();
    annotation_or_assertion();
    what_the_default_set_admits();
    what_is_not_checked();
    wherever_a_string_is();
    a_set_of_ones_own();
    the_first_entry_of_a_name();
    a_long_iri_is_mapped_in_the_validations_resource();
    the_error();
    an_asserting_format_annotates();
    a_document_compiled_with_formats();
    return boost::report_errors();
}
