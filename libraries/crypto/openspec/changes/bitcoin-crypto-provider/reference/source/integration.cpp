// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/hash/backends/bitcoin_crypto.hpp>
#include <webcpp/hash/digest.hpp>

#ifdef WITH_KERNEL
#include <kernel/bitcoinkernel.h>
#endif

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstdint>

void test_hash() {
#ifdef WITH_KERNEL
    auto* context = btck_context_create(nullptr);
    BOOST_TEST(context != nullptr);
#endif
    namespace hash = webcpp::hash;
    std::array<std::uint8_t, 32> digest{};
    auto result =
        hash::digest_of<hash::digests::sha2_256, hash::backends::bitcoin_crypto>(digest, {});
    constexpr std::array<std::uint8_t, 32> expected{0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14,
                                                    0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
                                                    0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c,
                                                    0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55};
    BOOST_TEST(result && digest == expected);
#ifdef WITH_KERNEL
    if (context)
        btck_context_destroy(context);
#endif
}
