// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A plan's table holds at most 2^32 - 1 entries, since 2^32 - 1 is no_block and no_location, and
// never more than its vector's max_size(), which is the smaller of the two on a 32-bit target
// such as wasm32. Past either, the compiler raises one std::length_error, with its own message,
// which a build with exceptions catches. A small max_size stands in for wasm32's here. Built
// without exceptions, the test passes a table's limit, which must end the program before main
// returns (the Jamfile runs it as a test that fails, WEBCPP_TEST_JSON_SCHEMA_CALL defined).

#include <webcpp/json_schema/detail/compiler/compile.hpp>
#include <webcpp/json_schema/detail/compiler/plan.hpp>
#include <webcpp/json_schema/traits.hpp>
#include <webcpp/json_schema/validator/options.hpp>
#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory_resource>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace js = webcpp::json_schema;

namespace {

#ifndef WEBCPP_TEST_JSON_SCHEMA_CALL

constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();

// The new and delete resource's allocator, whose vectors of instructions hold at most four, as a
// 32-bit target's hold fewer than 2^32 - 1.
template <class T>
class capped_allocator {
public:
    using value_type = T;

    capped_allocator() noexcept = default;

    template <class U>
    explicit capped_allocator(const capped_allocator<U>& /*other*/) noexcept {}

    T* allocate(std::size_t n) {
        return static_cast<T*>(
            std::pmr::new_delete_resource()->allocate(n * sizeof(T), alignof(T)));
    }

    void deallocate(T* p, std::size_t n) noexcept {
        std::pmr::new_delete_resource()->deallocate(static_cast<void*>(p), n * sizeof(T),
                                                    alignof(T));
    }

    [[nodiscard]] std::size_t max_size() const noexcept {
        if constexpr (std::is_same_v<T, js::detail::instruction>) {
            return 4;
        } else {
            return std::numeric_limits<std::size_t>::max() / sizeof(T);
        }
    }

    template <class U>
    bool operator==(const capped_allocator<U>& /*other*/) const noexcept {
        return true;
    }
};

struct capped_traits : js::default_traits {
    using allocator_type = capped_allocator<std::byte>;
};

void an_index_below_both_limits_is_returned() {
    BOOST_TEST_EQ(js::detail::plan_index(0, 1, 10), 0U);
    BOOST_TEST_EQ(js::detail::plan_index(9, 1, 10), 9U);
    BOOST_TEST_EQ(js::detail::plan_index(4, 6, 10), 4U);
    BOOST_TEST_EQ(js::detail::plan_index(0xFFFF'FFFEU, 1, unbounded), 0xFFFF'FFFEU);
}

void past_max_size_is_a_length_error() {
    BOOST_TEST_THROWS((void)js::detail::plan_index(10, 1, 10), std::length_error);
    BOOST_TEST_THROWS((void)js::detail::plan_index(9, 2, 10), std::length_error);
    BOOST_TEST_THROWS((void)js::detail::plan_index(0, 11, 10), std::length_error);
}

void past_the_last_index_is_a_length_error() {
    BOOST_TEST_THROWS((void)js::detail::plan_index(0xFFFF'FFFFU, 1, unbounded), std::length_error);
    if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
        BOOST_TEST_THROWS(
            (void)js::detail::plan_index(0, static_cast<std::size_t>(0x1'0000'0000ULL), unbounded),
            std::length_error);
    }
}

void both_limits_raise_the_same_message() {
    std::string by_size;
    std::string by_index;
    try {
        (void)js::detail::plan_index(10, 1, 10);
    } catch (const std::length_error& e) {
        by_size = e.what();
    }
    try {
        (void)js::detail::plan_index(0xFFFF'FFFFU, 1, unbounded);
    } catch (const std::length_error& e) {
        by_index = e.what();
    }
    BOOST_TEST_EQ(by_size, "webcpp::json_schema: a plan is full");
    BOOST_TEST_EQ(by_index, "webcpp::json_schema: a plan is full");
}

// compile_plan checks each table against its own vector's max_size(): four instructions fit, the
// fifth is the compiler's length_error, never the vector's own.
void compile_plan_checks_each_table_against_its_max_size() {
    const js::basic_validator<capped_traits, js::draft2020_12> capped;
    const capped_allocator<std::byte> allocator;
    const auto four = capped.load(boost::json::parse(R"({"type": "null", "minLength": 1})"),
                                  js::basic_compile_options<capped_traits>(), allocator);
    if (!BOOST_TEST(four.has_value())) {
        return;
    }
    BOOST_TEST(js::detail::compile_plan(*four, allocator).has_value());
    const auto five =
        capped.load(boost::json::parse(R"({"type": "null", "minLength": 1, "const": 1})"),
                    js::basic_compile_options<capped_traits>(), allocator);
    if (!BOOST_TEST(five.has_value())) {
        return;
    }
    std::string refused;
    try {
        (void)js::detail::compile_plan(*five, allocator);
    } catch (const std::length_error& e) {
        refused = e.what();
    }
    BOOST_TEST_EQ(refused, "webcpp::json_schema: a plan is full");
}

#endif

}  // namespace

int main() {
#ifdef WEBCPP_TEST_JSON_SCHEMA_CALL
    (void)js::detail::plan_index(10, 1, 10);
    return 0;
#else
    an_index_below_both_limits_is_returned();
    past_max_size_is_a_length_error();
    past_the_last_index_is_a_length_error();
    both_limits_raise_the_same_message();
    compile_plan_checks_each_table_against_its_max_size();
    return boost::report_errors();
#endif
}
