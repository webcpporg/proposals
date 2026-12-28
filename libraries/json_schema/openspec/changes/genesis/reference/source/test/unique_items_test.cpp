// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// `uniqueItems`: the pair it finds is the first of every pair, as comparing each item with every
// other gives it, and an array of different items costs what reading it costs.

#include <webcpp/json_schema/detail/json/equal.hpp>
#include <webcpp/json_schema/detail/json/hash.hpp>
#include <webcpp/json_schema/detail/json/unique.hpp>
#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/array.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory_resource>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace js = webcpp::json_schema;

namespace {

using found_pair = std::optional<std::pair<std::size_t, std::size_t>>;

/** What a search found, and how many pairs it compared. */
struct search {
    found_pair pair;
    std::size_t compared = 0;
};

search find_in(const boost::json::array& items) {
    std::pmr::monotonic_buffer_resource scratch;
    search out;
    out.pair = js::detail::first_equal_items(
        items, scratch,
        [&](const boost::json::value& a, const boost::json::value& b) {
            ++out.compared;
            return js::detail::equal(a, b, scratch);
        },
        [&](const boost::json::value& v) -> std::optional<std::uint64_t> {
            return js::detail::hash(v, scratch)->bits;
        },
        [] { return false; });
    return out;
}

/** The first pair of every pair, by its definition. */
found_pair compare_all(const boost::json::array& items) {
    std::pmr::monotonic_buffer_resource scratch;
    for (std::size_t i = 0; i < items.size(); ++i) {
        for (std::size_t j = i + 1; j < items.size(); ++j) {
            if (js::detail::equal(items[i], items[j], scratch)) {
                return std::pair(i, j);
            }
        }
    }
    return std::nullopt;
}

void different_items_are_not_compared_with_each_other() {
    boost::json::array items;
    for (int i = 0; i < 2000; ++i) {
        items.push_back(boost::json::value{{"id", i}, {"name", "one"}});
    }
    const search found = find_in(items);
    BOOST_TEST(!found.pair);
    BOOST_TEST_LT(found.compared, 100U);  // not the 1,999,000 pairs
}

/** Every pair of them would be 199,990,000 comparisons, far past the default budget. */
void many_different_items_are_within_the_budget() {
    boost::json::array items;
    for (int i = 0; i < 20'000; ++i) {
        items.push_back(boost::json::value{{"id", i}, {"name", "one"}});
    }
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({"uniqueItems": true})"));
    const boost::json::value instance(std::move(items));
    BOOST_TEST(schema->is_valid(instance));
    BOOST_TEST(schema->validate(instance)->valid());
}

void the_first_pair_is_the_one_every_pair_gives() {
    const auto texts = std::to_array<std::string_view>({
        "[1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 2.0, 1.0]",
        "[1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 1]",
        R"([{"a": 1, "b": 2}, 1, 2, 3, 4, 5, 6, 7, {"b": 2.0, "a": 1}])",
        R"([null, false, 0, "", [], {}, true, 1, "1", [1], [[]]])",
        "[1, 1]",
        "[1]",
        "[]",
    });
    for (const std::string_view text : texts) {
        const auto items = boost::json::parse(text).as_array();
        BOOST_TEST(find_in(items).pair == compare_all(items));
    }
}

/** Arrays of 0 to 39 small numbers, so that many have two equal items and many have none. */
void random_arrays_agree_with_every_pair() {
    // The same numbers each run.
    // NOLINTNEXTLINE(bugprone-random-generator-seed,cert-msc32-c,cert-msc51-cpp)
    std::mt19937 random(20261225);
    std::size_t with_a_pair = 0;
    for (int round = 0; round < 2000; ++round) {
        boost::json::array items;
        const std::size_t size = random() % 40;
        while (items.size() < size) {
            const auto n = static_cast<std::int64_t>(random() % 400);
            items.push_back(random() % 2 == 0 ? boost::json::value(n)
                                              : boost::json::value(static_cast<double>(n)));
        }
        const found_pair wanted = compare_all(items);
        with_a_pair += wanted ? 1U : 0U;
        BOOST_TEST(find_in(items).pair == wanted);
    }
    BOOST_TEST_GT(with_a_pair, 200U);
    BOOST_TEST_LT(with_a_pair, 1800U);
}

void a_search_told_to_stop_finds_nothing() {
    std::pmr::monotonic_buffer_resource scratch;
    const auto items = boost::json::parse("[1, 1, 1, 1, 1, 1, 1, 1, 1, 1]").as_array();
    const auto found = js::detail::first_equal_items(
        items, scratch, [](const auto&, const auto&) { return false; },
        [](const auto&) { return std::optional<std::uint64_t>(0); }, [] { return true; });
    BOOST_TEST(!found);
}

/** The error names the two items, also when the array is long enough for hashes. */
void the_error_names_the_first_pair() {
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({"uniqueItems": true})"));
    const auto instance = boost::json::parse("[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 3.0, 1]");
    BOOST_TEST(!schema->is_valid(instance));
    const auto outcome = schema->validate(instance);
    if (BOOST_TEST_EQ(outcome->errors().size(), 1U)) {
        const auto& value = outcome->errors()[0].details().value;
        const auto* const indices = std::get_if<std::span<const std::size_t>>(&value);
        if (BOOST_TEST(indices != nullptr) && BOOST_TEST_EQ(indices->size(), 2U)) {
            BOOST_TEST_EQ((*indices)[0], 1U);
            BOOST_TEST_EQ((*indices)[1], 11U);
        }
    }
}

}  // namespace

int main() {
    different_items_are_not_compared_with_each_other();
    many_different_items_are_within_the_budget();
    the_first_pair_is_the_one_every_pair_gives();
    random_arrays_agree_with_every_pair();
    a_search_told_to_stop_finds_nothing();
    the_error_names_the_first_pair();
    std::cout << "unique items checks done\n";
    return boost::report_errors();
}
