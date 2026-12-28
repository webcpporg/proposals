// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// What a user keyword's function throws goes through the call that asked it, which leaves nothing
// behind: a load, a validation of either kind, an emit.

#include <webcpp/json_schema.hpp>

#include "counting_resource.hpp"
#include "require.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/value.hpp>
#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <exception>
#include <memory_resource>

namespace js = webcpp::json_schema;

namespace {

using keyword = js::basic_user_keyword<js::default_traits>;
using vocabulary = js::basic_vocabulary<js::default_traits>;

class thrown : public std::exception {};

boost::system::result<void> check_or_throw(const boost::json::value& v) {
    if (v.is_null()) {
        throw thrown{};
    }
    return {};
}

boost::system::result<bool> validate_or_throw(const js::user_call& call) {
    if (call.instance.is_null()) {
        throw thrown{};
    }
    return true;
}

boost::system::result<boost::json::value> write_or_throw(
    const boost::json::value& /*v*/, js::dialect /*target*/,
    const boost::json::storage_ptr& /*storage*/) {
    throw thrown{};
}

}  // namespace

int main() {
    const std::array keywords{
        keyword{
            .name = "x-a",
            .check = check_or_throw,
            .validate = validate_or_throw,
            .write = write_or_throw,
        },
    };
    const std::array v{vocabulary{.uri = "urn:v", .keywords = keywords}};
    const js::compile_options options{.vocabularies = v};
    const js::validator validator;
    webcpp::test::counting_resource memory;
    const std::pmr::polymorphic_allocator<std::byte> allocator(&memory);

    BOOST_TEST_THROWS(
        (void)validator.load(boost::json::parse(R"({"x-a": null})"), options, allocator), thrown);
    BOOST_TEST_EQ(memory.live, 0U);

    const auto schema = validator.compile(boost::json::parse(R"({"items": {"x-a": 1}})"), options);
    webcpp::test::require(BOOST_TEST(schema.has_value()));
    const boost::json::value instance = boost::json::parse("[1, null]");
    BOOST_TEST_THROWS((void)schema->is_valid(instance, {}, allocator), thrown);
    BOOST_TEST_THROWS((void)schema->validate(instance, {}, allocator), thrown);
    BOOST_TEST_EQ(memory.live, 0U);

    BOOST_TEST_THROWS(
        (void)js::emit(schema->ir(), js::dialect::draft7, {.scratch = &memory, .vocabularies = v}),
        thrown);
    BOOST_TEST_EQ(memory.live, 0U);
    return boost::report_errors();
}
