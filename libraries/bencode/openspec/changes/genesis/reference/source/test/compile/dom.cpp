// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <webcpp/bencode/value.hpp>

#include <concepts>
#include <ranges>
#include <type_traits>

namespace bc = webcpp::bencode;

static_assert(std::regular<bc::value>);
static_assert(std::regular<bc::integer>);
static_assert(!std::constructible_from<bc::value, bool>);
static_assert(!std::constructible_from<bc::value, double>);
static_assert(!std::constructible_from<bc::value, std::nullptr_t>);
static_assert(!std::ranges::range<bc::value>);
static_assert(std::ranges::random_access_range<bc::byte_string>);
static_assert(std::ranges::sized_range<bc::byte_string>);
static_assert(std::ranges::random_access_range<bc::list const>);
static_assert(std::ranges::common_range<bc::list>);
static_assert(!std::ranges::borrowed_range<bc::list>);
static_assert(std::same_as<std::ranges::range_reference_t<bc::list>, bc::value const&>);
static_assert(std::ranges::bidirectional_range<bc::dictionary>);
static_assert(std::ranges::sized_range<bc::dictionary>);
static_assert(std::ranges::common_range<bc::dictionary const>);
static_assert(!std::ranges::borrowed_range<bc::dictionary>);
static_assert(std::same_as<std::ranges::range_reference_t<bc::dictionary>,
                           bc::dictionary::value_type const&>);

int main() {
    BOOST_TEST(bc::value{}.is_integer());
    return boost::report_errors();
}
