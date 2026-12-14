// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <cstdint>
#include <webcpp/hash/backends/bitcoin_crypto.hpp>

int main() {
    namespace hash = webcpp::hash;
    std::array<std::uint8_t, 32> output{};
    auto result =
        hash::digest_of<hash::digests::sha2_256, hash::backends::bitcoin_crypto>(output, {});
    return result && output.front() == 0xe3 && output.back() == 0x55 ? 0 : 1;
}
