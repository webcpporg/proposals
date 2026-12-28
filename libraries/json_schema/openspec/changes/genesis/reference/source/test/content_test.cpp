// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The content keywords when they assert: what is decoded, parsed and checked, where an error of it
// is, how long the decoded document lives, and which limits it meets.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"
#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

const js::validator validator;

constexpr js::compile_options asserts{.formats = {}, .content_assertion = true};

js::schema compiled(std::string_view text, const js::compile_options& options = asserts) {
    auto schema = validator.compile(boost::json::parse(text), options);
    if (!schema) {
        BOOST_LIGHTWEIGHT_TEST_OSTREAM << text << ": " << schema.error().where << ' '
                                       << schema.error().what << '\n';
    }
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    return *std::move(schema);
}

// Whether `instance` is valid, which `is_valid` and `validate` agree on.
bool valid(const js::schema& s, const boost::json::value& instance) {
    const bool holds = s.is_valid(instance);
    for (const js::collect what : {js::collect::errors, js::collect::everything}) {
        const auto outcome = s.validate(instance, {.what = what});
        BOOST_TEST(outcome.has_value() && outcome->valid() == holds);
        BOOST_TEST(outcome.has_value() && outcome->errors().empty() == holds);
    }
    return holds;
}

// Whether the string `content` is valid against `schema`.
bool holds(std::string_view schema, std::string_view content,
           const js::compile_options& options = asserts) {
    return valid(compiled(schema, options), boost::json::value(content));
}

constexpr std::string_view encoding = R"({"contentEncoding": "base64"})";
constexpr std::string_view media_type = R"({"contentMediaType": "application/json"})";
constexpr std::string_view both =
    R"({"contentEncoding": "base64", "contentMediaType": "application/json"})";
constexpr std::string_view all = R"({
    "contentEncoding": "base64",
    "contentMediaType": "application/json",
    "contentSchema": {"required": ["a"]}
})";

void what_is_checked() {
    BOOST_TEST(holds(encoding, "YQ=="));
    BOOST_TEST(!holds(encoding, "YQ"));
    BOOST_TEST(holds(encoding, ""));

    BOOST_TEST(holds(media_type, R"({"a": [1, null]} )"));
    BOOST_TEST(!holds(media_type, "{"));
    BOOST_TEST(!holds(media_type, "1 2"));
    BOOST_TEST(!holds(media_type, ""));
    BOOST_TEST(!holds(media_type, "[1,]"));

    BOOST_TEST(holds(both, "e30="));   // {}
    BOOST_TEST(!holds(both, "e30"));   // {}, not padded
    BOOST_TEST(!holds(both, "ew=="));  // {
    BOOST_TEST(!holds(both, "{}"));    // JSON, not encoded
    BOOST_TEST(!holds(both, "Iv8i"));  // a string whose byte 0xFF is no UTF-8
    BOOST_TEST(!holds(both, ""));      // no bytes are no document
    BOOST_TEST(!holds(encoding, "{}"));

    BOOST_TEST(holds(all, "eyJhIjoxfQ=="));  // {"a":1}
    BOOST_TEST(!holds(all, "e30="));
}

// By default they annotate alone, and other types are never content.
void when_it_is_not() {
    const js::compile_options annotates;
    for (const std::string_view schema : {encoding, media_type, both, all}) {
        BOOST_TEST(holds(schema, "!", annotates));
        const js::schema s = compiled(schema);
        for (const std::string_view other : {"12", "null", "true", R"(["!"])", R"({"!": "!"})"}) {
            BOOST_TEST(valid(s, boost::json::parse(other)));
        }
    }
    // A media type nothing here reads leaves the encoding.
    BOOST_TEST(holds(R"({"contentMediaType": "text/html", "contentSchema": false})", "{"));
    BOOST_TEST(holds(R"({"contentEncoding": "base64", "contentMediaType": "text/html"})", "ew=="));
    BOOST_TEST(!holds(R"({"contentEncoding": "base64", "contentMediaType": "text/html"})", "{"));
    // Without a media type there is nothing for the schema (validation, section 8.5).
    BOOST_TEST(holds(R"({"contentSchema": false})", "1"));
    BOOST_TEST(holds(R"({"contentEncoding": "base64", "contentSchema": false})", "MQ=="));
}

js::schema of_media_type(std::string_view type) {
    return compiled(R"({"contentMediaType": )" + boost::json::serialize(boost::json::value(type)) +
                    R"(, "contentSchema": {"required": ["a"]}})");
}

// A media type's name has no case, and its parameters, a `charset` too, change nothing of how JSON
// is read (RFC 2045, section 5.1; RFC 8259, section 11). It annotates as it is written.
void json_however_it_is_written() {
    for (const std::string_view type : {
             "application/json",
             "Application/JSON",
             "APPLICATION/JSON",
             "application/json; charset=utf-8",
             "application/json;charset=utf-8",
             "application/json ; charset=utf-8",
             "application/json \t;v=1",
             R"(application/json; v="a;b")",
             R"(Application/Json; Charset="UTF-8")",
             "application/json;",
             "application/json ",
         }) {
        const js::schema s = of_media_type(type);
        const bool read = !valid(s, "{") && !valid(s, "{}") && valid(s, R"({"a": 1})");
        BOOST_TEST(read);
        if (!read) {
            BOOST_LIGHTWEIGHT_TEST_OSTREAM << "not read as JSON: " << type << '\n';
        }
        const boost::json::value instance(R"({"a": 1})");
        const auto outcome = s.validate(instance, {.what = js::collect::errors_and_annotations});
        webcpp::test::require(BOOST_TEST(outcome.has_value()));
        std::string_view written;
        for (const js::annotation& a : outcome->annotations()) {
            if (a.keyword_location() == "/contentMediaType") {
                written = a.value().as_string();
            }
        }
        BOOST_TEST_EQ(written, type);
    }
}

void what_only_looks_like_json() {
    for (const std::string_view type : {
             "",
             ";",
             "; application/json",
             " application/json",
             "application",
             "application/",
             "application/jso",
             "application/jsonp",
             "application/json5",
             "application/json-seq",
             "application/json-patch+json",
             "application/problem+json",
             "application/ json",
             "application/json charset=utf-8",
             "application/json, text/plain",
             "text/json",
             "text/plain; a=application/json",
             "application\x0Fjson",
             "applicatio\x0E/json",
         }) {
        const bool read = !valid(of_media_type(type), "{");
        BOOST_TEST(!read);
        if (read) {
            BOOST_LIGHTWEIGHT_TEST_OSTREAM << "read as JSON: " << type << '\n';
        }
    }
}

// The name of an encoding has no case either (RFC 2045, section 6.1).
void base64_in_any_case() {
    for (const std::string_view name : {"base64", "Base64", "BASE64", "bAsE64"}) {
        const js::schema s = compiled(R"({"contentEncoding": ")" + std::string(name) +
                                      R"(", "contentMediaType": "application/json"})");
        const bool read = !valid(s, "!") && !valid(s, "ew==") && valid(s, "e30=");
        BOOST_TEST(read);
        if (!read) {
            BOOST_LIGHTWEIGHT_TEST_OSTREAM << "not decoded: " << name << '\n';
        }
    }
}

// What a compile with `options` answers: "ok", or the refusal's code, place and text.
std::string answer(std::string_view text, const js::compile_options& options = asserts) {
    const auto schema = validator.compile(boost::json::parse(text), options);
    if (schema) {
        return "ok";
    }
    return schema.error().code.message() + " | " + std::string(schema.error().where) + " | " +
           std::string(schema.error().what);
}

// An encoding nothing here reads leaves the content unknown, so a schema that asks to check it is
// refused where it names it, and one that only describes it is not.
void an_encoding_nothing_reads() {
    const std::string refused = "the content's encoding is not one that is read | ";
    for (const std::string_view name :
         {"", "base32", "base16", "base64url", "gzip", "binary", "base64 ", "base64;", "BASE6"}) {
        const std::string text = R"({"contentEncoding": ")" + std::string(name) + R"("})";
        BOOST_TEST_EQ(answer(text), refused + "/contentEncoding | " + std::string(name));
        BOOST_TEST_EQ(answer(text, {}), "ok");
        BOOST_TEST(holds(text, "!", {}));
    }
    const std::string_view beside_others = R"({
        "contentSchema": false,
        "contentMediaType": "text/plain",
        "contentEncoding": "gzip"
    })";
    BOOST_TEST_EQ(answer(beside_others), refused + "/contentEncoding | gzip");
    const std::string_view inside = R"({
        "properties": {"a/b": {"anyOf": [true, {"contentEncoding": "x"}]}}
    })";
    BOOST_TEST_EQ(answer(inside), refused + "/properties/a~1b/anyOf/1/contentEncoding | x");
    const std::string_view in_a_resource = R"({
        "$ref": "urn:a",
        "$defs": {"a": {"$id": "urn:a", "contentEncoding": "x"}}
    })";
    BOOST_TEST_EQ(answer(in_a_resource), refused + "urn:a#/contentEncoding | x");
    // Not where no instance is asked, nor in a dialect that has no such keyword.
    BOOST_TEST_EQ(answer(R"({"$defs": {"a": {"contentEncoding": "gzip"}}})"), "ok");
    js::compile_options older = asserts;
    older.default_dialect = js::dialect::draft6;
    BOOST_TEST_EQ(answer(R"({"contentEncoding": "gzip"})", older), "ok");
    older.default_dialect = js::dialect::draft7;
    BOOST_TEST_EQ(answer(R"({"contentEncoding": "gzip"})", older),
                  refused + "/contentEncoding | gzip");
}

// Each dialect asserts the keywords it has: `contentSchema` is of 2019-09 and after, the two others
// of draft 7 and after.
void in_each_dialect() {
    const auto under = [](js::dialect d, std::string_view content) {
        js::compile_options options = asserts;
        options.default_dialect = d;
        return holds(all, content, options);
    };
    for (const js::dialect d : {js::dialect::draft2020_12, js::dialect::draft2019_09}) {
        BOOST_TEST(!under(d, "e30="));
        BOOST_TEST(!under(d, "!"));
    }
    BOOST_TEST(under(js::dialect::draft7, "e30="));
    BOOST_TEST(!under(js::dialect::draft7, "!"));
    BOOST_TEST(under(js::dialect::draft6, "!"));
    BOOST_TEST(under(js::dialect::draft4, "!"));
}

// Numbers are read to the nearest double, as `js::parse` reads them.
void its_numbers_are_exact() {
    for (const std::string_view number : {
             "0.1",
             "123456789012345678",
             "8.41e+21",
             "9.5367431640625e-7",
             "2.2250738585072011e-308",
             "1.7976931348623157e308",
         }) {
        const std::string schema =
            R"({"contentMediaType": "application/json", "contentSchema": {"const": )" +
            std::string(number) + "}}";
        const auto parsed = js::parse(schema);
        webcpp::test::require(BOOST_TEST(parsed.has_value()));
        const auto s = validator.compile(*parsed, asserts);
        webcpp::test::require(BOOST_TEST(s.has_value()));
        BOOST_TEST(valid(*s, boost::json::value(number)));
    }
}

// The errors of a document inside a string: each at the keyword that found it, the schema's own
// after its subschemas', and each place in the document after the string's.
void where_an_error_is() {
    const js::schema s = compiled(R"({
        "properties": {
            "p": {
                "contentEncoding": "base64",
                "contentMediaType": "application/json",
                "contentSchema": {"properties": {"a": {"items": {"type": "string"}}}}
            }
        }
    })");
    const auto check = [&s](std::string_view content) {
        const boost::json::value instance{{"p", content}};
        const auto outcome = s.validate(instance);
        webcpp::test::require(BOOST_TEST(outcome.has_value()));
        std::string said;
        for (const js::error& e : outcome->errors()) {
            said += e.kind() == js::error_kind::content ? "content" : "other";
            said += " " + std::string(e.instance_location()) + " " +
                    std::string(e.keyword_location()) + " " + boost::json::serialize(e.expected()) +
                    " " + boost::json::serialize(e.received()) + "\n";
        }
        return said;
    };
    const std::string above = R"(other  /properties {"p":)";
    const auto starts = [&check](std::string_view content, std::string_view expected) {
        const std::string said = check(content);
        BOOST_TEST_EQ(said.substr(0, expected.size()), expected);
    };
    starts("!", "content /p /properties/p/contentEncoding \"base64\" \"!\"\n" + above);
    starts("ew==",
           "content /p /properties/p/contentMediaType \"application/json\" \"ew==\"\n" + above);
    starts("eyJhIjpbIngiLDFdfQ==",  // {"a":["x",1]}
           "other /p/a/1 /properties/p/contentSchema/properties/a/items/type \"string\" 1\n"
           "other /p/a /properties/p/contentSchema/properties/a/items {\"type\":\"string\"} "
           "[\"x\",1]\n"
           "other /p /properties/p/contentSchema/properties "
           "{\"a\":{\"items\":{\"type\":\"string\"}}} {\"a\":[\"x\",1]}\n"
           "content /p /properties/p/contentSchema "
           "{\"properties\":{\"a\":{\"items\":{\"type\":\"string\"}}}} "
           "\"eyJhIjpbIngiLDFdfQ==\"\n" +
               above);
}

// What passes annotates, the schema's subschemas too, and what failed does not.
void what_is_annotated() {
    const auto annotated = [](std::string_view schema, std::string_view content, js::collect what) {
        const js::schema s = compiled(schema);
        const boost::json::value instance(content);
        const auto outcome = s.validate(instance, {.what = what});
        webcpp::test::require(BOOST_TEST(outcome.has_value()));
        std::string said;
        for (const js::annotation& a : outcome->annotations()) {
            said += std::string(a.instance_location()) + " " + std::string(a.keyword_location()) +
                    " " + boost::json::serialize(a.value()) + "; ";
        }
        return said;
    };
    constexpr auto annotations = js::collect::errors_and_annotations;
    const std::string_view titled = R"({
        "contentEncoding": "base64",
        "contentMediaType": "application/json",
        "contentSchema": {"title": "T", "items": {"title": "I"}}
    })";
    BOOST_TEST_EQ(annotated(titled, "WzFd", annotations),  // [1]
                  "/0 /contentSchema/items/title \"I\";  /contentSchema/items true;  "
                  "/contentSchema/title \"T\";  /contentEncoding \"base64\";  /contentMediaType "
                  "\"application/json\";  /contentSchema {\"title\":\"T\",\"items\":{\"title\":"
                  "\"I\"}}; ");
    BOOST_TEST_EQ(annotated(titled, "!", annotations), "");
    // A name has no annotation, and neither has what is inside it.
    const js::schema names = compiled(R"({"propertyNames": {
        "contentMediaType": "application/json",
        "contentSchema": {"title": "T", "propertyNames": {"title": "U"}, "items": {"title": "I"}}
    }})");
    const boost::json::value members{{"[1]", 1}, {R"({"a": 1})", 1}};
    const auto outcome = names.validate(members, {.what = annotations});
    webcpp::test::require(BOOST_TEST(outcome.has_value() && outcome->valid()));
    BOOST_TEST(outcome->annotations().empty());
}

// The verbose report's units at the keyword `location`: whether each holds, and its annotation.
std::string reported_of(const js::schema& s, const boost::json::value& v,
                        std::string_view location) {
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

// The report of everything has the keywords before the step that failed, and none after it.
void what_is_reported() {
    const js::schema s = compiled(all);
    const auto of = [&s](std::string_view content) {
        const boost::json::value instance(content);
        return reported_of(s, instance, "/contentEncoding") + " " +
               reported_of(s, instance, "/contentMediaType") + " " +
               reported_of(s, instance, "/contentSchema");
    };
    BOOST_TEST_EQ(of("!"), "fails;  ");
    BOOST_TEST_EQ(of("ew=="), R"(holds "base64"; fails; )");
    BOOST_TEST_EQ(of("e30="), R"(holds "base64"; holds "application/json"; fails;fails;)");
    BOOST_TEST_EQ(of("eyJhIjoxfQ=="),
                  R"(holds "base64"; holds "application/json"; holds {"required":["a"]};holds;)");
    // Both times the subschema's unit is there too, at the same location.
    // Another keyword's failure is not the content's.
    BOOST_TEST_EQ(reported_of(compiled(R"({"contentEncoding": "base64", "minLength": 9})"),
                              "YQ==", "/contentEncoding"),
                  R"(holds "base64";)");
    const js::schema deep = compiled(media_type);
    BOOST_TEST_EQ(reported_of(deep, boost::json::value(std::string(300, '[')), "/contentMediaType"),
                  "fails;");
    // On a name each holds without an annotation.
    const js::schema names = compiled(R"({"propertyNames": )" + std::string(all) + "}");
    const boost::json::value name{{"eyJhIjoxfQ==", 1}};
    BOOST_TEST_EQ(reported_of(names, name, "/propertyNames/contentEncoding"), "holds;");
    BOOST_TEST_EQ(reported_of(names, name, "/propertyNames/contentMediaType"), "holds;");
}

// The verdict is a keyword's like any other's, whatever is around it.
void in_any_applicator() {
    const auto around = [](std::string_view before, std::string_view after) {
        return std::string(before) + std::string(all) + std::string(after);
    };
    constexpr std::string_view good = "eyJhIjoxfQ==";
    constexpr std::string_view bad = "e30=";
    BOOST_TEST(!holds(around(R"({"not": )", "}"), good));
    BOOST_TEST(holds(around(R"({"not": )", "}"), bad));
    BOOST_TEST(holds(around(R"({"anyOf": [{"maxLength": 4}, )", "]}"), bad));
    BOOST_TEST(!holds(around(R"({"anyOf": [{"maxLength": 3}, )", "]}"), bad));
    BOOST_TEST(!holds(around(R"({"oneOf": [true, )", "]}"), good));
    BOOST_TEST(holds(around(R"({"if": )", R"(, "then": {"minLength": 9}, "else": false})"), good));
    BOOST_TEST(!holds(around(R"({"if": )", R"(, "then": true, "else": false})"), bad));
    const js::schema items = compiled(around(R"({"items": )", "}"));
    BOOST_TEST(valid(items, boost::json::value{good, good}));
    BOOST_TEST(!valid(items, boost::json::value{good, bad, good}));
    // The document is not the instance: what is evaluated in it is not in what is around it.
    BOOST_TEST(!valid(compiled(R"({
        "properties": {"p": {
            "contentMediaType": "application/json",
            "contentSchema": {"properties": {"q": true}, "unevaluatedProperties": false}
        }},
        "unevaluatedProperties": false
    })"),
                      boost::json::value{{"p", R"({"q": 1})"}, {"q", 1}}));
}

// A document in a string of a document, to any number of them.
void a_document_in_a_document() {
    const js::schema s = compiled(R"({
        "contentMediaType": "application/json",
        "contentSchema": {"anyOf": [{"$ref": "#"}, false]},
        "not": {"type": "number", "minimum": 5}
    })");
    std::string good = "1";
    std::string bad = "7";
    for (int i = 0; i < 6; ++i) {
        good = boost::json::serialize(boost::json::value(good));
        bad = boost::json::serialize(boost::json::value(bad));
        BOOST_TEST(valid(s, boost::json::value(good)));
        BOOST_TEST(!valid(s, boost::json::value(bad)));
    }
}

// A name may hold a document that has names: the one outside is still there after them.
void names_inside_a_name() {
    const js::schema s = compiled(R"({
        "propertyNames": {
            "allOf": [
                {
                    "contentMediaType": "application/json",
                    "contentSchema": {"propertyNames": {"maxLength": 2}}
                },
                {"pattern": "^[{]"},
                {"maxLength": 12}
            ]
        }
    })");
    const boost::json::value good{{R"({"ab": 1})", 1}, {R"({"c": 1})", 1}};
    BOOST_TEST(valid(s, good));
    BOOST_TEST(!valid(s, boost::json::value{{R"({"abc": 1})", 1}}));
    BOOST_TEST(!valid(s, boost::json::value{{"[1]", 1}}));
    // Each error keeps the name it is about.
    const boost::json::value instance{{R"({"abc": 1, "ab": 12})", 1}};
    const auto outcome = s.validate(instance);
    webcpp::test::require(BOOST_TEST(outcome.has_value()));
    std::string received;
    for (const js::error& e : outcome->errors()) {
        if (e.kind() == js::error_kind::max_length || e.kind() == js::error_kind::content) {
            received += boost::json::serialize(e.received()) + " ";
        }
    }
    BOOST_TEST_EQ(received, R"("abc" "{\"abc\": 1, \"ab\": 12}" "{\"abc\": 1, \"ab\": 12}" )");
}

std::string nested(std::size_t depth) {
    return std::string(depth, '[') + std::string(depth, ']');
}

// Past the parser's own bound nobody can say whether it is JSON: a limit, which rejects wherever it
// is, and is told as one.
void too_deep_to_read() {
    BOOST_TEST(holds(media_type, nested(256)));
    BOOST_TEST(!holds(media_type, nested(257)));
    BOOST_TEST(!holds(R"({"not": {"contentMediaType": "application/json"}})", nested(256)));
    const js::schema s = compiled(R"({"not": {"contentMediaType": "application/json"}})");
    const boost::json::value deep(nested(257));
    BOOST_TEST(!valid(s, deep));
    const auto outcome = s.validate(deep);
    webcpp::test::require(BOOST_TEST(outcome.has_value() && outcome->errors().size() == 1));
    const js::error& e = outcome->errors()[0];
    BOOST_TEST(e.kind() == js::error_kind::depth_limit);
    BOOST_TEST_EQ(e.keyword_location(), "/not/contentMediaType");
    BOOST_TEST_EQ(std::get<std::uint64_t>(e.details().value), 256U);
}

// Whether content of `depth` arrays is valid with that bound; when it is not, the error says it.
bool read_within(std::string_view schema, std::size_t depth, js::content_depth bound) {
    const js::schema s = compiled(schema);
    const boost::json::value instance(nested(depth));
    const js::validate_options options{.max_content_depth = bound};
    const bool holds = s.is_valid(instance, options);
    const auto outcome = s.validate(instance, options);
    webcpp::test::require(BOOST_TEST(outcome.has_value() && outcome->valid() == holds));
    if (!holds) {
        webcpp::test::require(BOOST_TEST(!outcome->errors().empty()));
        const js::error& e = outcome->errors()[0];
        BOOST_TEST(e.kind() == js::error_kind::depth_limit);
        BOOST_TEST_EQ(std::get<std::uint64_t>(e.details().value), bound.levels());
    }
    return holds;
}

// `max_content_depth` lowers the bound, or raises it for a program that has the stack.
void how_deep_it_is_read() {
    constexpr std::string_view applied = R"({
        "contentMediaType": "application/json",
        "contentSchema": {"$ref": "#/$defs/any"},
        "$defs": {"any": {"type": "array", "items": {"$ref": "#/$defs/any"}}}
    })";
    for (const std::string_view schema : {media_type, applied}) {
        BOOST_TEST(read_within(schema, 3, js::content_depth{3}));
        BOOST_TEST(!read_within(schema, 4, js::content_depth{3}));
        BOOST_TEST(read_within(schema, 256, js::content_depth()));
        BOOST_TEST(!read_within(schema, 257, js::content_depth()));
        BOOST_TEST(read_within(schema, 300, js::content_depth::unchecked(300)));
        BOOST_TEST(!read_within(schema, 301, js::content_depth::unchecked(300)));
    }
}

// A scalar is no level; and what `not` drops is told again by a second run, as deep as the first.
void the_edges_of_how_deep() {
    const js::schema s = compiled(media_type);
    BOOST_TEST(s.is_valid("1", {.max_content_depth = js::content_depth{0}}));
    BOOST_TEST(!s.is_valid("[]", {.max_content_depth = js::content_depth{0}}));
    const js::schema refused = compiled(R"({"not": {"contentMediaType": "application/json"}})");
    const boost::json::value four(nested(4));
    const auto outcome = refused.validate(four, {.max_content_depth = js::content_depth{3}});
    webcpp::test::require(BOOST_TEST(outcome.has_value() && outcome->errors().size() == 1));
    BOOST_TEST_EQ(std::get<std::uint64_t>(outcome->errors()[0].details().value), 3U);
}

// The document is a level below its string, and `max_depth` counts on through it.
void the_depth_of_a_document() {
    const js::schema s = compiled(R"({
        "items": {
            "contentMediaType": "application/json",
            "contentSchema": {"$ref": "#/$defs/any"}
        },
        "$defs": {"any": {"items": {"$ref": "#/$defs/any"}}}
    })");
    // the list 0, its item 1, the document 2, and its two inner arrays 3 and 4
    BOOST_TEST(s.is_valid(boost::json::value(boost::json::array{nested(3)}), {.max_depth = 4}));
    BOOST_TEST(!s.is_valid(boost::json::value(boost::json::array{nested(3)}), {.max_depth = 3}));
    BOOST_TEST(!s.is_valid(boost::json::value(boost::json::array{"1"}), {.max_depth = 1}));
}

// A reference through the document consumes the string, and one in it that does not is a cycle, but
// only where the schema runs.
void cycles_through_a_document() {
    const std::string_view text = R"({
        "contentMediaType": "application/json",
        "contentSchema": {"$ref": "#/contentSchema"}
    })";
    const auto refused = validator.compile(boost::json::parse(text), asserts);
    BOOST_TEST(refused.has_error() && refused.error().code == js::errc::reference_cycle);
    BOOST_TEST(validator.compile(boost::json::parse(text)).has_value());
    // The same without a media type, beside which the schema never runs.
    BOOST_TEST(validator
                   .compile(boost::json::parse(R"({"contentSchema": {"$ref": "#/contentSchema"}})"),
                            asserts)
                   .has_value());
    // A pattern in it is compiled when it runs.
    const std::string_view pattern = R"({
        "contentMediaType": "application/json",
        "contentSchema": {"pattern": "("}
    })";
    const auto invalid = validator.compile(boost::json::parse(pattern), asserts);
    BOOST_TEST(invalid.has_error() && invalid.error().code == js::errc::invalid_regex);
}

// Everything is in the validation's allocator, and given back: by `is_valid` as it returns, and by
// `validate` with the outcome, whose errors point into the document.
void its_memory() {
    webcpp::test::counting_resource other;
    std::pmr::memory_resource* const before = std::pmr::set_default_resource(&other);
    webcpp::test::counting_resource memory;
    const std::pmr::polymorphic_allocator<std::byte> allocator(&memory);
    {
        const js::schema s = compiled(R"({"items": {
            "contentEncoding": "base64",
            "contentMediaType": "application/json",
            "contentSchema": {"items": {"type": "string"}}
        }})");
        // ["xx...x"] and [1], each too long for a buffer
        std::string good = "WyJ4";
        for (int i = 0; i < 400; ++i) {
            good += "eHh4";
        }
        good += "Il0=";
        const boost::json::value instance{good, "WzFd", good};
        const std::size_t outside = other.allocations;
        BOOST_TEST(!s.is_valid(instance, {}, allocator));
        BOOST_TEST_EQ(memory.live, 0U);
        BOOST_TEST_GT(memory.allocations, 0U);
        std::optional<js::outcome> outcome;
        {
            auto validated = s.validate(instance, js::validate_options(), allocator);
            webcpp::test::require(BOOST_TEST(validated.has_value()));
            outcome.emplace(*std::move(validated));
        }
        BOOST_TEST_EQ(boost::json::serialize(outcome->errors()[0].received()), "1");
        BOOST_TEST_EQ(outcome->errors()[0].instance_location(), "/1/0");
        outcome.reset();
        BOOST_TEST_EQ(memory.live, 0U);
        BOOST_TEST_EQ(other.allocations, outside);
        // An encoding alone is read where it is.
        const js::schema bytes = compiled(encoding);
        const std::size_t taken = memory.allocations;
        const boost::json::value text(good);
        BOOST_TEST(bytes.is_valid(text, {}, allocator));
        BOOST_TEST_EQ(memory.allocations, taken);
    }
    std::pmr::set_default_resource(before);
}

// A JSON array of 100,000 bytes of text, whose items are strings but the last, `last`.
std::string big(std::string_view last) {
    std::string text = "[";
    for (int i = 0; i < 100; ++i) {
        text += '"' + std::string(1'000, 'x') + "\",";
    }
    return text.append(last) + ']';
}

// What an outcome of `instance` against `text` holds of its allocator, and what it took at most.
struct memory_use {
    std::size_t held = 0;
    std::size_t peak = 0;
};

memory_use use_of(std::string_view text, const boost::json::value& instance, bool valid,
                  js::collect what = js::collect::errors) {
    const js::schema s = compiled(text);
    webcpp::test::counting_resource memory;
    memory_use use;
    {
        const std::pmr::polymorphic_allocator<std::byte> allocator(&memory);
        const auto outcome = s.validate(instance, {.what = what}, allocator);
        BOOST_TEST(outcome.has_value() && outcome->valid() == valid);
        use = {.held = memory.live, .peak = memory.peak};
    }
    BOOST_TEST_EQ(memory.live, 0U);
    return use;
}

constexpr std::string_view strings = R"({
    "contentMediaType": "application/json",
    "contentSchema": {"items": {"type": "string"}}
})";

// An outcome keeps a document for the errors that point into it, and no other.
void kept_for_its_errors_alone() {
    const std::string good = big(R"("")");
    const std::string wrong = big("1");
    const std::size_t one = good.size();
    const std::size_t little = one / 4;
    BOOST_TEST_LT(use_of(strings, boost::json::value(good), true).held, little);
    BOOST_TEST_LT(use_of(strings, boost::json::value(good), true, js::collect::everything).held,
                  one);  // the units it holds are of the record
    BOOST_TEST_GT(use_of(strings, boost::json::value(wrong), false).held, one);
    // One error alone, about the whole document.
    const std::string_view object = R"({
        "contentMediaType": "application/json",
        "contentSchema": {"type": "object"}
    })";
    BOOST_TEST_GT(use_of(object, boost::json::value(good), false).held, one);

    // Of a list, the wrong ones; and a valid one is freed before the next is read.
    const std::string list = R"({"items": )" + std::string(strings) + '}';
    const memory_use valid = use_of(list, boost::json::array{good, good, good, good, good}, true);
    BOOST_TEST_LT(valid.held, little);
    BOOST_TEST_LT(valid.peak, 3 * one);
    const memory_use mixed = use_of(list, boost::json::array{good, wrong, good, wrong}, false);
    BOOST_TEST_GT(mixed.held, 2 * one);
    BOOST_TEST_LT(mixed.held, 3 * one);
}

// Nor for errors that do not count, unless the outcome was asked for everything.
void freed_with_its_errors() {
    const boost::json::value wrong(big("1"));
    const std::size_t one = wrong.get_string().size();
    const std::size_t little = one / 4;
    const std::string dropped = R"({"anyOf": [)" + std::string(strings) + ", true]}";
    BOOST_TEST_LT(use_of(dropped, wrong, true).held, little);
    BOOST_TEST_GT(use_of(dropped, wrong, true, js::collect::everything).held, one);
    BOOST_TEST_LT(use_of(R"({"not": )" + std::string(strings) + '}', wrong, true).held, little);

    // A second run, which keeps the alternatives of the first: its documents alone.
    const std::string again =
        R"({"anyOf": [)" + std::string(strings) + ',' + std::string(strings) + "]}";
    const memory_use twice = use_of(again, wrong, false);
    BOOST_TEST_GT(twice.held, 2 * one);
    BOOST_TEST_LT(twice.held, 3 * one);
    // One the first run kept goes before the second begins.
    const std::string beside =
        R"({"allOf": [)" + std::string(strings) + R"(, {"anyOf": [false, false]}]})";
    const memory_use once = use_of(beside, wrong, false);
    BOOST_TEST_GT(once.held, one);
    BOOST_TEST_LT(once.peak, 2 * one);
}

// Each error has its value, whichever documents went.
void what_an_error_points_to() {
    const js::schema s = compiled(R"({"items": {"anyOf": [
        {
            "contentMediaType": "application/json",
            "contentSchema": {"items": {
                "contentMediaType": "application/json",
                "contentSchema": {"items": {"type": "string"}}
            }}
        },
        {"type": "null"}
    ]}})");
    // each a list of documents, whose own last item is wrong
    const boost::json::value instance{R"(["[\"a\"]", "[\"b\", 7]"])", R"(["[]"])", R"(["[8]"])"};
    for (const js::collect what : {js::collect::errors, js::collect::everything}) {
        const auto outcome = s.validate(instance, {.what = what});
        webcpp::test::require(BOOST_TEST(outcome.has_value() && !outcome->valid()));
        std::string received;
        for (const js::error& e : outcome->errors()) {
            if (e.kind() == js::error_kind::type &&
                e.keyword_location().find("/0/") != std::string_view::npos) {
                received += boost::json::serialize(e.received()) + ' ';
            }
        }
        BOOST_TEST_EQ(received, "7 8 ");
        // Those that do not count too, which the record has.
        for (const js::error& e : outcome->state().events.recorded_errors()) {
            BOOST_TEST(!boost::json::serialize(e.received()).empty());
        }
    }
}

// The first limit reached is told again at the end when its error was dropped: its document stays.
void a_limit_dropped_with_its_document() {
    const js::schema s = compiled(R"({"not": {
        "contentMediaType": "application/json",
        "contentSchema": {"items": {"items": true}}
    }})");
    const boost::json::value instance(R"([["a limit's value", 2]])");
    const auto outcome = s.validate(instance, {.max_depth = 2});
    webcpp::test::require(BOOST_TEST(outcome.has_value() && outcome->errors().size() == 1));
    const js::error& e = outcome->errors()[0];
    BOOST_TEST(e.kind() == js::error_kind::depth_limit);
    BOOST_TEST_EQ(e.instance_location(), "/0/0");
    BOOST_TEST_EQ(boost::json::serialize(e.received()), R"("a limit's value")");
}

// `is_valid` holds one document at a time, whether its schema was applied or it was refused.
void one_document_at_a_time() {
    const js::schema s = compiled(R"({"items": {"anyOf": [
        {"contentMediaType": "application/json", "contentSchema": false},
        true
    ]}})");
    const auto peak = [&s](std::string_view content, std::size_t count) {
        webcpp::test::counting_resource memory;
        const std::pmr::polymorphic_allocator<std::byte> allocator(&memory);
        const boost::json::value instance(boost::json::array(count, boost::json::value(content)));
        BOOST_TEST(s.is_valid(instance, {}, allocator));
        BOOST_TEST_EQ(memory.live, 0U);
        return memory.peak;
    };
    for (const std::string_view content : {R"(["read"])", R"(["refused")"}) {
        BOOST_TEST_EQ(peak(content, 100), peak(content, 1));
    }
}

// What checks a schema annotates its content alone: the option is about the schema's instances.
void the_check_of_a_schema() {
    js::registry registry;
    const auto meta = js::parse(R"({
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": "urn:m",
        "properties": {
            "default": {"contentMediaType": "application/json"},
            "title": {"contentEncoding": "gzip"}
        }
    })");
    BOOST_TEST(registry.add("urn:m", *meta).has_value());
    js::compile_options options = asserts;
    options.registry = &registry;
    BOOST_TEST(
        validator
            .compile(boost::json::parse(R"({"$schema": "urn:m", "default": "{", "title": "!"})"),
                     options)
            .has_value());
}

}  // namespace

int main() {
    what_is_checked();
    when_it_is_not();
    json_however_it_is_written();
    what_only_looks_like_json();
    base64_in_any_case();
    an_encoding_nothing_reads();
    in_each_dialect();
    its_numbers_are_exact();
    where_an_error_is();
    what_is_annotated();
    what_is_reported();
    in_any_applicator();
    a_document_in_a_document();
    names_inside_a_name();
    too_deep_to_read();
    how_deep_it_is_read();
    the_edges_of_how_deep();
    the_depth_of_a_document();
    cycles_through_a_document();
    its_memory();
    kept_for_its_errors_alone();
    freed_with_its_errors();
    what_an_error_points_to();
    a_limit_dropped_with_its_document();
    one_document_at_a_time();
    the_check_of_a_schema();
    return boost::report_errors();
}
