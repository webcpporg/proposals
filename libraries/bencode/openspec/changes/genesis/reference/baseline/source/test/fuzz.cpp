// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <cstdint>
#include <cstdlib>
#include <webcpp/bencode.hpp>

// Keep this oracle independent of internal tokens or storage choices.
extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const* data, std::size_t size) {
    namespace bc = webcpp::bencode;
    if (size > 65536)
        return 0;
    auto input = std::as_bytes(std::span{data, size});
    auto ok = bc::validate_canonical(input);
    auto doc = bc::views::parse_view(input);
    auto tree = bc::parse(input);
    if (bool(ok) != bool(doc) || bool(doc) != bool(tree))
        std::abort();
    if (!tree)
        return 0;
    auto bytes = bc::serialize(*tree);
    if (!bytes || !std::ranges::equal(input, *bytes))
        std::abort();
    auto original = doc->root().encoded_bytes();
    if (original.data() != input.data() || original.size() != size)
        std::abort();
    return 0;
}
