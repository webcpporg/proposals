// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The bundled meta-schemas: each is found by its URI, with or without an empty fragment, its text
// is the JSON document of that URI, and the vocabularies a dialect's schema names are bundled too.
// That the headers hold the fetched files, byte for byte, is generated-meta_schemas' check, not
// this one's.

#include <webcpp/json_schema/detail/meta_schemas/index.hpp>
#include <webcpp/json_schema/json/parse.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/object.hpp>
#include <boost/json/string.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;
namespace json = boost::json;

namespace {

// The URIs the specifications give, written by hand.
constexpr auto expected = std::to_array<std::string_view>({
    "http://json-schema.org/draft-04/schema",
    "http://json-schema.org/draft-06/schema",
    "http://json-schema.org/draft-07/schema",
    "https://json-schema.org/draft/2019-09/schema",
    "https://json-schema.org/draft/2019-09/meta/applicator",
    "https://json-schema.org/draft/2019-09/meta/content",
    "https://json-schema.org/draft/2019-09/meta/core",
    "https://json-schema.org/draft/2019-09/meta/format",
    "https://json-schema.org/draft/2019-09/meta/meta-data",
    "https://json-schema.org/draft/2019-09/meta/validation",
    "https://json-schema.org/draft/2020-12/schema",
    "https://json-schema.org/draft/2020-12/meta/applicator",
    "https://json-schema.org/draft/2020-12/meta/content",
    "https://json-schema.org/draft/2020-12/meta/core",
    "https://json-schema.org/draft/2020-12/meta/format-annotation",
    "https://json-schema.org/draft/2020-12/meta/format-assertion",
    "https://json-schema.org/draft/2020-12/meta/meta-data",
    "https://json-schema.org/draft/2020-12/meta/unevaluated",
    "https://json-schema.org/draft/2020-12/meta/validation",
});

std::string_view without_fragment(std::string_view uri) {
    return uri.substr(0, uri.find('#'));
}

// The document of `m`, or null when its text is not JSON.
js::parsed_json document_of(const js::detail::meta_schema& m) {
    auto parsed = js::parse(m.text);
    if (!BOOST_TEST(parsed.has_value())) {
        return {};
    }
    return std::move(*parsed);
}

std::string_view string_at(const json::object& object, std::string_view name) {
    const json::value* const value = object.if_contains(name);
    const json::string* const text = value == nullptr ? nullptr : value->if_string();
    return text == nullptr ? std::string_view{} : std::string_view(*text);
}

void every_uri_is_found() {
    BOOST_TEST_EQ(js::detail::bundled_meta_schemas().size(), expected.size());
    for (const std::string_view uri : expected) {
        const js::detail::meta_schema* const found = js::detail::find_meta_schema(uri);
        if (!BOOST_TEST(found != nullptr)) {
            continue;
        }
        BOOST_TEST_EQ(found->uri, uri);
        BOOST_TEST_EQ(js::detail::find_meta_schema(std::string(uri) + "#"), found);
    }
}

void others_are_not_found() {
    for (const std::string_view uri : {
             "",
             "#",
             "schema",
             "http://json-schema.org/draft-07/schema##",
             "http://json-schema.org/draft-07/schema#/definitions",
             "http://json-schema.org/draft-07/schem",
             "http://json-schema.org/draft-07/schema/",
             "https://json-schema.org/draft-07/schema",
             "http://json-schema.org/draft-03/schema",
         }) {
        BOOST_TEST_EQ(js::detail::find_meta_schema(uri), nullptr);
    }
}

void each_is_the_document_of_its_uri() {
    for (const js::detail::meta_schema& m : js::detail::bundled_meta_schemas()) {
        const js::parsed_json document = document_of(m);
        const json::object* const schema = document.value.if_object();
        if (!BOOST_TEST(schema != nullptr)) {
            continue;
        }
        const std::string_view id =
            string_at(*schema, m.uri.find("draft-04") != std::string_view::npos ? "id" : "$id");
        BOOST_TEST_EQ(without_fragment(id), m.uri);
        BOOST_TEST(js::detail::find_meta_schema(string_at(*schema, "$schema")) != nullptr);
    }
}

// 2019-09 and 2020-12 are each a schema whose allOf references its vocabularies' by a relative
// reference, "meta/core": each is bundled, under the directory of the schema that names it.
void each_vocabulary_is_bundled() {
    for (const std::string_view directory :
         {"https://json-schema.org/draft/2019-09/", "https://json-schema.org/draft/2020-12/"}) {
        const js::detail::meta_schema* const found =
            js::detail::find_meta_schema(std::string(directory) + "schema");
        if (!BOOST_TEST(found != nullptr)) {
            continue;
        }
        const js::parsed_json document = document_of(*found);
        const json::object* const schema = document.value.if_object();
        const json::value* const all_of =
            schema == nullptr ? nullptr : schema->if_contains("allOf");
        if (!BOOST_TEST(all_of != nullptr && all_of->is_array())) {
            continue;
        }
        BOOST_TEST(!all_of->get_array().empty());
        for (const json::value& branch : all_of->get_array()) {
            const std::string_view reference =
                branch.is_object() ? string_at(branch.get_object(), "$ref") : std::string_view{};
            BOOST_TEST(reference.starts_with("meta/"));
            BOOST_TEST(js::detail::find_meta_schema(std::string(directory).append(reference)) !=
                       nullptr);
        }
    }
}

}  // namespace

int main() {
    every_uri_is_found();
    others_are_not_found();
    each_is_the_document_of_its_uri();
    each_vocabulary_is_bundled();
    return boost::report_errors();
}
