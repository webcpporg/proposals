// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Draft 7 loaded: what it shares with draft 6, its own keywords, and a document whose resources
// are of several dialects, each read by its own.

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

constexpr js::dialect draft7 = js::dialect::draft7;

void its_own_keywords() {
    const auto d = test::loaded(draft7, R"({"if": true, "then": false, "else": {}, "$comment": "c",
        "contentEncoding": "base64", "contentMediaType": "text/plain", "readOnly": true,
        "writeOnly": false, "const": 1, "propertyNames": true, "examples": []})");
    BOOST_TEST_EQ(d.keywords(d.root()).size(), 11U);
    BOOST_TEST_EQ(test::count(d, k::ignored), 0U);
    BOOST_TEST_EQ(js::detail::dialect_machinery<js::draft7>::keywords().size(), 44U);
}

// The `$schema` beside a root's `$ref` still says the dialect, which hides the rest.
void a_schema_beside_a_reference() {
    const auto d = test::drafts.load(boost::json::parse(
        R"({"$schema": "http://json-schema.org/draft-07/schema#", "$ref": "#/definitions/a",
            "maxItems": 0, "definitions": {"a": {}}})"));
    if (!BOOST_TEST(d.has_value())) {
        return;
    }
    BOOST_TEST(d->resources()[0].source_dialect == draft7);
    BOOST_TEST_EQ(test::count(*d, k::ignored), 2U);  // `$schema` is no keyword of the IR
}

// Whether a subschema opens a resource is for the dialect around it to say; what the resource
// holds is read by its own.
void resources_of_other_dialects() {
    const auto inner = test::loaded(js::dialect::draft2020_12, R"({"$defs": {"a": {
        "$schema": "http://json-schema.org/draft-07/schema#", "$id": "http://o/a",
        "items": [true], "additionalItems": false, "foo": 1}}, "foo": 1})");
    BOOST_TEST(inner.resources().size() == 2U && inner.resources()[1].source_dialect == draft7);
    const ir::node_id old = inner.resources()[1].root;
    BOOST_TEST(inner.find(old, k::prefix_items) != nullptr);
    BOOST_TEST(inner.find(old, k::ignored) != nullptr);
    BOOST_TEST_EQ(test::count(inner, k::unknown), 1U);

    const auto outer = test::loaded(draft7, R"({"definitions": {"a": {
        "$schema": "https://json-schema.org/draft/2020-12/schema", "$id": "http://o/a",
        "prefixItems": [true], "$anchor": "b"}}, "allOf": [{"$ref": "http://o/a#b"}]})");
    BOOST_TEST(outer.resources().size() == 2U &&
               outer.resources()[1].source_dialect == js::dialect::draft2020_12);
    BOOST_TEST(outer.find(outer.resources()[1].root, k::prefix_items) != nullptr);

    // Around it, draft 7 hides the `$id` beside a `$ref`; 2020-12 does not.
    constexpr std::string_view text = R"({"not": {"$id": "http://o/a", "$ref": "#",
        "$schema": "http://json-schema.org/draft-07/schema#"}})";
    BOOST_TEST_EQ(test::loaded(draft7, text).resources().size(), 1U);
    BOOST_TEST_EQ(test::loaded(js::dialect::draft2020_12, text).resources().size(), 2U);
}

}  // namespace

int main() {
    test::drafts_6_and_7(draft7);
    test::schema_uri_spellings(draft7, "http://json-schema.org/draft-07/schema",
                               "https://json-schema.org/draft-07/schema#");
    its_own_keywords();
    a_schema_beside_a_reference();
    resources_of_other_dialects();
    return boost::report_errors();
}
