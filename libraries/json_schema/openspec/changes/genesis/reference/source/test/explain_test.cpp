// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The two plans of a schema, by their text: the one validate runs, whose optimizations change
// nothing it records, and the one is_valid runs, which explain() gives.

#include "counting_resource.hpp"

#include <webcpp/json_schema.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <memory_resource>
#include <string>
#include <string_view>
#include <utility>

namespace js = webcpp::json_schema;
using js::detail::plan_list;

namespace {

const js::validator_for<js::draft2020_12> validator;

/** The text of one of the plans of `schema`. */
std::string plan(std::string_view schema, bool optimize, plan_list which = plan_list::flag) {
    const auto document = validator.load(boost::json::parse(schema));
    const auto compiled = js::detail::compile_plan(*document, {}, js::compile_options(), optimize);
    std::pmr::monotonic_buffer_resource scratch;
    return std::string(js::detail::explain(*document, *compiled, which, scratch));
}

/** `schema`, compiled with or without the optimizations. */
js::schema compiled(std::string_view schema, bool optimize) {
    auto document = validator.load(boost::json::parse(schema));
    auto code = js::detail::compile_plan(*document, {}, js::compile_options(), optimize);
    return js::detail::schema_access::make<js::default_traits>(
        std::make_shared<const js::detail::compiled_schema<js::default_traits>>(
            js::detail::compiled_schema<js::default_traits>{
                .document = std::move(*document),
                .code = std::move(*code),
            }));
}

/**
 Checks that `schema` says of `instance` what it says without the optimizations, `valid`: is_valid,
 and all that validate records.
*/
void agrees(std::string_view schema, std::string_view instance, bool valid) {
    const js::schema plain = compiled(schema, false);
    const js::schema optimized = compiled(schema, true);
    const boost::json::value v = boost::json::parse(instance);
    bool same = BOOST_TEST_EQ(plain.is_valid(v), valid);
    same = BOOST_TEST_EQ(optimized.is_valid(v), valid) && same;
    const js::validate_options everything{.what = js::collect::everything};
    const auto expected = plain.validate(v, everything)->to_json(js::output_format::verbose);
    const auto found = optimized.validate(v, everything)->to_json(js::output_format::verbose);
    same = BOOST_TEST_EQ(boost::json::serialize(*found), boost::json::serialize(*expected)) && same;
    if (!same) {
        std::cerr << "  " << schema << " on " << instance << '\n';
    }
}

/** Whether `text` has an instruction named `op`. */
bool has(std::string_view text, std::string_view op) {
    return text.find(" " + std::string(op) + " ") != std::string_view::npos;
}

// ---- the text

void the_text() {
    BOOST_TEST_EQ(plan(R"({"type": "string", "maxLength": 3})", false),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_type string ; urn:webcpp:root#/type\n"
                  "  1 type_guard string 1 ; urn:webcpp:root#/maxLength\n"
                  "  2 assert_length max 3 ; urn:webcpp:root#/maxLength\n"
                  "  3 ret\n");
}

// The text of a compiled schema is that of the plan is_valid runs, in the allocator given.
void a_schema_explains_the_plan_is_valid_runs() {
    constexpr std::string_view text = R"({"type": "string", "maxLength": 3})";
    const auto schema = validator.compile(boost::json::parse(text));
    if (!BOOST_TEST(schema.has_value())) {
        return;
    }
    BOOST_TEST_EQ(std::string(schema->explain()), plan(text, true));
    webcpp::test::counting_resource memory(std::pmr::get_default_resource());
    const std::pmr::string explained = schema->explain(js::schema::allocator_type(&memory));
    BOOST_TEST(explained.get_allocator().resource() == &memory);
    BOOST_TEST_GT(memory.live, 0U);
}

// Without optimizations the plans are one.
void unoptimized_plans_are_one() {
    constexpr std::string_view text =
        R"({"allOf": [true, {"minimum": 1}], "type": "integer",
            "enum": [1, 2, 3, 4, 5, 6, 7, 8, 9]})";
    BOOST_TEST_EQ(plan(text, false), plan(text, false, plan_list::record));
    BOOST_TEST(!has(plan(text, false), "assert_enum_hash"));
}

// ---- a large enum

constexpr std::string_view nine = R"({"enum": [1, 2, 3, 4, 5, 6, 7, 8, 9]})";

void a_large_enum_is_hashed_in_both_plans() {
    BOOST_TEST_EQ(plan(nine, true, plan_list::record),
                  "block 0 urn:webcpp:root#\n"
                  "  0 assert_enum_hash 9 ; urn:webcpp:root#/enum\n"
                  "  1 ret\n");
    BOOST_TEST_EQ(plan(nine, true), plan(nine, true, plan_list::record));
    BOOST_TEST(has(plan(R"({"enum": [1, 2, 3, 4, 5, 6, 7, 8]})", true), "assert_enum"));
    agrees(nine, "9.0", true);
    agrees(nine, "10", false);
    agrees(nine, "\"9\"", false);
    const auto s = validator.compile(boost::json::parse(nine));
    const auto outcome = s->validate(boost::json::value(10));
    BOOST_TEST_EQ(outcome->errors().size(), 1U);
    BOOST_TEST(outcome->errors()[0].kind() == js::error_kind::enum_value);
}

// Values of every kind, some of them twice, against each of them and what is close to them.
void a_hashed_enum_holds_what_it_lists() {
    constexpr std::string_view mixed = R"({"enum": [
        null, true, 0, 1.5, "", "a", "ab", [], [1, 2], {}, {"a": 1, "b": [2]}, 1e60, 0.0, "a"
    ]})";
    BOOST_TEST(has(plan(mixed, true), "assert_enum_hash"));
    for (const std::string_view in : {
             std::string_view("null"),
             std::string_view("true"),
             std::string_view("-0.0"),
             std::string_view("15e-1"),
             std::string_view(R"("")"),
             std::string_view(R"("ab")"),
             std::string_view("[]"),
             std::string_view("[1.0, 2]"),
             std::string_view("{}"),
             std::string_view(R"({"b": [2.0], "a": 1})"),
             std::string_view("1e60"),
         }) {
        agrees(mixed, in, true);
    }
    for (const std::string_view out : {
             std::string_view("false"),
             std::string_view("1"),
             std::string_view(R"("b")"),
             std::string_view(R"("abc")"),
             std::string_view("[2, 1]"),
             std::string_view("[1, 2, 3]"),
             std::string_view(R"({"a": 1})"),
             std::string_view(R"({"a": [2], "b": 1})"),
             std::string_view(R"({"a": 1, "b": [2], "c": 3})"),
             std::string_view("1e61"),
         }) {
        agrees(mixed, out, false);
    }
}

// Two numbers whose hashes begin alike: the table finds the slot, and equality decides.
void two_values_of_one_hash() {
    std::pmr::monotonic_buffer_resource scratch;
    const auto low = [&](int i) {
        return static_cast<std::uint32_t>(js::detail::hash(boost::json::value(i), scratch)->bits);
    };
    BOOST_TEST_EQ(low(32165), low(119699));
    constexpr std::string_view text = R"({"enum": [1, 2, 3, 4, 5, 6, 7, 8, 32165]})";
    agrees(text, "32165", true);
    agrees(text, "119699", false);
    constexpr std::string_view both = R"({"enum": [1, 2, 3, 4, 5, 6, 7, 32165, 119699]})";
    agrees(both, "32165", true);
    agrees(both, "119699", true);
}

// Many values: each is found, and what lies between them is not.
void a_table_of_a_thousand_values() {
    std::string schema = R"({"enum": [)";
    for (int i = 0; i < 1000; ++i) {
        schema += (i == 0 ? "" : ", ") + std::to_string(2 * i);
    }
    schema += "]}";
    const js::schema s = compiled(schema, true);
    int found = 0;
    for (int i = 0; i < 2000; ++i) {
        found += s.is_valid(boost::json::value(i)) == (i % 2 == 0) ? 1 : 0;
    }
    BOOST_TEST_EQ(found, 2000);
}

// Reading a value to hash it stops once it is larger than every value of the enum, as comparing
// it did: the scratch a deep one would take is never asked for.
void a_value_larger_than_every_one_is_not_read() {
    const js::schema s = compiled(nine, true);
    boost::json::array wide(100000, boost::json::value(boost::json::array(1)));
    webcpp::test::counting_resource memory(std::pmr::get_default_resource());
    BOOST_TEST(!s.is_valid(boost::json::value(std::move(wide)), js::validate_options(),
                           js::schema::allocator_type(&memory)));
    BOOST_TEST_EQ(memory.allocations, 0U);
}

}  // namespace

int main() {
    the_text();
    a_schema_explains_the_plan_is_valid_runs();
    unoptimized_plans_are_one();
    a_large_enum_is_hashed_in_both_plans();
    a_hashed_enum_holds_what_it_lists();
    two_values_of_one_hash();
    a_table_of_a_thousand_values();
    a_value_larger_than_every_one_is_not_read();
    return boost::report_errors();
}
