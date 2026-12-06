// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <functional>
#include <string>
#include <vector>
#include <webcpp/cbor/adapters/handler.hpp>
#include <webcpp/cbor/config.hpp>
#include <webcpp/cbor/cursor.hpp>
#include <webcpp/cbor/parser.hpp>
#include <webcpp/cbor/validate.hpp>
#include "corpus_data.hpp"
#include "test_trace.hpp"

namespace cbor = webcpp::cbor;

// Independent EDN expectations agree with eager validation, pull events and every input split.
void imported_cases() {
    std::size_t accepted = 0, rejected = 0;
    for (auto const& fixture : corpus::cases) {
        const auto bytes = corpus::unhex(fixture.hex);
        cbor::validation_options options;
        options.known_tags = fixture.semantic;
        auto validated = cbor::views::validate(bytes, {}, options);
        BOOST_TEST_EQ(validated.has_value(), fixture.accepted);
        if (!fixture.accepted) {
            ++rejected;
            if (validated)
                std::cerr << "Unexpected acceptance: " << fixture.id << "\n";
            if (!validated && fixture.error != 0) {
                if (validated.error().code.value() != fixture.error ||
                    validated.error().offset != fixture.offset)
                    std::cerr << "Diagnostic mismatch: " << fixture.id << " actual "
                              << validated.error().code.value() << ":"
                              << validated.error().offset.value_or(0) << " expected "
                              << fixture.error << ":" << fixture.offset.value_or(0) << "\n";
                BOOST_TEST_EQ(validated.error().code.value(), fixture.error);
                BOOST_TEST(validated.error().offset == fixture.offset);
            }
            continue;
        }
        ++accepted;
        if (!validated) {
            std::cerr << "Unexpected rejection: " << fixture.id << "\n";
            continue;
        }
        corpus::trace pull;
        cbor::bytes_cursor cursor(bytes);
        for (;;) {
            auto event = cursor.next();
            BOOST_TEST(event.has_value());
            if (!event || !*event)
                break;
            pull(**event);
        }
        BOOST_TEST_EQ(pull.value, fixture.trace);
        if (pull.value != fixture.trace)
            std::cerr << "Trace mismatch: " << fixture.id << "\n";

        // Every proper prefix of a complete single item is incomplete.
        for (std::size_t prefix = 0; prefix < bytes.size(); ++prefix)
            BOOST_TEST(!cbor::views::validate(cbor::bytes_view(bytes).first(prefix)));

        for (std::size_t split = 0; split <= bytes.size(); ++split) {
            corpus::trace pushed;
            auto handler = cbor::adapters::event_handler(std::ref(pushed));
            cbor::basic_parser parser(handler);
            auto first = parser.write_some(cbor::bytes_view(bytes).first(split));
            BOOST_TEST(first.has_value());
            if (!first)
                continue;
            if (split != bytes.size()) {
                auto second = parser.write_some(cbor::bytes_view(bytes).subspan(split));
                BOOST_TEST(second.has_value());
                if (!second)
                    continue;
            }
            BOOST_TEST(parser.finish().has_value());
            BOOST_TEST_EQ(pushed.value, fixture.trace);
        }
    }
    BOOST_TEST(accepted >= 80U);
    BOOST_TEST(rejected >= 120U);
}

int main() {
    imported_cases();
    return boost::report_errors();
}
