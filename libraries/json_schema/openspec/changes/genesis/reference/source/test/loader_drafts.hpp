// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What the loader tests of the older dialects share: how a schema is loaded and asked, and the
// cases of what drafts 4, 6 and 7 read alike, written with `$id` and asked of draft 4 with `id`.

#ifndef WEBCPP_TEST_JSON_SCHEMA_LOADER_DRAFTS_HPP
#define WEBCPP_TEST_JSON_SCHEMA_LOADER_DRAFTS_HPP

#include <webcpp/json_schema/validator/validator.hpp>

#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>

namespace webcpp::test {

namespace js = webcpp::json_schema;
namespace ir = js::ir;

inline const js::validator drafts;

// `text` as the dialect `d` spells it: draft 4's `$id` is `id`.
inline std::string spelled(js::dialect d, std::string_view text) {
    std::string said(text);
    for (std::size_t at = said.find("$id"); d == js::dialect::draft4 && at != std::string::npos;
         at = said.find("$id")) {
        said.erase(at, 1);
    }
    return said;
}

inline js::result<ir::document> load_as(js::dialect d, std::string_view text,
                                        js::compile_options options = {}) {
    options.default_dialect = d;
    return drafts.load(boost::json::parse(spelled(d, text)), options);
}

// The document of a schema that loads.
inline ir::document loaded(js::dialect d, std::string_view text) {
    auto document = load_as(d, text);
    if (!document) {
        BOOST_LIGHTWEIGHT_TEST_OSTREAM << text << ": " << document.error().code.message() << " at "
                                       << document.error().where << '\n';
    }
    require(BOOST_TEST(document.has_value()));
    return *std::move(document);
}

inline const ir::keyword* find(const ir::document& d, ir::keyword_kind kind) {
    return d.find(d.root(), kind);
}

// The keywords of `kind` the root has.
inline std::size_t count(const ir::document& d, ir::keyword_kind kind) {
    std::size_t n = 0;
    for (const ir::keyword& keyword : d.keywords(d.root())) {
        n += keyword.kind == kind ? 1 : 0;
    }
    return n;
}

// The name of the root's keyword of `kind`, or "none".
inline std::string_view name_of(const ir::document& d, ir::keyword_kind kind) {
    const ir::keyword* keyword = find(d, kind);
    return keyword == nullptr ? "none" : d.string(keyword->name);
}

// The target of the root's `$ref`.
inline ir::node_id target_of(const ir::document& d) {
    const ir::keyword* keyword = find(d, ir::keyword_kind::ref);
    require(BOOST_TEST(keyword != nullptr));
    return std::get<ir::reference>(keyword->data).target;
}

// What refuses `text`: the message of its code, where and what.
inline std::string refused(js::dialect d, std::string_view text, js::compile_options options = {}) {
    const auto document = load_as(d, text, options);
    if (document) {
        return "ok";
    }
    const js::diagnostic fault = document.error();
    std::string said = fault.code.message();
    said += " | ";
    said += fault.where;
    said += " | ";
    said += fault.what;
    return said;
}

inline std::string refusal(js::errc code, std::string_view where, std::string_view what) {
    std::string said = make_error_code(code).message();
    said += " | ";
    said += where;
    said += " | ";
    said += what;
    return said;
}

// A `$ref` hides what is beside it, `$id` and `definitions` too, which a pointer still reaches.
inline void ref_hides_its_siblings(js::dialect d) {
    using k = ir::keyword_kind;
    const auto whole = loaded(d, R"({"$ref": "#/definitions/a", "minimum": 5, "$id": "http://o/",
                                     "definitions": {"a": {"type": "integer"}}})");
    BOOST_TEST_EQ(count(whole, k::ignored), 3U);
    BOOST_TEST_EQ(whole.keywords(whole.root()).size(), 4U);
    BOOST_TEST_EQ(whole.resources().size(), 1U);
    BOOST_TEST_EQ(whole.string(whole.resources()[0].uri), "urn:webcpp:root");
    BOOST_TEST(whole.find(target_of(whole), k::type) != nullptr);

    // Neither a wrong shape nor an unknown name matters there, and what lies there names nothing.
    BOOST_TEST_EQ(refused(d, R"({"$ref": "#", "minimum": "x", "foo": 1})",
                          {.unknown = js::unknown_keywords::reject}),
                  "ok");
    BOOST_TEST_EQ(refused(d, R"({"$ref": "#b", "definitions": {"a": {"$id": "#b"}}})"),
                  refusal(js::errc::unresolvable_reference, "/$ref", "#b"));
    BOOST_TEST_EQ(
        refused(d, R"({"$ref": "http://o/a", "definitions": {"a": {"$id": "http://o/a"}}})"),
        refusal(js::errc::unresolvable_reference, "/$ref", "http://o/a"));

    // A subschema's `$id` beside a `$ref` does not change the base the reference has.
    const auto base = loaded(d, R"({"$id": "http://o/base/", "definitions": {
        "far": {"$id": "http://o/far/x", "type": "string"}, "near": {"$id": "x", "type": "number"}},
        "allOf": [{"$id": "http://o/far/", "$ref": "x"}]})");
    BOOST_TEST_EQ(base.resources().size(), 3U);
    const auto& all = std::get<ir::subschema_list>(find(base, k::all_of)->data);
    const auto& ref = *base.find(base.nodes(all.nodes)[0], k::ref);
    const ir::node_id near = std::get<ir::reference>(ref.data).target;
    BOOST_TEST_EQ(
        base.string(base.resources()[static_cast<std::size_t>(base.at(near).resource)].uri),
        "http://o/base/x");
}

// `"$id": "#name"` is a plain anchor, and opens no resource.
inline void plain_name_ids_are_anchors(js::dialect d) {
    const auto plain = loaded(d, R"({"allOf": [{"$ref": "#foo"}],
                                     "definitions": {"a": {"$id": "#foo", "type": "string"}}})");
    BOOST_TEST_EQ(plain.resources().size(), 1U);
    BOOST_TEST_EQ(plain.anchors().size(), 1U);
    BOOST_TEST_EQ(plain.string(plain.anchors()[0].name), "foo");
    BOOST_TEST(!plain.anchors()[0].dynamic);

    // After a URI, it names the root of the resource the URI opens.
    const auto both = loaded(d, R"({"allOf": [{"$ref": "http://o/a#foo"}, {"$ref": "http://o/a"}],
                                    "definitions": {"a": {"$id": "http://o/a#foo"}}})");
    BOOST_TEST_EQ(both.resources().size(), 2U);
    BOOST_TEST_EQ(both.string(both.resources()[1].uri), "http://o/a");
    BOOST_TEST(both.anchors().size() == 1U && both.anchors()[0].target == both.resources()[1].root);

    // The root's names the root, in the document's own resource.
    const auto root = loaded(d, R"({"$id": "#top", "allOf": [{"$ref": "#top"}]})");
    BOOST_TEST_EQ(root.string(root.resources()[0].uri), "urn:webcpp:root");
    BOOST_TEST(root.anchors().size() == 1U && root.anchors()[0].target == root.root());

    BOOST_TEST_EQ(refused(d, R"({"definitions": {"a": {"$id": "#x"}, "b": {"$id": "#x"}}})"),
                  spelled(d, refusal(js::errc::duplicate_anchor, "/definitions/b/$id", "#x")));
}

// A fragment that is no plain name names nothing: generators write a schema's own pointer there.
inline void other_fragments_name_nothing(js::dialect d) {
    const auto pointer =
        loaded(d, R"({"properties": {"a": {"$id": "#/properties/a"}, "b": {"$id": "#"}},
                                       "allOf": [{"$ref": "#/properties/a"}]})");
    BOOST_TEST_EQ(pointer.resources().size(), 1U);
    BOOST_TEST(pointer.anchors().empty());
    const auto uri = loaded(d, R"({"$id": "http://o/a#/x"})");
    BOOST_TEST_EQ(uri.string(uri.resources()[0].uri), "http://o/a");
    BOOST_TEST(uri.anchors().empty());
    const auto empty = loaded(d, R"({"$id": "http://o/a#"})");
    BOOST_TEST_EQ(empty.string(empty.resources()[0].uri), "http://o/a");

    BOOST_TEST_EQ(refused(d, R"({"$id": 1})"),
                  spelled(d, refusal(js::errc::invalid_keyword_value, "/$id", "$id")));
    BOOST_TEST_EQ(refused(d, R"({"items": {"$id": "http://o/a b"}})"),
                  spelled(d, refusal(js::errc::invalid_uri, "/items/$id", "http://o/a b")));
}

// `definitions` and `dependencies` are the draft's own, whatever the options say of older names.
inline void definitions_and_dependencies(js::dialect d) {
    using k = ir::keyword_kind;
    const auto split = load_as(d, R"({"dependencies": {"a": ["b"], "c": {"required": ["d"]}},
                                      "definitions": {}, "$defs": {}})",
                               {.compatibility_keywords = false});
    require(BOOST_TEST(split.has_value()));
    BOOST_TEST_EQ(name_of(*split, k::dependent_required), "dependencies");
    BOOST_TEST_EQ(name_of(*split, k::dependent_schemas), "dependencies");
    BOOST_TEST_EQ(name_of(*split, k::defs), "definitions");
    BOOST_TEST_EQ(name_of(*split, k::ignored), "$defs");
}

// The keywords of later drafts are inert, those that name a resource or a schema too.
inline void later_keywords_are_inert(js::dialect d) {
    using k = ir::keyword_kind;
    for (const char* member : {
             R"("$anchor": "a")",
             R"("$dynamicAnchor": "a")",
             R"("$recursiveAnchor": true)",
             R"("$vocabulary": 1)",
             R"("$dynamicRef": "#a")",
             R"("$recursiveRef": "#")",
             R"("prefixItems": [true])",
             R"("minContains": 0)",
             R"("dependentRequired": {})",
             R"("unevaluatedItems": false)",
             R"("contentSchema": {})",
             R"("deprecated": true)",
             R"("foo": 1)",
         }) {
        const auto document = loaded(d, "{" + std::string(member) + "}");
        BOOST_TEST_EQ(count(document, k::ignored), 1U);
        BOOST_TEST_EQ(document.keywords(document.root()).size(), 1U);
        BOOST_TEST(document.anchors().empty());
    }
}

// An array `items` is `prefix_items`, and `additionalItems` is `items` beside it alone.
inline void items_forms(js::dialect d) {
    using k = ir::keyword_kind;
    const auto array = loaded(d, R"({"additionalItems": false, "items": [true]})");
    BOOST_TEST_EQ(name_of(array, k::prefix_items), "items");
    BOOST_TEST_EQ(name_of(array, k::items), "additionalItems");
    const auto schema = loaded(d, R"({"items": {}, "additionalItems": false})");
    BOOST_TEST_EQ(name_of(schema, k::prefix_items), "none");
    BOOST_TEST_EQ(name_of(schema, k::items), "items");
    BOOST_TEST_EQ(name_of(schema, k::ignored), "additionalItems");
    BOOST_TEST_EQ(name_of(loaded(d, R"({"additionalItems": false})"), k::ignored),
                  "additionalItems");
    BOOST_TEST_EQ(refused(d, R"({"items": []})"),
                  refusal(js::errc::invalid_keyword_value, "/items", "items"));
    BOOST_TEST_EQ(refused(d, R"({"items": 1})"), refusal(js::errc::not_a_schema, "/items", ""));
}

// `contains` annotates nothing, and what a schema's own dialect says is what it loads as.
inline void fields(js::dialect d) {
    using k = ir::keyword_kind;
    const auto document = loaded(d, R"({"contains": true, "type": "integer", "format": "uri"})");
    BOOST_TEST(!std::get<ir::contains_payload>(find(document, k::contains)->data).annotates_items);
    BOOST_TEST(std::get<ir::types>(find(document, k::type)->data).integer_by_value);
    BOOST_TEST(!std::get<ir::format_payload>(find(document, k::format)->data).assertion);
    BOOST_TEST(document.resources()[0].source_dialect == d);
}

// The dialect's official URI names it, with and without its empty fragment, and no other spelling.
inline void schema_uri_spellings(js::dialect d, std::string_view uri, std::string_view wrong) {
    for (const std::string_view fragment : {"", "#"}) {
        const std::string text =
            R"({"$schema": ")" + std::string(uri) + std::string(fragment) + "\"}";
        const auto document = drafts.load(boost::json::parse(text));
        BOOST_TEST(document.has_value() && document->resources()[0].source_dialect == d);
    }
    const auto refused =
        drafts.load(boost::json::parse(R"({"$schema": ")" + std::string(wrong) + "\"}"));
    require(BOOST_TEST(!refused.has_value()));
    BOOST_TEST(refused.error().code == js::errc::unknown_dialect);
    BOOST_TEST_EQ(refused.error().what, wrong);
}

// Every case drafts 4, 6 and 7 share.
inline void drafts_4_to_7(js::dialect d) {
    ref_hides_its_siblings(d);
    plain_name_ids_are_anchors(d);
    other_fragments_name_nothing(d);
    definitions_and_dependencies(d);
    later_keywords_are_inert(d);
}

// Every case drafts 6 and 7 share.
inline void drafts_6_and_7(js::dialect d) {
    drafts_4_to_7(d);
    items_forms(d);
    fields(d);
}

}  // namespace webcpp::test

#endif  // WEBCPP_TEST_JSON_SCHEMA_LOADER_DRAFTS_HPP
