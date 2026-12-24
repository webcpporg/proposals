// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A validation whose resource is exhausted by a long IRI throws what the resource throws, as it
// does for its own memory; it does not end the program.

#include <webcpp/json_schema.hpp>

#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <memory_resource>
#include <string>

namespace js = webcpp::json_schema;

int main() {
    const js::validator validator;
    const auto schema =
        validator.compile(boost::json::parse(R"({"format": "iri"})"), {.format_assertion = true});
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    std::string iri = "http://example.com/";
    for (int i = 0; i < 600; ++i) {
        iri += "\xC3\xA9";
    }
    const boost::json::value instance(iri);
    const std::pmr::polymorphic_allocator<std::byte> none(std::pmr::null_memory_resource());
    BOOST_TEST(schema->is_valid(boost::json::value("http://example.com/"), {}, none));
    BOOST_TEST(schema->is_valid(instance));
    BOOST_TEST(!schema->is_valid(instance, {}, none));
    const auto outcome = schema->validate(instance, js::validate_options(), none);
    BOOST_TEST(outcome.has_error() && outcome.error().code == js::errc::not_enough_memory);
    return boost::report_errors();
}
