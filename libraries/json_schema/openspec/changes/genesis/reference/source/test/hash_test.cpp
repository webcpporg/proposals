// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The hash of a JSON value: one for every value that detail::equal says is the same, whatever its
// numbers' form and its members' order.

#include "counting_resource.hpp"

#include <webcpp/json_schema.hpp>
#include <webcpp/json_schema/detail/compiler/enum_table.hpp>
#include <webcpp/json_schema/detail/json/equal.hpp>
#include <webcpp/json_schema/detail/json/hash.hpp>
#include <webcpp/json_schema/ir/ids.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/monotonic_resource.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory_resource>
#include <numeric>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

std::uint64_t hash_of(const boost::json::value& v) {
    std::pmr::monotonic_buffer_resource scratch;
    const auto found = js::detail::hash(v, scratch);
    BOOST_TEST(found.has_value());
    return found ? found->bits : 0;
}

std::uint64_t h(std::string_view text) {
    return hash_of(boost::json::parse(text));
}

void equal_values_have_one_hash() {
    BOOST_TEST_EQ(h("1"), h("1.0"));
    BOOST_TEST_EQ(h("100"), h("1e2"));
    BOOST_TEST_EQ(h("-0.0"), h("0"));
    BOOST_TEST_EQ(h("0.5"), h("5e-1"));
    BOOST_TEST_EQ(hash_of(boost::json::value(std::int64_t{7})),
                  hash_of(boost::json::value(std::uint64_t{7})));
    BOOST_TEST_EQ(h(R"({"a": 1, "b": [true, null]})"), h(R"({"b": [true, null], "a": 1.0})"));
}

// Neither is JSON, but a value built in code holds them, and equality finds each equal to itself.
void values_that_are_not_finite() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    BOOST_TEST_EQ(hash_of(boost::json::value(nan)), hash_of(boost::json::value(-nan)));
    BOOST_TEST_EQ(hash_of(boost::json::value(infinity)), hash_of(boost::json::value(infinity)));
    BOOST_TEST_NE(hash_of(boost::json::value(infinity)), hash_of(boost::json::value(-infinity)));
    BOOST_TEST_NE(hash_of(boost::json::value(infinity)), hash_of(boost::json::value(nan)));
}

void different_values_differ() {
    BOOST_TEST_NE(h("[1, 2]"), h("[2, 1]"));
    BOOST_TEST_NE(h("18446744073709551615"), h("18446744073709551616"));
    BOOST_TEST_NE(h("1"), h("-1"));
    BOOST_TEST_NE(h("1"), h("10"));
    BOOST_TEST_NE(h("1"), h(R"("1")"));
    BOOST_TEST_NE(h("null"), h("false"));
    BOOST_TEST_NE(h("true"), h("false"));
    BOOST_TEST_NE(h("[]"), h("{}"));
    BOOST_TEST_NE(h("[]"), h("[[]]"));
    BOOST_TEST_NE(h("[[1], 2]"), h("[1, [2]]"));
    BOOST_TEST_NE(h(R"({"a": 1, "b": 2})"), h(R"({"a": 2, "b": 1})"));
    BOOST_TEST_NE(h(R"({"a": {"b": 1}})"), h(R"({"b": {"a": 1}})"));
}

void few_collide() {
    std::unordered_set<std::uint32_t> seen;
    int collisions = 0;
    for (int i = 0; i < 10000; ++i) {
        const boost::json::value v =
            i % 2 == 0 ? boost::json::value(i) : boost::json::value(std::to_string(i));
        collisions += seen.insert(static_cast<std::uint32_t>(hash_of(v))).second ? 0 : 1;
    }
    BOOST_TEST_LT(collisions, 10);
}

// What two values weigh is the same when they are equal, so that one heavier than every value of a
// set is in none of it, and is told so before it is read whole.
void a_value_past_the_limit_has_none() {
    std::pmr::monotonic_buffer_resource scratch;
    const auto weight = [&](std::string_view text) {
        return js::detail::hash(boost::json::parse(text), scratch)->weight;
    };
    BOOST_TEST_EQ(weight("1"), 1U);
    BOOST_TEST_EQ(weight(R"("abc")"), 4U);
    BOOST_TEST_EQ(weight("[1, [2]]"), 4U);
    BOOST_TEST_EQ(weight(R"({"ab": "c", "d": 1})"), 7U);
    for (const std::string_view text : {
             std::string_view("1"),
             std::string_view(R"("abc")"),
             std::string_view("[1, [2]]"),
             std::string_view(R"({"ab": "c", "d": 1})"),
         }) {
        const boost::json::value v = boost::json::parse(text);
        const std::size_t whole = weight(text);
        BOOST_TEST(js::detail::hash(v, scratch, whole).has_value());
        BOOST_TEST(!js::detail::hash(v, scratch, whole - 1).has_value());
    }
    // One with more items or members than that is refused before they are queued.
    boost::json::array items(1000);
    boost::json::object members;
    for (int i = 0; i < 1000; ++i) {
        members[std::to_string(i)] = i;
    }
    webcpp::test::counting_resource counted;
    BOOST_TEST(!js::detail::hash(boost::json::value(std::move(items)), counted, 999).has_value());
    BOOST_TEST(!js::detail::hash(boost::json::value(std::move(members)), counted, 999).has_value());
    BOOST_TEST_EQ(counted.peak, 0U);
}

// A value that an enum repeats takes one slot: with one for each, a long enum of one value would
// take the square of its length to fill.
void a_repeated_value_has_one_slot() {
    const std::array<boost::json::value, 3> values{1, 2, 1.0};
    std::vector<std::uint32_t> ids(1000, 0);
    ids.push_back(1);
    ids.push_back(2);
    std::pmr::monotonic_buffer_resource scratch;
    const auto count = static_cast<std::uint32_t>(ids.size());
    std::vector<std::uint32_t> table(static_cast<std::size_t>(js::detail::enum_table_size(count)));
    const auto value_of = [&](std::uint32_t id) -> const boost::json::value& {
        return values.at(id);
    };
    BOOST_TEST(js::detail::fill_enum_table(table, 0, ids, value_of, scratch));
    std::size_t taken = 0;
    for (std::size_t i = js::detail::enum_header + 1; i < table.size(); i += 2) {
        taken += table[i] != static_cast<std::uint32_t>(js::ir::no_value) ? 1 : 0;
    }
    BOOST_TEST_EQ(taken, 2U);
}

// Values chosen for their hashes, all of which start at one slot: the table is given up, and the
// `enum` compared one by one, since building it would take the square of the values.
void values_that_collide_have_no_table() {
    std::pmr::monotonic_buffer_resource scratch;
    constexpr std::uint32_t count = 256;
    constexpr std::uint64_t last = (2 * count) - 1;
    boost::json::array colliding;
    for (std::int64_t n = 0; colliding.size() < count; ++n) {
        const auto hashed = js::detail::hash(boost::json::value(n), scratch);
        if (hashed && (hashed->bits & last) == 0) {
            colliding.push_back(n);
        }
    }
    std::vector<std::uint32_t> ids(count);
    std::iota(ids.begin(), ids.end(), 0U);
    std::vector<std::uint32_t> table(static_cast<std::size_t>(js::detail::enum_table_size(count)));
    BOOST_TEST(!js::detail::fill_enum_table(
        table, 0, ids,
        [&](std::uint32_t id) -> const boost::json::value& { return colliding.at(id); }, scratch));

    const boost::json::value last_one = colliding.back();
    const js::validator validator;
    const auto schema = validator.compile({{"enum", colliding}});
    BOOST_TEST(schema->is_valid(last_one));
    BOOST_TEST(!schema->is_valid("a"));
}

// A value too deep for the C++ stack: the walk is iterative, and its scratch is the caller's.
void a_deep_value_is_walked() {
    boost::json::monotonic_resource storage;  // frees the value at once, not level by level
    constexpr std::size_t depth = 100000;
    boost::json::value v = boost::json::array(&storage);
    for (std::size_t i = 1; i < depth; ++i) {
        boost::json::array outer(&storage);
        outer.push_back(std::move(v));
        v = std::move(outer);
    }
    std::pmr::monotonic_buffer_resource scratch;
    const auto found = js::detail::hash(v, scratch);
    BOOST_TEST_EQ(found ? found->weight : 0, depth);
}

// Every pair of these is equal exactly when its hashes are.
void it_agrees_with_equality() {
    constexpr auto texts = std::to_array<std::string_view>({
        "null",
        "true",
        "false",
        "0",
        "-0.0",
        "1",
        "1.0",
        "1.5",
        "15e-1",
        "-1",
        "1e60",
        R"("")",
        R"("0")",
        R"("a")",
        "[]",
        "[0]",
        "[-0]",
        "[0, 1]",
        "[1, 0]",
        "{}",
        R"({"": 0})",
        R"({"a": 0, "b": 1})",
        R"({"b": 1.0, "a": 0.0})",
        R"({"a": 1, "b": 0})",
        R"([{"a": [1]}])",
        R"([{"a": [1.0]}])",
    });
    std::pmr::monotonic_buffer_resource scratch;
    for (const std::string_view a : texts) {
        for (const std::string_view b : texts) {
            const boost::json::value x = boost::json::parse(a);
            const boost::json::value y = boost::json::parse(b);
            if (!BOOST_TEST_EQ(js::detail::equal(x, y, scratch), hash_of(x) == hash_of(y))) {
                std::cerr << "  " << a << " and " << b << '\n';
            }
        }
    }
}

}  // namespace

int main() {
    equal_values_have_one_hash();
    values_that_are_not_finite();
    different_values_differ();
    few_collide();
    a_value_past_the_limit_has_none();
    a_repeated_value_has_one_slot();
    values_that_collide_have_no_table();
    a_deep_value_is_walked();
    it_agrees_with_equality();
    return boost::report_errors();
}
