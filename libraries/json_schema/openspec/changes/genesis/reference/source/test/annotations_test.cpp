// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What a validation annotates: the official annotation suite for every dialect it has, then what it
// leaves out: the values the applicators compute, where nothing is annotated, and what a run costs.

#include <webcpp/json_schema.hpp>

#include "recording_resource.hpp"
#include "suite/runner.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>
#include <boost/static_string/static_string.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory_resource>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

const js::validator_for<js::draft2020_12> validator;

// ---- the official suite

/**
 A dialect of the annotation suite: the version its "compatibility" compares, the word for a
 schema's URI, and how many assertions the suite has for it.
*/
struct suite_dialect {
    js::dialect tag;
    int version;
    std::string_view id;
    int assertions;
};

constexpr auto annotated_dialects = std::to_array<suite_dialect>({
    {.tag = js::dialect::draft2020_12, .version = 2020, .id = "$id", .assertions = 84},
    {.tag = js::dialect::draft2019_09, .version = 2019, .id = "$id", .assertions = 62},
    {.tag = js::dialect::draft7, .version = 7, .id = "$id", .assertions = 31},
    {.tag = js::dialect::draft6, .version = 6, .id = "$id", .assertions = 23},
    {.tag = js::dialect::draft4, .version = 4, .id = "id", .assertions = 17},
});

int number_of(std::string_view digits) {
    int n = 0;
    for (const char c : digits) {
        n = (n * 10) + (c - '0');
    }
    return n;
}

// One part of "compatibility": "=2020" exactly, "<=2019" at most, "2019" at least.
bool admits(std::string_view part, int version) {
    if (part.starts_with("<=")) {
        return version <= number_of(part.substr(2));
    }
    if (part.starts_with('=')) {
        return version == number_of(part.substr(1));
    }
    return version >= number_of(part);
}

// A "compatibility", every part of it, as the annotation suite's README defines it.
bool admits_all(std::string_view compatibility, int version) {
    std::size_t start = 0;
    while (start <= compatibility.size()) {
        const std::size_t end = std::min(compatibility.find(',', start), compatibility.size());
        if (!admits(compatibility.substr(start, end - start), version)) {
            return false;
        }
        start = end + 1;
    }
    return true;
}

// Each resource's URI and the pointer of its root in the document, as a URI fragment.
std::map<std::string, std::string> resource_pointers(const boost::json::value& schema,
                                                     std::string_view id_keyword) {
    struct item {
        const boost::json::value* value;
        std::pmr::string pointer;
        std::string base;
    };

    std::map<std::string, std::string> out;
    std::vector<item> work;
    work.push_back({.value = &schema, .pointer = {}, .base = "urn:webcpp:root"});
    while (!work.empty()) {
        item it = std::move(work.back());
        work.pop_back();
        const auto* object = it.value->if_object();
        if (object == nullptr) {
            continue;
        }
        if (const auto* id = object->if_contains(id_keyword); id != nullptr && id->is_string()) {
            boost::static_strings::static_string<4096> absolute;
            BOOST_TEST(js::boost_url<>::resolve(it.base, id->get_string(), absolute).has_value());
            it.base.assign(absolute.data(), absolute.size());
        }
        std::pmr::string fragment;
        js::detail::append_fragment(fragment, it.pointer);
        out.emplace(it.base, std::string(fragment));
        for (const auto& member : *object) {
            std::pmr::string child = it.pointer;
            js::detail::append_token(child, member.key());
            work.push_back({
                .value = &member.value(),
                .pointer = std::move(child),
                .base = it.base,
            });
        }
    }
    return out;
}

// Where the schema that annotated is, from the document's root, as the suite writes it.
std::string schema_location(const js::annotation& a,
                            const std::map<std::string, std::string>& resources) {
    const std::string_view absolute = a.absolute_keyword_location();
    const std::size_t hash = absolute.find('#');
    const auto resource = resources.find(std::string(absolute.substr(0, hash)));
    std::string out = "#";
    if (BOOST_TEST(resource != resources.end())) {
        out += resource->second;
    }
    const std::string_view pointer = absolute.substr(hash + 1);
    out += pointer.substr(0, pointer.rfind('/'));
    return out;
}

// The annotations of one keyword at one instance location, by schema location.
boost::json::object found_by(const js::outcome& outcome, const boost::json::object& assertion,
                             const std::map<std::string, std::string>& resources) {
    boost::json::object found;
    for (const js::annotation& a : outcome.annotations()) {
        if (a.instance_location() == assertion.at("location").as_string() &&
            a.keyword() == assertion.at("keyword").as_string()) {
            found[schema_location(a, resources)] = a.value();
        }
    }
    return found;
}

int run_case(const js::validator& every, const suite_dialect& in, const boost::json::object& c) {
    const auto schema = every.compile(c.at("schema"), {.default_dialect = in.tag});
    if (!BOOST_TEST(schema.has_value())) {
        return 0;
    }
    const auto resources = resource_pointers(c.at("schema"), in.id);
    int assertions = 0;
    const auto& description = c.at("description").as_string();
    for (const auto& t : c.at("tests").as_array()) {
        const auto& test = t.as_object();
        const auto outcome =
            schema->validate(test.at("instance"), {.what = js::collect::errors_and_annotations});
        if (!BOOST_TEST(outcome.has_value())) {
            continue;
        }
        for (const auto& a : test.at("assertions").as_array()) {
            ++assertions;
            const auto& assertion = a.as_object();
            const boost::json::object found = found_by(*outcome, assertion, resources);
            if (!BOOST_TEST_EQ(boost::json::value(found), assertion.at("expected"))) {
                std::printf("in %d: %s\n", in.version, description.c_str());
            }
        }
    }
    return assertions;
}

void the_official_suite(const suite_dialect& in) {
    const js::validator every;
    const std::filesystem::path tests =
        std::filesystem::path(WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE) / "annotations" / "tests";
    int assertions = 0;
    for (const auto& entry : std::filesystem::directory_iterator(tests)) {
        const auto file = boost::json::parse(webcpp::test::suite::read_file(entry.path()));
        const auto& whole = file.as_object();
        for (const auto& c : whole.at("suite").as_array()) {
            const auto& o = c.as_object();
            const auto* compatibility = o.if_contains("compatibility");
            if (compatibility != nullptr && !admits_all(compatibility->as_string(), in.version)) {
                continue;
            }
            assertions += run_case(every, in, o);
        }
    }
    std::printf("annotation suite, %d: %d assertions\n", in.version, assertions);
    BOOST_TEST_EQ(assertions, in.assertions);
}

// ---- what the suite leaves out

// The annotations of a validation: each one's instance location, keyword location and value.
std::string annotations_of(std::string_view schema, std::string_view instance,
                           js::collect what = js::collect::errors_and_annotations) {
    const auto compiled = validator.compile(boost::json::parse(schema));
    if (!BOOST_TEST(compiled.has_value())) {
        return "no schema";
    }
    const boost::json::value v = boost::json::parse(instance);
    const auto outcome = compiled->validate(v, {.what = what});
    std::string out = outcome->valid() ? "" : "invalid";
    for (const js::annotation& a : outcome->annotations()) {
        if (!out.empty()) {
            out += "; ";
        }
        out += a.instance_location();
        out += ' ';
        out += a.keyword_location();
        out += ' ';
        out += boost::json::serialize(a.value());
    }
    return out;
}

void the_names_an_applicator_evaluated() {
    const std::string_view all = R"({
        "properties": {"a": true, "z": true},
        "patternProperties": {"^a": true, "b$": true},
        "additionalProperties": true
    })";
    // a name two patterns match is in the set once
    BOOST_TEST_EQ(annotations_of(all, R"({"c": 1, "ab": 2, "a": 3})"),
                  R"( /properties ["a"];  /patternProperties ["ab","a"];)"
                  R"(  /additionalProperties ["c"])");
    // each keyword present has its set, also an empty one
    BOOST_TEST_EQ(annotations_of(all, "{}"),
                  R"( /properties [];  /patternProperties [];  /additionalProperties [])");
    BOOST_TEST_EQ(annotations_of(R"({"properties": {"a": true}})", R"({"a": 1, "b": 2})"),
                  R"( /properties ["a"])");
    BOOST_TEST_EQ(annotations_of(all, "[]"), "");  // no object
    // the sets of nested objects do not mix
    BOOST_TEST_EQ(annotations_of(R"({"properties": {"a": {"properties": {"b": true}}, "c": true}})",
                                 R"({"a": {"b": 1, "d": 2}, "c": 3})"),
                  R"(/a /properties/a/properties ["b"];  /properties ["a","c"])");
}

// The same name in an object and in a member of it is in both sets.
void one_name_in_two_objects() {
    const std::string_view nested = R"({"properties": {
        "a": true,
        "b": {"properties": {"a": true}}
    }})";
    BOOST_TEST_EQ(annotations_of(nested, R"({"a": 1, "b": {"a": 2}})"),
                  R"(/b /properties/b/properties ["a"];  /properties ["a","b"])");
}

void the_items_an_applicator_evaluated() {
    const std::string_view both = R"({"prefixItems": [true, true], "items": true})";
    BOOST_TEST_EQ(annotations_of(both, "[1, 2, 3]"), " /prefixItems 1;  /items true");
    BOOST_TEST_EQ(annotations_of(both, "[1, 2]"), " /prefixItems 1");
    BOOST_TEST_EQ(annotations_of(both, "[1]"), " /prefixItems 0");
    BOOST_TEST_EQ(annotations_of(both, "[]"), "");
    BOOST_TEST_EQ(annotations_of(R"({"items": true})", "[1]"), " /items true");
    BOOST_TEST_EQ(annotations_of(R"({"prefixItems": [true]})", "[1, 2]"), " /prefixItems 0");
}

void the_items_contains_matched() {
    const std::string_view strings = R"({"contains": {"type": "string"}, "minContains": 0})";
    BOOST_TEST_EQ(annotations_of(strings, R"([1, "a", 2, "b"])"), " /contains [1,3]");
    BOOST_TEST_EQ(annotations_of(strings, "[1]"), " /contains []");
    BOOST_TEST_EQ(annotations_of(strings, "[]"), " /contains []");  // core, 10.3.1.3
    BOOST_TEST_EQ(annotations_of(strings, "1"), "");
    BOOST_TEST_EQ(
        annotations_of(R"({"contains": {"type": "array", "contains": true}})", "[[1, 2], 3, [4]]"),
        "/0 /contains/contains [0,1]; /2 /contains/contains [0];  /contains [0,2]");
}

void a_constant_is_annotated() {
    // after what the node's subschemas annotate
    const std::string_view every_kind = R"({
        "title": "T",
        "properties": {"a": {"default": {"b": [null]}}},
        "x-unknown": 1.5,
        "format": "date",
        "$comment": "no annotation",
        "$defs": {}
    })";
    BOOST_TEST_EQ(annotations_of(every_kind, R"({"a": 1})"),
                  R"(/a /properties/a/default {"b":[null]};  /properties ["a"];)"
                  R"(  /title "T";  /x-unknown 1.5E0;  /format "date")");
    BOOST_TEST_EQ(annotations_of(R"({"format": "no such format"})", "1"),
                  R"( /format "no such format")");
    BOOST_TEST_EQ(annotations_of(R"({"$ref": "#/$defs/a", "$defs": {"a": {"title": "A"}}})", "1"),
                  R"( /$ref/title "A")");
    // nothing for a keyword the options ignore
    const auto ignoring = validator.compile(boost::json::parse(R"({"x-a": 1})"),
                                            {.unknown = js::unknown_keywords::ignore});
    const auto outcome =
        ignoring->validate(boost::json::value(1), {.what = js::collect::errors_and_annotations});
    BOOST_TEST_EQ(outcome->annotations().size(), 0U);
}

void content_is_annotated_on_strings() {
    const std::string_view content = R"({
        "contentEncoding": "base64",
        "contentMediaType": "application/json",
        "contentSchema": {"type": "object"}
    })";
    BOOST_TEST_EQ(annotations_of(content, R"("e30=")"),
                  R"( /contentEncoding "base64";  /contentMediaType "application/json";)"
                  R"(  /contentSchema {"type":"object"})");
    BOOST_TEST_EQ(annotations_of(content, "{}"), "");
    // a keyword for every type still annotates beside them
    BOOST_TEST_EQ(annotations_of(R"({"contentEncoding": "base64", "title": "T"})", "1"),
                  R"( /title "T")");
}

void nothing_of_what_failed() {
    BOOST_TEST_EQ(annotations_of(R"({"title": "T", "type": "string"})", "1"), "invalid");
    BOOST_TEST_EQ(
        annotations_of(R"({"type": "string", "properties": {"a": {"title": "A"}}})", R"({"a": 1})"),
        "invalid");
    const std::string_view titled = R"({"anyOf": [
        {"title": "A", "type": "string"},
        {"title": "B"}
    ]})";
    BOOST_TEST_EQ(annotations_of(titled, "1"), R"( /anyOf/1/title "B")");
    BOOST_TEST_EQ(annotations_of(R"({"not": {"title": "A", "type": "string"}})", "1"), "");
    BOOST_TEST_EQ(annotations_of(R"({"if": {"title": "I", "type": "string"}})", "1"), "");
    // the set of a branch that failed goes with it
    const std::string_view branches = R"({"anyOf": [
        {"properties": {"a": true}, "required": ["b"]},
        {"patternProperties": {"a": true}}
    ]})";
    BOOST_TEST_EQ(annotations_of(branches, R"({"a": 1})"), R"( /anyOf/1/patternProperties ["a"])");
}

// A name is no value of the instance, so that nothing is annotated on it.
void nothing_on_a_property_name() {
    const std::string_view named = R"({
        "propertyNames": {"title": "N", "allOf": [{"title": "M"}]},
        "title": "T"
    })";
    BOOST_TEST_EQ(annotations_of(named, R"({"a": 1})"), R"( /title "T")");
}

void what_is_collected() {
    const std::string_view schema = R"({"title": "T", "properties": {"a": true}})";
    BOOST_TEST_EQ(annotations_of(schema, R"({"a": 1})", js::collect::errors), "");
    BOOST_TEST_EQ(annotations_of(schema, R"({"a": 1})", js::collect::everything),
                  R"( /properties ["a"];  /title "T")");
}

// The verbose report keeps what a failed node annotated, but not for a keyword that failed.
void everything_keeps_what_was_dropped() {
    const auto compiled = validator.compile(boost::json::parse(R"({
        "title": "T",
        "properties": {"a": true},
        "additionalProperties": false,
        "prefixItems": [false],
        "items": {"type": "string"},
        "contains": {"type": "integer"},
        "maxContains": 2
    })"));
    const auto names = [&](std::string_view instance) {
        const boost::json::value v = boost::json::parse(instance);
        const auto outcome = compiled->validate(v, {.what = js::collect::everything});
        BOOST_TEST(!outcome->valid());
        BOOST_TEST_EQ(outcome->annotations().size(), 0U);
        const auto report = outcome->to_json(js::output_format::verbose);
        std::string out;
        const auto& root = report->as_object();
        for (const auto& item : root.at("errors").as_array()) {
            const auto& unit = item.as_object();
            if (const auto* value = unit.if_contains("annotation")) {
                out += unit.at("keywordLocation").as_string();
                out += ' ';
                out += boost::json::serialize(*value);
                out += ';';
            }
        }
        return out;
    };
    BOOST_TEST_EQ(names(R"({"a": 1, "b": 2})"), R"(/properties ["a"];/title "T";)");
    BOOST_TEST_EQ(names("[1]"), R"(/contains [0];/title "T";)");
    BOOST_TEST_EQ(names(R"(["a", 1])"), R"(/contains [1];/title "T";)");
    BOOST_TEST_EQ(names("[1, 2, 3]"), R"(/title "T";)");
}

void the_basic_report_lists_them() {
    const auto compiled = validator.compile(boost::json::parse(R"({"title": "T"})"));
    const auto outcome =
        compiled->validate(boost::json::value(1), {.what = js::collect::errors_and_annotations});
    BOOST_TEST_EQ(*outcome->to_json(js::output_format::basic), boost::json::parse(R"({
        "valid": true,
        "annotations": [{
            "valid": true,
            "keywordLocation": "/title",
            "absoluteKeywordLocation": "urn:webcpp:root#/title",
            "instanceLocation": "",
            "annotation": "T"
        }]
    })"));
}

// ---- what it costs

// The steps is_valid takes over `schema`.
std::uint64_t quick_steps(std::string_view schema) {
    auto document = validator.load(boost::json::parse(schema));
    auto plan = js::detail::compile_plan(*document, {});
    const js::detail::compiled_schema<js::default_traits> whole{
        .document = std::move(*document),
        .code = std::move(*plan),
    };
    js::detail::flag_sink sink;
    js::detail::machine<js::default_traits, js::detail::flag_sink> run(
        whole, sink, {}, *std::pmr::get_default_resource(), {.max_depth = 8});
    BOOST_TEST(run.run(boost::json::value(1)));
    return run.steps();
}

// is_valid leaves a block at its first annotation, however many there are.
void is_valid_skips_them() {
    BOOST_TEST_EQ(quick_steps(R"({"title": "", "description": "", "default": 1, "examples": []})"),
                  quick_steps(R"({"title": ""})"));
    BOOST_TEST(quick_steps(R"({"title": ""})") <= quick_steps("{}"));
}

// A failed alternative's annotations are not even copied: what they would take is not asked for.
void a_failed_node_copies_nothing() {
    const auto bytes = [](std::string_view schema) {
        const auto compiled = validator.compile(boost::json::parse(schema));
        webcpp::test::recording_resource counted;
        const boost::json::value v(1);
        const auto outcome = compiled->validate(v, {.what = js::collect::errors_and_annotations},
                                                js::schema::allocator_type(&counted));
        BOOST_TEST(outcome->valid());
        return counted.bytes;
    };
    const std::string text(100000, 'x');
    std::string schema = R"({"anyOf": [{"type": "string", "title": ")";
    schema += text;
    schema += R"("}, true]})";
    BOOST_TEST(bytes(schema) < text.size());
}

}  // namespace

int main() {
    for (const suite_dialect& each : annotated_dialects) {
        the_official_suite(each);
    }
    the_names_an_applicator_evaluated();
    one_name_in_two_objects();
    the_items_an_applicator_evaluated();
    the_items_contains_matched();
    a_constant_is_annotated();
    content_is_annotated_on_strings();
    nothing_of_what_failed();
    nothing_on_a_property_name();
    what_is_collected();
    everything_keeps_what_was_dropped();
    the_basic_report_lists_them();
    is_valid_skips_them();
    a_failed_node_copies_nothing();
    return boost::report_errors();
}
