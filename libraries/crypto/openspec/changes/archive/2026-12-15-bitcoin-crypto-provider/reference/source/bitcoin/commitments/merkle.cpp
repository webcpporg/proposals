// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bitcoin/merkle.hpp>
#include <webcpp/hash/detail/bitcoin_crypto_bridge.hpp>

#include <crypto/sha256.h>

#include <algorithm>
#include <cstring>

namespace webcpp::bitcoin::merkle {

boost::system::result<root_result> root_in_place(std::span<std::uint8_t> hashes) noexcept {
    constexpr std::size_t width = CSHA256::OUTPUT_SIZE;
    static_assert(width == 32);
    if (hashes.size() % width != 0)
        return hash::error::invalid_parameters;
    if (hashes.empty())
        return root_result{};
    if (hashes.size() > width && !hash::detail::btc::prepare_sha256())
        return hash::error::backend_failure;

    root_result result;
    auto* data = hashes.data();
    std::size_t count = hashes.size() / width;
    while (count > 1) {
        const auto pairs = count / 2;
        for (std::size_t i = 0; i < pairs && !result.mutated; ++i) {
            auto const* left = data + i * (2 * width);
            result.mutated = std::memcmp(left, left + width, width) == 0;
        }
        // A complete batch never touches an odd trailing hash. Pair it with
        // itself separately so the caller need not supply an extra slot.
        SHA256D64(data, data, pairs);
        if (count % 2) {
            auto const* last = data + pairs * (2 * width);
            std::array<std::uint8_t, 2 * width> pair;
            std::copy_n(last, width, pair.begin());
            std::copy_n(last, width, pair.begin() + width);
            SHA256D64(data + pairs * width, pair.data(), 1);
        }
        count = pairs + count % 2;
    }
    std::copy_n(data, width, result.root.begin());
    return result;
}

}  // namespace webcpp::bitcoin::merkle
