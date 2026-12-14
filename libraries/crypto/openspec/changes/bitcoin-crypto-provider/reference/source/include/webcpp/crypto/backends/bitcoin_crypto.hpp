// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CRYPTO_BACKENDS_BITCOIN_CRYPTO_HPP
#define WEBCPP_CRYPTO_BACKENDS_BITCOIN_CRYPTO_HPP

#if !defined(WEBCPP_CRYPTO_HAS_BITCOIN_CRYPTO) || !defined(WEBCPP_CRYPTO_HAS_CTAES)
#error "Link /webcpp/crypto//bitcoin_crypto for the Bitcoin Crypto engines and shared ctaes."
#else
#include <webcpp/crypto/backends/ctaes.hpp>
#include <webcpp/crypto/detail/families.hpp>
#include <webcpp/crypto/error.hpp>
#include <webcpp/crypto/supports.hpp>
#include <webcpp/secure/erase_secret.hpp>
#include <webcpp/secure/timing_guard.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>

namespace webcpp::crypto::backends {
/** Select the provider explicitly. The production capability generator owns its table. */
struct bitcoin_crypto {
    static constexpr std::string_view name = "bitcoin_crypto";
};
}  // namespace webcpp::crypto::backends

namespace webcpp::crypto::detail {
namespace bitcoin {
using byte = std::uint8_t;
using bytes = std::span<byte>;
using input = std::span<byte const>;
using key_view = std::span<byte const, 32>;
using nonce_view = std::span<byte const, 12>;

// Keep Core's C++ types private to one translation unit.
void apply(key_view key, nonce_view nonce, std::uint32_t counter, bytes data) noexcept;
void authenticate(key_view key, input message, std::span<byte, 16> tag) noexcept;
void seal(key_view key, nonce_view nonce, input aad, bytes frame) noexcept;
[[nodiscard]] bool open(key_view key, nonce_view nonce, input aad, bytes frame) noexcept;

inline bool overlaps(input left, input right) noexcept {
    if (left.empty() || right.empty())
        return false;
    std::less<byte const*> before;
    return before(left.data(), right.data() + right.size()) &&
           before(right.data(), left.data() + left.size());
}
}  // namespace bitcoin

// Use the current key schedule, functions, canary and wipe path. The archive
// supplies ctaes via aes.cpp, so this profile never compiles ctaes.c twice.
template <std::size_t N>
struct block_state<backends::bitcoin_crypto, N> : block_state<backends::ctaes, N> {};

template <std::size_t N>
struct block_engine<backends::bitcoin_crypto, N> : block_engine<backends::ctaes, N> {
    using state = block_state<backends::bitcoin_crypto, N>;
};

template <std::size_t N>
inline constexpr bool specialized_engine_v<block_engine<backends::bitcoin_crypto, N>> =
    N == 16 || N == 24 || N == 32;

template <>
struct stream_state<families::chacha20, backends::bitcoin_crypto> {
    std::array<std::uint8_t, 32> key{};
};

template <>
struct stream_engine<families::chacha20, backends::bitcoin_crypto> {
    using state = stream_state<families::chacha20, backends::bitcoin_crypto>;

    [[nodiscard]] static boost::system::result<void> init(state& target,
                                                          bitcoin::input key) noexcept {
        if (key.size() != target.key.size())
            return error::invalid_key_size;
        std::ranges::copy(key, target.key.begin());
        return {};
    }

    [[nodiscard]] static boost::system::result<void> apply(state& current,
                                                           bitcoin::nonce_view nonce,
                                                           std::uint32_t counter,
                                                           bitcoin::bytes data) noexcept {
        // The public stream cipher validates counter exhaustion before dispatch.
        bitcoin::apply(current.key, nonce, counter, data);
        return {};
    }

    static void move(state& target, state& source) noexcept {
        target.key = source.key;
        reset(source);
    }

    static void reset(state& target) noexcept { secure::erase_secret(target.key); }
};

template <>
struct authenticator_engine<families::poly1305, backends::bitcoin_crypto> {
    [[nodiscard]] static boost::system::result<void> authenticate(
        bitcoin::key_view one_time_key, bitcoin::input message,
        std::span<std::uint8_t, 16> tag) noexcept {
        bitcoin::authenticate(one_time_key, message, tag);
        return {};
    }
};

template <>
inline constexpr bool
    specialized_engine_v<stream_engine<families::chacha20, backends::bitcoin_crypto>> = true;
template <>
inline constexpr bool
    specialized_engine_v<authenticator_engine<families::poly1305, backends::bitcoin_crypto>> = true;

static_assert(backend::block_cipher<block_engine<backends::bitcoin_crypto, 16>>);
static_assert(backend::block_cipher<block_engine<backends::bitcoin_crypto, 24>>);
static_assert(backend::block_cipher<block_engine<backends::bitcoin_crypto, 32>>);
static_assert(backend::stream_cipher<stream_engine<families::chacha20, backends::bitcoin_crypto>,
                                     families::chacha20>);
static_assert(
    backend::authenticator<authenticator_engine<families::poly1305, backends::bitcoin_crypto>,
                           families::poly1305>);

// Draft equivalents of the generated table rows. No defaults change.
template <>
inline constexpr bool supported<families::aes_block, tags::aes128, backends::bitcoin_crypto> = true;
template <>
inline constexpr bool supported<families::aes_block, tags::aes192, backends::bitcoin_crypto> = true;
template <>
inline constexpr bool supported<families::aes_block, tags::aes256, backends::bitcoin_crypto> = true;
template <>
inline constexpr bool supported<families::chacha20, families::chacha20, backends::bitcoin_crypto> =
    true;
template <>
inline constexpr bool supported<families::poly1305, families::poly1305, backends::bitcoin_crypto> =
    true;
template <>
inline constexpr bool capability_supported<capabilities::aes_block, backends::bitcoin_crypto> =
    true;
template <>
inline constexpr bool capability_supported<capabilities::chacha20, backends::bitcoin_crypto> = true;
template <>
inline constexpr bool capability_supported<capabilities::poly1305, backends::bitcoin_crypto> = true;
}  // namespace webcpp::crypto::detail

namespace webcpp::crypto::ciphers {
/** RFC 8439 with the tag at the end of caller storage. Use a unique nonce per key and
 * message. The frame, including tag space, must be disjoint from the key, nonce and AAD.
 */
template <class Backend>
struct combined_chacha20_poly1305;

template <>
struct combined_chacha20_poly1305<backends::bitcoin_crypto> {
    using key_type = detail::bitcoin::key_view;
    using nonce_type = detail::bitcoin::nonce_view;
    static constexpr auto tag_size = families::chacha20_poly1305::tag_size;
    static constexpr auto max_message_size = families::chacha20_poly1305::max_message_size;

    /** Reserve the final 16 bytes before calling. The tag is written there. */
    [[nodiscard]] static boost::system::result<void> seal(key_type key, nonce_type nonce,
                                                          detail::bitcoin::input aad,
                                                          detail::bitcoin::bytes frame) noexcept {
        secure::timing_guard const guard;
        auto valid = check(key, nonce, aad, frame);
        if (!valid)
            return valid.error();
        detail::bitcoin::seal(key, nonce, aad, frame);
        return {};
    }

    /** On success, borrow the decrypted prefix. A bad tag wipes that prefix. */
    [[nodiscard]] static boost::system::result<std::span<std::uint8_t>> open(
        key_type key, nonce_type nonce, detail::bitcoin::input aad,
        detail::bitcoin::bytes frame) noexcept {
        secure::timing_guard const guard;
        auto valid = check(key, nonce, aad, frame);
        if (!valid)
            return valid.error();
        auto payload = frame.first(frame.size() - tag_size);
        if (!detail::bitcoin::open(key, nonce, aad, frame)) {
            secure::erase_secret(payload);
            return error::authentication_failed;
        }
        return payload;
    }

private:
    [[nodiscard]] static boost::system::result<void> check(key_type key, nonce_type nonce,
                                                           detail::bitcoin::input aad,
                                                           detail::bitcoin::bytes frame) noexcept {
        if (frame.size() < tag_size || detail::bitcoin::overlaps(frame, key) ||
            detail::bitcoin::overlaps(frame, nonce) || detail::bitcoin::overlaps(frame, aad))
            return error::invalid_input_size;
        if (frame.size() - tag_size > max_message_size)
            return error::message_too_long;
        return {};
    }
};
}  // namespace webcpp::crypto::ciphers
#endif
#endif
