// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The typed mapping fuzz target, under both timestamp policies. Whenever the
// input is a valid document, direct parsing and projection from its view
// must report the same failure, or the same value; the incremental typed
// parser fed one byte at a time must agree with direct parsing on every
// input, so acceptance never depends on fragmentation; an accepted value
// must serialize and read back unchanged.

#include "support/common.hpp"
#include "support/probe.hpp"

#include <webcpp/message_pack/adapters.hpp>

#include <cstdint>
#include <cstdlib>

namespace {

using namespace test;
using model::probe;

void require(bool condition) {
    if (!condition) {
        std::abort();
    }
}

void check(mp::byte_view input, mp::parse_options const& options) {
    auto const size = input.size();
    probe direct{};
    error_code direct_ec;
    mp::parse_into(direct, input, direct_ec, options);

    // One byte at a time: the same verdict as one write.
    probe streamed{};
    mp::parser_for<probe> p(options, &streamed);
    error_code streamed_ec;
    std::size_t at = 0;
    while (!streamed_ec && !p.done() && at < size) {
        at += p.write_some(at + 1 < size, input.subspan(at, 1), streamed_ec);
    }
    if (!streamed_ec && !p.done()) {
        (void)p.write_some(false, input.subspan(at), streamed_ec);
    }
    bool const streamed_whole = !streamed_ec && p.done() && at == size;
    require(streamed_whole == !direct_ec);
    if (!direct_ec) {
        require(streamed == direct);
    }

    auto const doc = mp::parse_view(input, options);
    if (doc) {
        probe projected{};
        error_code projected_ec;
        mp::adapters::project(doc->root(), projected, projected_ec);
        require(projected_ec == direct_ec);
        if (!direct_ec) {
            require(projected == direct);
        }
    }

    if (!direct_ec) {
        error_code ec;
        auto const again = mp::serialize(direct, ec);
        require(!ec);
        probe back{};
        mp::parse_into(back, mp::byte_view(again), ec, options);
        require(!ec && back == direct);
    }
}

}  // namespace

// libFuzzer calls the target by this name.
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const* data, std::size_t size) {
    auto const input = mp::byte_view(reinterpret_cast<std::byte const*>(data), size);
    mp::parse_options options{};
    check(input, options);
    options.timestamps = mp::timestamp_policy::opaque;
    check(input, options);
    return 0;
}
