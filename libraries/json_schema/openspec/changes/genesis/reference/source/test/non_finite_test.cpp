// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Boost.JSON reads a number past the largest double as an infinity, and a program may build a NaN.
// Neither says which number it was, so an assertion that needs it ends the validation, as one that
// js::parse read and the number type cannot hold does: failing alone would make `not` accept it.

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <iostream>
#include <limits>
#include <string_view>

namespace js = webcpp::json_schema;

namespace {

const js::validator validator;

/** An assertion that needs the number at `where`, and its keyword. */
struct needed {
    std::string_view schema;
    std::string_view instance;
    std::string_view where;
    std::string_view keyword;
};

/** Whether `outcome` is the error of the number of `r`. */
template <class Outcome>
bool is_refused(const Outcome& outcome, const needed& r) {
    if (!BOOST_TEST(outcome.has_error())) {
        return false;
    }
    const js::diagnostic why = outcome.error();
    bool same = BOOST_TEST(why.code == js::errc::invalid_number);
    same = BOOST_TEST_EQ(std::string_view(why.where), r.where) && same;
    return BOOST_TEST_EQ(std::string_view(why.what), r.keyword) && same;
}

void an_assertion_that_needs_one_is_an_error() {
    const auto rows = std::to_array<needed>({
        {R"({"minimum": 0})", "1e400", "", "minimum"},
        {R"({"not": {"minimum": 0}})", "-1e400", "", "minimum"},
        {R"({"not": {"maximum": 0}})", "1e400", "", "maximum"},
        {R"({"not": {"exclusiveMinimum": 0}})", "1e400", "", "exclusiveMinimum"},
        {R"({"not": {"exclusiveMaximum": 0}})", "1e400", "", "exclusiveMaximum"},
        {R"({"items": {"not": {"multipleOf": 1}}})", "[1.5, 1e400]", "/1", "multipleOf"},
        {R"({"not": {"type": "integer"}})", "1e400", "", "type"},
        {R"({"not": {"const": 1}})", "1e400", "", "const"},
        {R"({"not": {"const": {"a": [1]}}})", R"({"a": [1e400]})", "/a/0", "const"},
        {R"({"not": {"enum": ["a", 1]}})", "1e400", "", "enum"},
        {R"({"not": {"enum": [1, 2, 3, 4, 5, 6, 7, 8, 9]}})", "1e400", "", "enum"},
        // which number the constant was is no better known
        {R"({"const": 1e400})", "1e400", "", "const"},
        {R"({"uniqueItems": true})", "[1, 1e400]", "/1", "uniqueItems"},
        {R"({"uniqueItems": true})", "[1e400, 1]", "/0", "uniqueItems"},
        {R"({"uniqueItems": true})", "[1, 2, 3, 4, 5, 6, 7, 8, 9, 1e400]", "/9", "uniqueItems"},
        {R"({"anyOf": [{"minimum": 0}, true]})", "1e400", "", "minimum"},
    });
    for (const needed& r : rows) {
        const auto schema = validator.compile(boost::json::parse(r.schema));
        if (!BOOST_TEST(schema.has_value())) {
            continue;
        }
        const boost::json::value instance = boost::json::parse(r.instance);
        // js::parse knows the text, which decimal64_t cannot hold
        const auto parsed = js::parse(r.instance);
        bool same = is_refused(schema->validate(instance), r);
        same = is_refused(schema->validate(*parsed), r) && same;
        if (r.keyword != "minimum" || r.schema.find("anyOf") == std::string_view::npos) {
            same = BOOST_TEST(!schema->is_valid(instance)) && same;
            same = BOOST_TEST(!schema->is_valid(*parsed)) && same;
        }
        if (!same) {
            std::cerr << "  " << r.schema << ' ' << r.instance << '\n';
        }
    }
}

/** One that no assertion needs changes nothing: it is a number, and no string. */
void one_that_no_assertion_needs_is_a_number() {
    struct row {
        std::string_view schema;
        std::string_view instance;
        bool valid;
    };

    const auto rows = std::to_array<row>({
        {R"({"type": "number"})", "1e400", true},
        {R"({"type": ["integer", "number"]})", "1e400", true},
        {R"({"not": {"type": "string"}})", "1e400", true},
        {R"({"type": "string"})", "1e400", false},
        {R"({"const": "a"})", "1e400", false},
        {R"({"not": {"enum": ["a", "b", "c", "d", "e", "f", "g", "h", "i"]}})", "1e400", true},
        {R"({"uniqueItems": true})", R"([1e400, "a", null])", true},
        {R"({"properties": {"a": {"minimum": 0}}})", R"({"b": 1e400})", true},
        // a constant past every double is none that a double, or an integer, holds
        {R"({"const": 1e400})", "1", false},
        {R"({"not": {"const": 1e400}})", "1", true},
        {R"({"enum": [1e400, 1]})", "1", true},
        {R"({"enum": [1, 2, 3, 4, 5, 6, 7, 8, 1e400]})", "9.5", false},
    });
    for (const row& r : rows) {
        const auto schema = validator.compile(boost::json::parse(r.schema));
        const boost::json::value instance = boost::json::parse(r.instance);
        const auto outcome = schema->validate(instance);
        bool same = BOOST_TEST_EQ(schema->is_valid(instance), r.valid);
        same = BOOST_TEST(outcome.has_value() && outcome->valid() == r.valid) && same;
        if (!same) {
            std::cerr << "  " << r.schema << ' ' << r.instance << '\n';
        }
    }
}

/** What a program builds and no text writes. */
void a_nan_is_as_an_infinity() {
    const boost::json::value nan(std::numeric_limits<double>::quiet_NaN());
    for (const std::string_view text :
         {R"({"not": {"minimum": 0}})", R"({"not": {"const": 1}})",
          R"({"not": {"type": "integer"}})", R"({"not": {"enum": [1, 2, 3, 4, 5, 6, 7, 8, 9]}})"}) {
        const auto schema = validator.compile(boost::json::parse(text));
        BOOST_TEST(!schema->is_valid(nan));
        const auto outcome = schema->validate(nan);
        BOOST_TEST(outcome.has_error() && outcome.error().code == js::errc::invalid_number);
    }
}

/** Draft 4 asks how it was written, which an infinity does not say, and js::parse does. */
void draft_4_asks_for_the_text() {
    const auto schema = validator.compile(boost::json::parse(
        R"({"$schema": "http://json-schema.org/draft-04/schema#", "not": {"type": "integer"}})"));
    const needed r{.schema = {}, .instance = {}, .where = "", .keyword = "type"};
    BOOST_TEST(is_refused(schema->validate(boost::json::parse("1e400")), r));
    BOOST_TEST(!schema->is_valid(boost::json::parse("1e400")));
    BOOST_TEST(schema->is_valid(*js::parse("1e400")));
}

/** A number in a string whose content asserts has no place in the instance: its string has. */
void one_in_a_content_is_placed_at_its_string() {
    const auto schema = validator.compile(boost::json::parse(R"({"properties": {"a": {"items": {
            "contentMediaType": "application/json",
            "contentSchema": {"items": {"not": {"minimum": 0}}}}}}})"),
                                          {.content_assertion = true});
    const boost::json::value instance = boost::json::parse(R"({"a": ["[-1]", "[-1, 1e400]"]})");
    BOOST_TEST(!schema->is_valid(instance));
    BOOST_TEST(is_refused(schema->validate(instance),
                          {.schema = {}, .instance = {}, .where = "/a/1", .keyword = "minimum"}));
}

/** The check of a schema against its meta-schema is a validation too. */
void a_schema_that_holds_one() {
    const auto rows = std::to_array<needed>({
        {R"({"properties": {"a": {"multipleOf": 1e400}}})",
         {},
         "/properties/a/multipleOf",
         "exclusiveMinimum"},
        {R"({"minLength": 1e400})", {}, "/minLength", "type"},
        {R"({"maximum": 1e400})", {}, "/maximum", "maximum"},  // the load's
    });
    for (const needed& r : rows) {
        if (!is_refused(validator.compile(boost::json::parse(r.schema)), r) ||
            !is_refused(validator.compile(*js::parse(r.schema)), r)) {
            std::cerr << "  " << r.schema << '\n';
        }
    }
    js::registry registry;
    BOOST_TEST(registry
                   .add("https://example.com/other",
                        boost::json::parse(R"({"items": {"multipleOf": 1e400}})"))
                   .has_value());
    BOOST_TEST(
        is_refused(validator.compile(boost::json::parse(R"({"$ref": "https://example.com/other"})"),
                                     {.registry = &registry}),
                   {.schema = {},
                    .instance = {},
                    .where = "https://example.com/other#/items/multipleOf",
                    .keyword = "exclusiveMinimum"}));
}

}  // namespace

int main() {
    an_assertion_that_needs_one_is_an_error();
    one_that_no_assertion_needs_is_a_number();
    a_nan_is_as_an_infinity();
    draft_4_asks_for_the_text();
    one_in_a_content_is_placed_at_its_string();
    a_schema_that_holds_one();
    std::cout << "non-finite checks done\n";
    return boost::report_errors();
}
