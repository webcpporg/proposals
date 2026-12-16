// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <string>

namespace js = webcpp::json_schema;

namespace {

// load() never runs the meta-schema check, so every shape fault is the loader's own here.
const js::validator_for<js::draft2020_12> validator;

void refused(std::string_view schema, js::errc code, std::string_view where,
             std::string_view what = {}, const js::compile_options& options = {}) {
    const auto loaded = validator.load(boost::json::parse(schema), options);
    if (!BOOST_TEST(loaded.has_error())) {
        return;
    }
    BOOST_TEST(loaded.error().code == code);
    BOOST_TEST_EQ(std::string(loaded.error().where), std::string(where));
    if (!what.empty()) {
        BOOST_TEST_EQ(std::string(loaded.error().what), std::string(what));
    }
}

void load_errors() {
    refused(R"({"items": 1})", js::errc::not_a_schema, "/items");  // the child, refused by the walk
    refused(R"({"type": "integr"})", js::errc::invalid_keyword_value, "/type", "type");
    refused(R"({"$schema": "urn:other"})", js::errc::unknown_dialect, "/$schema", "urn:other");
    refused(R"({"maximum": 1e400})", js::errc::invalid_number, "/maximum", "maximum");
    // A double whose shortest text needs 17 digits, which decimal64_t cannot hold exactly: refused,
    // as its text is, never rounded.
    refused(R"({"minimum": -18446744073709551615})", js::errc::invalid_number, "/minimum",
            "minimum");
    refused(R"({"$ref": "#/x"})", js::errc::invalid_json_pointer, "/$ref", "#/x");
    refused("{}", js::errc::unknown_dialect, "options", "http://json-schema.org/draft-07/schema#",
            {.default_dialect = js::dialect::draft7});
    refused(R"({"not": {"not": {"not": {"not": {}}}}})", js::errc::schema_too_deep,
            "/not/not/not/not", {}, {.max_schema_depth = 3});
    // The other codes a load returns.
    refused(R"({"$id": "urn:a#b"})", js::errc::invalid_uri, "/$id", "urn:a#b");
    refused(R"({"$defs": {"x": {"$anchor": "a"}, "y": {"$anchor": "a"}}})",
            js::errc::duplicate_anchor, "/$defs/y/$anchor", "a");
    refused(R"({"$dynamicRef": "#meta"})", js::errc::unresolvable_reference, "/$dynamicRef",
            "#meta");
    refused(R"({"items": {"$id": "urn:webcpp:root"}})", js::errc::duplicate_resource, "/items/$id",
            "urn:webcpp:root");
    refused("{}", js::errc::invalid_keyword_value, "options", "format_assertion",
            {.format_assertion = true});
}

// A compile: the regex refusal is the compiler's, since `format: regex` only annotates; an IR
// that check() refuses is refused before the compiler sees it.
void compile_errors() {
    const auto compiled =
        validator.compile(boost::json::parse(R"({"properties": {"a": {"pattern": "("}}})"));
    if (!BOOST_TEST(compiled.has_error())) {
        return;
    }
    BOOST_TEST(compiled.error().code == js::errc::invalid_regex);
    BOOST_TEST_EQ(std::string(compiled.error().where), "/properties/a/pattern");
    BOOST_TEST_EQ(std::string(compiled.error().what), "(");
    js::ir::document broken;
    (void)broken.add_resource({
        .uri = broken.intern("urn:webcpp:root"),
        .source_dialect = js::dialect::draft2020_12,
        .root = js::ir::node_id{0},
        .parent = js::ir::resource_id{0},
        .vocabularies = 0,
        .recursive_anchor = false,
    });
    // reserved, never defined
    broken.set_root(broken.reserve(js::ir::resource_id{0}, js::ir::empty_pointer));
    BOOST_TEST(validator.compile(broken).error().code == js::errc::invalid_ir);
}

void reference_errors() {
    const auto code = [](std::string_view schema) {
        return validator.compile(boost::json::parse(schema), {.validate_schema = false})
            .error()
            .code;
    };
    BOOST_TEST(code(R"({"$id": "http://a/b#frag"})") == js::errc::invalid_uri);
    BOOST_TEST(code(R"({"$ref": "http://a b/"})") == js::errc::invalid_uri);
    BOOST_TEST(code(R"({"$ref": "urn:nowhere"})") == js::errc::unresolvable_reference);
    BOOST_TEST(code(R"({"$ref": "#/$defs/missing"})") == js::errc::invalid_json_pointer);
    BOOST_TEST(code(R"({"$ref": "#/~2"})") == js::errc::invalid_json_pointer);
    BOOST_TEST(code(R"({"$defs": {"a": {"$id": "urn:x"}, "b": {"$id": "urn:x"}}})") ==
               js::errc::duplicate_resource);
    BOOST_TEST(code(R"({"$defs": {"a": {"$anchor": "x"}, "b": {"$anchor": "x"}}})") ==
               js::errc::duplicate_anchor);
}

}  // namespace

int main() {
    load_errors();
    compile_errors();
    reference_errors();
    return boost::report_errors();
}
