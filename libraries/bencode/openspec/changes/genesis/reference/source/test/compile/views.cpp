// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <webcpp/bencode/views.hpp>

#include <concepts>
#include <cstddef>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bv = webcpp::bencode::views;

template <class range>
concept borrowed_forward =
    std::ranges::view<range> && std::ranges::borrowed_range<range> &&
    std::ranges::sized_range<range const> && std::ranges::common_range<range const> &&
    std::ranges::forward_range<range const>;

static_assert(borrowed_forward<bv::list_view>);
static_assert(borrowed_forward<bv::dictionary_view>);
static_assert(!std::ranges::bidirectional_range<bv::list_view>);
static_assert(!std::ranges::bidirectional_range<bv::dictionary_view>);
static_assert(std::ranges::contiguous_range<bv::byte_string_view>);
static_assert(std::ranges::borrowed_range<bv::byte_string_view>);
static_assert(!std::ranges::view<bv::value_view>);
static_assert(!std::ranges::range<bv::integer_view>);
static_assert(!std::ranges::borrowed_range<bv::document_view>);
static_assert(!std::copy_constructible<bv::document_view>);
static_assert(std::move_constructible<bv::document_view>);
static_assert(std::copyable<bv::value_view>);
static_assert(std::same_as<std::ranges::range_value_t<bv::list_view>, bv::value_view>);

template <class range>
concept indexable = requires(range&& input) {
    bv::parse_view(static_cast<range&&>(input));
    bv::inspect_view(static_cast<range&&>(input));
};

static_assert(!indexable<std::string&>);
static_assert(!indexable<std::string_view>);
static_assert(indexable<std::span<std::byte const>>);
static_assert(indexable<std::vector<std::byte> const&>);
static_assert(!indexable<std::vector<std::byte>>);
static_assert(!indexable<std::string>);
static_assert(!indexable<std::vector<double>&>);

template <class owner>
concept navigable = requires(owner&& value) { static_cast<owner&&>(value).root(); };

static_assert(navigable<bv::document_view&>);
static_assert(navigable<bv::document_view const&>);
static_assert(!navigable<bv::document_view>);
static_assert(!navigable<bv::document_view const>);

int main() {
    return boost::report_errors();
}
