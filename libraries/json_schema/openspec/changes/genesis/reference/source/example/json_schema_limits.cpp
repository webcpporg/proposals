// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A limit reached rejects an instance as a wrong one does: the kind of the error tells the two
// apart, and a higher limit accepts the instance that was not wrong.

#include <webcpp/json_schema.hpp>

#include <boost/json/parse.hpp>

#include <iostream>
#include <string_view>

namespace js = webcpp::json_schema;

int main() {
    // tag::limits[]
    const js::validator validator;
    const auto schema = validator.compile(boost::json::parse(R"({"items": {"type": "integer"}})"));
    const auto report = [&](std::string_view text, const js::validate_options& options) {
        const auto instance = boost::json::parse(text);
        const auto outcome = schema->validate(instance, options);
        std::cout << text << ' ' << (outcome->valid() ? "accepted" : "rejected") << '\n';
        for (const auto& error : outcome->errors()) {
            const bool unfinished = error.kind() == js::error_kind::work_limit ||
                                    error.kind() == js::error_kind::depth_limit ||
                                    error.kind() == js::error_kind::pattern_limit;
            std::cout << (unfinished ? "  not finished: " : "  wrong: ") << outcome->message(error)
                      << '\n';
        }
    };
    report("[1, 2, 3, 4, 5, 6, 7, 8]", {.work_budget = 5});
    report("[1, 2, 3, 4, 5, 6, 7, 8]", {.work_budget = 1'000});
    report(R"([1, "2"])", {.work_budget = 1'000});
    // end::limits[]
}
