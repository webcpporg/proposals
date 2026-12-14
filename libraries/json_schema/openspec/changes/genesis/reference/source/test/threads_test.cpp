// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// One compiled schema shared by eight threads, half with is_valid and half with validate, each
// in its own resource.

#include <webcpp/json_schema/validator/validator.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <atomic>
#include <memory_resource>
#include <thread>
#include <vector>

namespace js = webcpp::json_schema;

int main() {
    const js::validator_for<js::draft2020_12> validator;
    const auto schema = validator.compile(boost::json::parse(R"({
        "type": "array",
        "items": {"anyOf": [{"type": "string", "pattern": "^[a-z]+$"}, {"minimum": 3}]}
    })"));
    const auto good = boost::json::parse(R"(["abc", 4, "z"])");
    const auto bad = boost::json::parse(R"(["abc", 2, "Z"])");
    std::atomic<int> wrong{0};
    std::vector<std::thread> threads;
    threads.reserve(8);
    for (int t = 0; t < 8; ++t) {
        threads.emplace_back([&, t] {
            std::pmr::monotonic_buffer_resource own;
            for (int i = 0; i < 2000; ++i) {
                const bool g = t % 2 == 0
                                   ? schema->is_valid(good, js::validate_options(), &own)
                                   : schema->validate(good, js::validate_options(), &own)->valid();
                const bool b = t % 2 == 0
                                   ? schema->is_valid(bad, js::validate_options(), &own)
                                   : schema->validate(bad, js::validate_options(), &own)->valid();
                wrong += (g && !b) ? 0 : 1;
                own.release();
            }
        });
    }
    for (auto& thread : threads) {
        thread.join();
    }
    BOOST_TEST_EQ(wrong.load(), 0);
    return boost::report_errors();
}
