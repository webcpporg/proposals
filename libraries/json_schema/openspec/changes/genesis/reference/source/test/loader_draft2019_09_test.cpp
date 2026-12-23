// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Draft 2019-09 loaded: both forms of `items`, `$recursiveRef` and `$recursiveAnchor`, the names
// an anchor may have, its vocabularies, and the older names it still reads.

#include <webcpp/json_schema.hpp>

#include "loader_drafts.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <string>
#include <string_view>
#include <variant>

namespace {

namespace test = webcpp::test;
namespace js = webcpp::json_schema;
namespace ir = js::ir;
using k = ir::keyword_kind;

constexpr js::dialect draft2019 = js::dialect::draft2019_09;

const ir::dynamic_reference& recursive_ref(const ir::document& d) {
    const auto& items = std::get<ir::subschema>(test::find(d, k::items)->data);
    return std::get<ir::dynamic_reference>(d.find(items.schema, k::dynamic_ref)->data);
}

void recursion() {
    const auto d =
        test::loaded(draft2019, R"({"$recursiveAnchor": true, "items": {"$recursiveRef": "#"}})");
    BOOST_TEST(d.resources()[0].recursive_anchor);
    BOOST_TEST_EQ(d.keywords(d.root()).size(), 1U);
    if (BOOST_TEST_EQ(d.anchors().size(), 1U)) {
        BOOST_TEST(d.anchors()[0].dynamic);
        BOOST_TEST(d.anchors()[0].target == d.root());
        BOOST_TEST_EQ(d.string(d.anchors()[0].name), "");
    }
    const ir::dynamic_reference& r = recursive_ref(d);
    BOOST_TEST(r.form == ir::dynamic_form::recursive);
    BOOST_TEST(r.bookended);
    BOOST_TEST(r.initial_target == d.root());
    BOOST_TEST_EQ(d.string(r.anchor), "");
    BOOST_TEST(d.check().has_value());
}

// Without a `true` at the root of the resource, the reference is a plain one.
void recursion_without_an_anchor() {
    for (const char* text : {
             R"({"items": {"$recursiveRef": "#"}})",
             R"({"$recursiveAnchor": false, "items": {"$recursiveRef": "#"}})",
             R"({"items": {"$recursiveRef": "#", "$recursiveAnchor": true}})",
         }) {
        const auto d = test::loaded(draft2019, text);
        BOOST_TEST(!d.resources()[0].recursive_anchor);
        BOOST_TEST(d.anchors().empty());
        BOOST_TEST(!recursive_ref(d).bookended);
        BOOST_TEST(recursive_ref(d).form == ir::dynamic_form::recursive);
    }
    // A target that is no root of a resource has no anchor of its own.
    const auto inner = test::loaded(draft2019, R"({"$recursiveAnchor": true, "$defs": {"a": {}},
                                                   "items": {"$recursiveRef": "#/$defs/a"}})");
    BOOST_TEST(!recursive_ref(inner).bookended);
    BOOST_TEST_EQ(
        test::refused(draft2019, R"({"$recursiveAnchor": "a"})"),
        test::refusal(js::errc::invalid_keyword_value, "/$recursiveAnchor", "$recursiveAnchor"));
    BOOST_TEST_EQ(
        test::refused(draft2019, R"({"$recursiveRef": 1})"),
        test::refusal(js::errc::invalid_keyword_value, "/$recursiveRef", "$recursiveRef"));
}

void its_own_keywords() {
    const auto d = test::loaded(draft2019, R"({"prefixItems": [true], "$dynamicRef": "#a",
        "$dynamicAnchor": "a", "minContains": 0, "unevaluatedItems": true, "contentSchema": {},
        "dependentRequired": {}, "deprecated": true})");
    BOOST_TEST_EQ(test::count(d, k::unknown), 3U);  // 2020-12's three, which annotate
    BOOST_TEST_EQ(d.keywords(d.root()).size(), 8U);
    BOOST_TEST(d.anchors().empty());
    BOOST_TEST_EQ(js::detail::dialect_machinery<js::draft2019_09>::keywords().size(), 54U);

    // A `$ref` hides nothing, and an `$id` has no fragment.
    const auto beside =
        test::loaded(draft2019, R"({"$ref": "#/$defs/a", "minimum": 5, "$defs": {"a": {}}})");
    BOOST_TEST(test::find(beside, k::minimum) != nullptr);
    BOOST_TEST_EQ(test::refused(draft2019, R"({"$id": "http://o/a#b"})"),
                  test::refusal(js::errc::invalid_uri, "/$id", "http://o/a#b"));
}

// 2019-09's names begin with a letter and may have a colon; 2020-12's may begin with `_`.
void anchor_names() {
    const auto d = test::loaded(draft2019, R"({"$anchor": "a:b", "allOf": [{"$ref": "#a:b"}]})");
    BOOST_TEST_EQ(d.anchors().size(), 1U);
    BOOST_TEST_EQ(test::refused(draft2019, R"({"$anchor": "_a"})"),
                  test::refusal(js::errc::invalid_keyword_value, "/$anchor", "$anchor"));
    BOOST_TEST_EQ(test::refused(js::dialect::draft2020_12, R"({"$anchor": "a:b"})"),
                  test::refusal(js::errc::invalid_keyword_value, "/$anchor", "$anchor"));
    BOOST_TEST_EQ(test::refused(js::dialect::draft2020_12, R"({"$anchor": "_a"})"), "ok");
}

void older_names() {
    const auto d =
        test::loaded(draft2019, R"({"definitions": {}, "dependencies": {"a": ["b"], "c": {}}})");
    BOOST_TEST_EQ(test::name_of(d, k::defs), "definitions");
    BOOST_TEST_EQ(test::name_of(d, k::dependent_required), "dependencies");
    BOOST_TEST_EQ(test::name_of(d, k::dependent_schemas), "dependencies");
    BOOST_TEST_EQ(
        test::refused(draft2019, R"({"$defs": {}, "definitions": {}})"),
        test::refusal(js::errc::duplicate_keyword, "/definitions", "definitions and $defs"));
}

// A custom meta-schema of 2019-09 names the vocabularies its schemas are read with.
void vocabularies() {
    js::registry registry;
    const std::string meta = R"({"$schema": "https://json-schema.org/draft/2019-09/schema",
        "$vocabulary": {"https://json-schema.org/draft/2019-09/vocab/core": true,
                        "https://json-schema.org/draft/2019-09/vocab/applicator": true,
                        "https://json-schema.org/draft/2019-09/vocab/format": false)";
    BOOST_TEST(registry.add("http://o/meta", boost::json::parse(meta + "}}")).has_value());
    BOOST_TEST(
        registry
            .add("http://o/later",
                 boost::json::parse(
                     meta + R"(, "https://json-schema.org/draft/2020-12/vocab/core": true}})"))
            .has_value());
    const auto d = test::drafts.load(boost::json::parse(R"({"$schema": "http://o/meta",
        "minimum": 10, "properties": {}, "unevaluatedItems": true, "format": "uri"})"),
                                     {.registry = &registry});
    if (BOOST_TEST(d.has_value())) {
        BOOST_TEST(d->resources()[0].source_dialect == draft2019);
        BOOST_TEST_EQ(test::name_of(*d, k::unknown), "minimum");
        BOOST_TEST_EQ(test::count(*d, k::unknown), 1U);
        BOOST_TEST(test::find(*d, k::unevaluated_items) != nullptr);
        BOOST_TEST(test::find(*d, k::format) != nullptr);
    }
    const auto later = test::drafts.load(boost::json::parse(R"({"$schema": "http://o/later"})"),
                                         {.registry = &registry});
    BOOST_TEST(!later.has_value() && later.error().code == js::errc::unknown_vocabulary);
}

// The value of 2019-09's `format` vocabulary says whether `format` asserts (validation, section
// 7.2.2), as no other vocabulary's does; the official meta-schema's is `false`.
void the_format_vocabulary() {
    js::registry registry;
    for (const std::string_view value : {"true", "false"}) {
        const std::string uri = "urn:format-" + std::string(value);
        const std::string meta = R"({"$schema": "https://json-schema.org/draft/2019-09/schema",
            "$vocabulary": {"https://json-schema.org/draft/2019-09/vocab/format": )";
        BOOST_TEST(
            registry.add(uri, boost::json::parse(meta + std::string(value) + "}}")).has_value());
        const auto s = test::drafts.compile(
            boost::json::parse(R"({"$schema": ")" + uri + R"(", "format": "date"})"),
            {.registry = &registry});
        test::require(BOOST_TEST(s.has_value()));
        BOOST_TEST(s->is_valid(boost::json::value("2026-12-23")));
        BOOST_TEST_EQ(s->is_valid(boost::json::value("2026-13-01")), value == "false");
    }
    const auto official = test::drafts.compile(boost::json::parse(
        R"({"$schema": "https://json-schema.org/draft/2019-09/schema", "format": "date"})"));
    test::require(BOOST_TEST(official.has_value()));
    BOOST_TEST(official->is_valid(boost::json::value("2026-13-01")));
}

}  // namespace

int main() {
    test::items_forms(draft2019);
    test::fields(draft2019);
    test::schema_uri_spellings(draft2019, "https://json-schema.org/draft/2019-09/schema",
                               "https://json-schema.org/draft/2019-09/schema/");
    recursion();
    recursion_without_an_anchor();
    its_own_keywords();
    anchor_names();
    older_names();
    vocabularies();
    the_format_vocabulary();
    return boost::report_errors();
}
