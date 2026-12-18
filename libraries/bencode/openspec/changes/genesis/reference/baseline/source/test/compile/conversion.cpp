// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/conversion.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <concepts>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

namespace bc = webcpp::bencode;

struct request {};

struct response {};

template <>
struct bc::value_traits<request> {
    static bc::result<bc::value> from(request const&, bc::conversion_context const&);
};

template <>
struct bc::value_traits<response> {
    static bc::result<response> read(bc::value const&, bc::conversion_context const&);
};

template <class T>
concept from_dom = requires(bc::value const& v) {
    { bc::value_to<T>(v) } -> std::same_as<bc::result<T>>;
};

template <class T>
concept to_dom = requires(T const& x) {
    { bc::value_from(x) } -> std::same_as<bc::result<bc::value>>;
};

static_assert(to_dom<request> && !from_dom<request>);
static_assert(!to_dom<response> && from_dom<response>);
static_assert(to_dom<std::vector<request>> && !from_dom<std::vector<request>>);
static_assert(!to_dom<std::vector<response>> && from_dom<std::vector<response>>);
static_assert(to_dom<std::tuple<std::int32_t, std::string>>);
static_assert(from_dom<std::array<std::byte, 32>>);
static_assert(!to_dom<double> && !from_dom<bool> && !to_dom<char>);
static_assert(!to_dom<std::optional<std::int32_t>>);
static_assert(!from_dom<std::variant<std::string, std::int64_t>>);
static_assert(!to_dom<std::map<std::int32_t, std::string>>);
static_assert(!from_dom<std::span<std::byte>>);
static_assert(from_dom<std::span<std::byte const>>);

int main() {
    return boost::report_errors();
}
