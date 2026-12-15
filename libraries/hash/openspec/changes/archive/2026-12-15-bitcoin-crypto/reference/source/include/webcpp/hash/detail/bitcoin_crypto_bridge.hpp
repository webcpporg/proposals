// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_HASH_DETAIL_BITCOIN_CRYPTO_BRIDGE_HPP
#define WEBCPP_HASH_DETAIL_BITCOIN_CRYPTO_BRIDGE_HPP

// ABI boundary shared with a separately built bridge. No exception-dependent
// WebCpp or Boost definitions cross this boundary.
#include <cstddef>
#include <cstdint>

namespace webcpp::hash::detail::btc {
// One private initializer for the digest engines, MuHash and Merkle reduction.
[[nodiscard]] bool prepare_sha256() noexcept;

enum class algorithm : std::uint8_t { sha1, sha256, sha512, sha3, ripemd, hmac256, hmac512, sip24 };

constexpr std::size_t capacity(algorithm id_value) noexcept {
    switch (id_value) {
        case algorithm::sha1:
        case algorithm::ripemd: return 96;
        case algorithm::sha256: return 104;
        case algorithm::sha512: return 200;
        case algorithm::sha3: return 216;
        case algorithm::hmac256: return 208;
        case algorithm::hmac512: return 400;
        case algorithm::sip24: return 48;
    }
    return 0;
}

struct operations {
    bool (*start)(void*, std::uint8_t const*, std::size_t) noexcept;
    void (*append)(void*, std::uint8_t const*, std::size_t) noexcept;
    void (*finish)(void*, std::uint8_t*) noexcept;
};

// Each algorithm has its own entry so the linker can discard unused algorithms.
extern "C" {
extern operations const webcpp_hash_btc_v1_sha1;
extern operations const webcpp_hash_btc_v1_sha256;
extern operations const webcpp_hash_btc_v1_sha512;
extern operations const webcpp_hash_btc_v1_sha3;
extern operations const webcpp_hash_btc_v1_ripemd;
extern operations const webcpp_hash_btc_v1_hmac256;
extern operations const webcpp_hash_btc_v1_hmac512;
extern operations const webcpp_hash_btc_v1_sip24;
}

template <algorithm Id>
constexpr operations const& provider() noexcept {
    if constexpr (Id == algorithm::sha1)
        return webcpp_hash_btc_v1_sha1;
    if constexpr (Id == algorithm::sha256)
        return webcpp_hash_btc_v1_sha256;
    if constexpr (Id == algorithm::sha512)
        return webcpp_hash_btc_v1_sha512;
    if constexpr (Id == algorithm::sha3)
        return webcpp_hash_btc_v1_sha3;
    if constexpr (Id == algorithm::ripemd)
        return webcpp_hash_btc_v1_ripemd;
    if constexpr (Id == algorithm::hmac256)
        return webcpp_hash_btc_v1_hmac256;
    if constexpr (Id == algorithm::hmac512)
        return webcpp_hash_btc_v1_hmac512;
    if constexpr (Id == algorithm::sip24)
        return webcpp_hash_btc_v1_sip24;
}
}  // namespace webcpp::hash::detail::btc
#endif
