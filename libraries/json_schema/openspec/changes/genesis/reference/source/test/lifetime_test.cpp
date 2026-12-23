// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// An outcome keeps its compiled schema alive past the schema's last handle, and gives back the
// schema's memory when it goes; it holds the names `propertyNames` failed on.

#include <webcpp/json_schema/validator/validator.hpp>

#include "counting_resource.hpp"

#include <boost/config.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>

#include <array>
#include <cstddef>
#include <memory_resource>
#include <optional>

namespace js = webcpp::json_schema;

namespace {

// Writes over the stack a finished call used, so that an outcome that points into it shows.
BOOST_NOINLINE void overwrite_stack() {
    std::array<volatile unsigned char, std::size_t{48} * 1024> bytes;  // NOLINT(*-member-init)
    for (volatile unsigned char& byte : bytes) {
        byte = 0xA5;
    }
}

}  // namespace

int main() {
    const js::validator_for<js::draft2020_12> validator;
    const boost::json::value instance = boost::json::parse(R"({"a": "too long"})");
    std::optional<js::outcome> kept;
    {
        auto schema =
            validator.compile(boost::json::parse(R"({"properties": {"a": {"maxLength": 2}}})"));
        kept.emplace(*schema->validate(instance));
    }  // the handle is gone; the outcome keeps the compiled schema alive
    BOOST_TEST(!kept->valid());
    BOOST_TEST_EQ(kept->errors()[0].expected(), 2);
    BOOST_TEST_EQ(kept->errors()[0].keyword_location(), "/properties/a/maxLength");

    // A name is no value of the instance: the outcome holds the one `propertyNames` failed on.
    const boost::json::value named = boost::json::parse(R"({"a name": 1, "another": 2})");
    const auto names_schema =
        validator.compile(boost::json::parse(R"({"propertyNames": {"maxLength": 1}})"));
    const js::outcome names = *names_schema->validate(named);
    const js::outcome others = *names_schema->validate(boost::json::parse(R"({"unrelated": 1})"));
    if (BOOST_TEST_EQ(names.errors().size(), 3U)) {
        BOOST_TEST_EQ(names.errors()[0].received(), "a name");
        BOOST_TEST_EQ(names.errors()[1].received(), "another");
        BOOST_TEST(&names.errors()[2].received() == &named);
    }
    BOOST_TEST_EQ(others.errors()[0].received(), "unrelated");

    // The schema `false` has no keyword whose value is expected: the compiled schema holds it.
    const auto never = validator.compile(boost::json::parse(R"({"properties": {"a": false}})"));
    const js::outcome refused = *never->validate(instance);
    overwrite_stack();
    BOOST_TEST(refused.errors()[0].kind() == js::error_kind::false_schema);
    BOOST_TEST_EQ(refused.errors()[0].expected(), false);

    webcpp::test::counting_resource schema_memory;
    {
        std::pmr::monotonic_buffer_resource arena(&schema_memory);
        std::optional<js::outcome> late;
        {
            auto schema = validator.compile(boost::json::parse(R"({"type": "string"})"),
                                            js::compile_options(),
                                            std::pmr::polymorphic_allocator<std::byte>(&arena));
            late.emplace(*schema->validate(boost::json::parse("1")));
        }
        BOOST_TEST(!late->valid());
    }  // the user releases the arena after the last outcome
    BOOST_TEST_EQ(schema_memory.live, 0U);
    return boost::report_errors();
}
