// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <webcpp/bencode/serialize.hpp>

namespace bc = webcpp::bencode;

struct wrong_sink {
    bool write(bc::bytes_view);
};

static_assert(bc::byte_sink_for<bc::span_sink>);
static_assert(bc::byte_sink_for<bc::count_sink>);
static_assert(!bc::byte_sink_for<wrong_sink>);
static_assert(!bc::byte_sink_for<std::byte*>);
static_assert(!std::copy_constructible<bc::serializer>);
static_assert(std::same_as<decltype(bc::serialized_size(bc::value{})), bc::result<std::size_t>>);
static_assert(std::same_as<decltype(bc::serialize(bc::value{})), bc::result<bc::bytes>>);
static_assert(std::same_as<decltype(bc::serialize(bc::value{}, static_cast<std::byte*>(nullptr))),
                           bc::result<bc::output_result<std::byte*>>>);

int main() {
    return boost::report_errors();
}
