// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// An instance read by js::parse is judged by the numbers its text writes, where a
// boost::json::value has their doubles: in every numeric assertion, in equality, and with an error
// for a number that the number type cannot hold.

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/decimal/decimal128_t.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <memory_resource>
#include <string>
#include <string_view>

namespace js = webcpp::json_schema;

namespace {

struct wide_traits : js::default_traits {
    using number_type = boost::decimal::decimal128_t;
};

using wide_validator = js::basic_validator<wide_traits, js::draft2020_12, js::draft4>;

const js::validator validator;
const wide_validator wide;

/** A schema and an instance, and what each way to read the instance says. */
struct row {
    std::string_view schema;
    std::string_view instance;
    /** Of the text, as js::parse reads it. */
    bool exact;
    /** Of the doubles, as boost::json::parse reads it. */
    bool rounded;
};

template <class Traits, class Validator>
void check(const Validator& with, const row& r) {
    const auto parsed_schema = js::parse<Traits>(r.schema);
    const auto parsed = js::parse<Traits>(r.instance);
    const auto schema = with.compile(*parsed_schema);
    if (!BOOST_TEST(schema.has_value() && parsed.has_value())) {
        return;
    }
    bool same = BOOST_TEST_EQ(schema->is_valid(*parsed), r.exact);
    same = BOOST_TEST_EQ(schema->validate(*parsed)->valid(), r.exact) && same;
    same = BOOST_TEST_EQ(schema->is_valid(parsed->value), r.rounded) && same;
    same = BOOST_TEST_EQ(schema->validate(parsed->value)->valid(), r.rounded) && same;
    if (!same) {
        std::cerr << "  " << r.schema << ' ' << r.instance << '\n';
    }
}

void the_text_is_judged_and_not_the_double() {
    const auto rows = std::to_array<row>({
        // 2^53 + 1, which no double holds: the nearest is 2^53
        {
            .schema = R"({"maximum": 9007199254740992})",
            .instance = "9007199254740993.0",
            .exact = false,
            .rounded = true,
        },
        {
            .schema = R"({"exclusiveMinimum": 9007199254740992})",
            .instance = "9007199254740993.0",
            .exact = true,
            .rounded = false,
        },
        {
            .schema = R"({"multipleOf": 2})",
            .instance = "9007199254740993.0",
            .exact = false,
            .rounded = true,
        },
        {
            .schema = R"({"const": 9007199254740993.0})",
            .instance = "9007199254740993.0",
            .exact = true,
            .rounded = true,
        },
        {
            .schema = R"({"const": 9007199254740993.0})",
            .instance = "9007199254740992.0",
            .exact = false,
            .rounded = true,
        },
        {
            .schema = R"({"const": 9007199254740992.0})",
            .instance = "9007199254740993.0",
            .exact = false,
            .rounded = true,
        },
        {
            .schema = R"({"const": {"a": [9007199254740993]}})",
            .instance = R"({"a": [9007199254740993.0]})",
            .exact = true,
            .rounded = false,
        },
        {
            .schema = R"({"enum": [1, 9007199254740993.0]})",
            .instance = "9007199254740992.0",
            .exact = false,
            .rounded = true,
        },
        {
            .schema = R"({"uniqueItems": true})",
            .instance = "[9007199254740993.0, 9007199254740992.0]",
            .exact = true,
            .rounded = false,
        },
        {
            .schema = R"({"uniqueItems": true})",
            .instance = "[9007199254740993.0, 9007199254740993]",
            .exact = false,
            .rounded = true,
        },
        // numbers that a double holds, or that integers do
        {
            .schema = R"({"maximum": 1.1})",
            .instance = "1.1",
            .exact = true,
            .rounded = true,
        },
        {
            .schema = R"({"multipleOf": 0.0001})",
            .instance = "0.0075",
            .exact = true,
            .rounded = true,
        },
        {
            .schema = R"({"maximum": 9007199254740992})",
            .instance = "9007199254740993",
            .exact = false,
            .rounded = false,
        },
    });
    for (const row& r : rows) {
        check<js::default_traits>(validator, r);
        check<wide_traits>(wide, r);
    }
    // 34 digits, of decimal128_t
    check<wide_traits>(wide, {
                                 .schema = R"({"maximum": 1})",
                                 .instance = "1.00000000000000000001",
                                 .exact = false,
                                 .rounded = true,
                             });
    check<wide_traits>(wide, {
                                 .schema = R"({"multipleOf": 0.01})",
                                 .instance = "123456789012345678.015",
                                 .exact = false,
                                 .rounded = true,
                             });
    check<wide_traits>(wide, {
                                 .schema = R"({"type": "integer"})",
                                 .instance = "1.00000000000000000001",
                                 .exact = false,
                                 .rounded = true,
                             });
}

/** Draft 4 asks how a number is written: the text says it where a double past 64 bits cannot, and
    whatever number the type can hold. */
void an_integer_of_draft_4_is_one_by_its_text() {
    const std::string schema =
        R"({"$schema": "http://json-schema.org/draft-04/schema#", "type": "integer"})";
    const auto rows = std::to_array<row>({
        {.schema = schema, .instance = "18446744073709551616", .exact = true, .rounded = true},
        {.schema = schema, .instance = "-9223372036854775809", .exact = true, .rounded = true},
        {.schema = schema, .instance = "18446744073709551616.5", .exact = false, .rounded = true},
        {.schema = schema, .instance = "-9223372036854775808.5", .exact = false, .rounded = true},
        {.schema = schema, .instance = "18446744073709551616.0", .exact = false, .rounded = true},
        {.schema = schema,
         .instance = "12345678901234567890123E2",
         .exact = false,
         .rounded = true},
        {
            .schema = schema,
            .instance = "12345678910111213141516171819202122232425262728293031",
            .exact = true,
            .rounded = true,
        },
        {.schema = schema, .instance = "9007199254740993.0", .exact = false, .rounded = false},
        {.schema = schema, .instance = "1.0", .exact = false, .rounded = false},
        // its double says the same number, so the text is not kept: the deviation of the page
        {.schema = schema, .instance = "1e60", .exact = true, .rounded = true},
    });
    for (const row& r : rows) {
        check<js::default_traits>(validator, r);
        check<wide_traits>(wide, r);
    }
    // an infinity, of which only the text says how it was written (non_finite_test.cpp)
    const auto compiled = validator.compile(boost::json::parse(schema));
    BOOST_TEST(compiled->is_valid(*js::parse("1" + std::string(400, '0'))));
    BOOST_TEST(!compiled->validate(*js::parse("1e400"))->valid());
}

/** A count of draft 4's is an integer too: its meta-schema and the loader ask the same. Its
    meta-schema asks for a minimum besides, whose check needs a number the type can hold. */
template <class Traits, class Validator>
void a_count_of_draft_4_is_one_by_its_text(const Validator& with, js::errc of_the_check,
                                           std::string_view keyword) {
    for (const std::string_view count : {"18446744073709551616.0", "18446744073709551616.5"}) {
        const auto schema = js::parse<Traits>(
            R"({"$schema": "http://json-schema.org/draft-04/schema#", "maxLength": )" +
            std::string(count) + "}");
        const auto checked = with.compile(*schema);
        if (BOOST_TEST(checked.has_error())) {
            const js::diagnostic why = checked.error();
            BOOST_TEST(why.code == of_the_check);
            BOOST_TEST_EQ(std::string_view(why.where), "/maxLength");
            BOOST_TEST_EQ(std::string_view(why.what), keyword);
        }
        const auto loaded = with.compile(*schema, {.validate_schema = false});
        BOOST_TEST(loaded.has_error() && loaded.error().code == js::errc::invalid_keyword_value);
    }
}

/** An enum of nine values or more is hashed, but where a number is not the one its value holds. */
void a_long_enum_and_many_items_are_exact_too() {
    const auto schema = js::parse(R"({"enum": [1, 2, 3, 4, 5, 6, 7, 8, 9, 9007199254740993.0]})");
    const auto compiled = validator.compile(*schema);
    BOOST_TEST(compiled->is_valid(*js::parse("9007199254740993.0")));
    BOOST_TEST(!compiled->is_valid(*js::parse("9007199254740992.0")));
    BOOST_TEST(compiled->is_valid(boost::json::parse("9007199254740992.0")));

    const auto unique = validator.compile(boost::json::parse(R"({"uniqueItems": true})"));
    const auto items =
        js::parse("[1, 2, 3, 4, 5, 6, 7, 8, 9, 9007199254740993.0, 9007199254740992.0]");
    BOOST_TEST(unique->is_valid(*items));
    BOOST_TEST(!unique->is_valid(items->value));
}

/** One that the number type cannot hold is no verdict but an error, where an assertion needs it. */
void a_number_too_long_is_an_error() {
    const auto schema = validator.compile(
        boost::json::parse(R"({"properties": {"a/b": {"items": {"maximum": 1}}, "c": {}}})"));
    const auto unsupported = js::parse(R"({"a/b": [0, 1.00000000000000000001]})");
    BOOST_TEST(!schema->is_valid(*unsupported));
    const auto refused = schema->validate(*unsupported);
    if (BOOST_TEST(refused.has_error())) {
        const js::diagnostic why = refused.error();
        BOOST_TEST(why.code == js::errc::invalid_number);
        BOOST_TEST_EQ(std::string_view(why.where), "/a~1b/1");
        BOOST_TEST_EQ(std::string_view(why.what), "maximum");
    }
    // the double is judged as before
    BOOST_TEST(schema->is_valid(unsupported->value));
    // and nothing that no assertion reads is asked for
    const auto unread = js::parse(R"({"c": 1.00000000000000000001})");
    BOOST_TEST(schema->is_valid(*unread));
    BOOST_TEST(schema->validate(*unread)->valid());
}

/** The outcome is as any other: its errors point into the document's value. */
void the_outcome_points_into_the_document() {
    const auto schema = validator.compile(boost::json::parse(R"({"items": {"maximum": 3}})"));
    std::pmr::monotonic_buffer_resource memory;
    const auto parsed = js::parse("[1, 9007199254740993.0]");
    const auto outcome = schema->validate(*parsed, {.what = js::collect::everything}, &memory);
    BOOST_TEST_EQ(outcome->errors().size(), std::size_t{2});  // maximum's, then items'
    BOOST_TEST_EQ(outcome->errors()[0].instance_location(), "/1");
    BOOST_TEST(&outcome->errors()[0].received() == &parsed->value.as_array()[1]);
}

/** A limit reached is one here too, and an instance in braces is still a value. */
void the_options_are_the_same() {
    const auto schema = validator.compile(boost::json::parse(R"({"items": {"items": {}}})"));
    const auto deep = js::parse("[[1]]");
    BOOST_TEST(!schema->is_valid(*deep, {.max_depth = 1}));
    BOOST_TEST(!schema->validate(*deep, {.max_depth = 1})->valid());
    BOOST_TEST(schema->is_valid({}));
    BOOST_TEST(schema->is_valid({{"a", 1}}));
    BOOST_TEST(schema->validate({{"a", 1}})->valid());
}

// The specification's own number: its double is that of 0.1.
void a_bound_past_the_precision_of_a_double() {
    const auto text = js::parse<wide_traits>(R"({"minimum": 0.10000000000000000001})");
    const auto exact = wide.compile(*text);
    const auto rounded = wide.compile(text->value);
    if (BOOST_TEST(exact.has_value() && rounded.has_value())) {
        BOOST_TEST(!exact->is_valid(*js::parse<wide_traits>("0.1")));
        BOOST_TEST(exact->is_valid(*js::parse<wide_traits>("0.10000000000000000001")));
        BOOST_TEST(rounded->is_valid(*js::parse<wide_traits>("0.1")));
    }
}

}  // namespace

int main() {
    the_text_is_judged_and_not_the_double();
    an_integer_of_draft_4_is_one_by_its_text();
    a_count_of_draft_4_is_one_by_its_text<js::default_traits>(validator, js::errc::invalid_number,
                                                              "minimum");
    a_count_of_draft_4_is_one_by_its_text<wide_traits>(wide, js::errc::meta_schema_violation,
                                                       "type");
    a_long_enum_and_many_items_are_exact_too();
    a_bound_past_the_precision_of_a_double();
    a_number_too_long_is_an_error();
    the_outcome_points_into_the_document();
    the_options_are_the_same();
    std::cout << "exact instance checks done\n";
    return boost::report_errors();
}
