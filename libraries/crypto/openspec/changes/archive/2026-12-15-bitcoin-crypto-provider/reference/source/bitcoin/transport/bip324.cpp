// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bitcoin/transport/bip324.hpp>

#include <webcpp/secure/erase_secret.hpp>
#include <webcpp/secure/timing_guard.hpp>

#include <crypto/chacha20.h>
#include <crypto/chacha20poly1305.h>

#include <array>
#include <functional>
#include <memory>
#include <new>

namespace webcpp::bitcoin::transport {
namespace {
constexpr std::uint32_t rekey_interval = 224;
static_assert(packet_overhead == 3 + 1 + FSChaCha20Poly1305::EXPANSION);

bool overlaps(std::span<std::uint8_t const> left, std::span<std::uint8_t const> right) noexcept {
    if (left.empty() || right.empty())
        return false;
    std::less<> before;
    return before(left.data(), right.data() + right.size()) &&
           before(right.data(), left.data() + left.size());
}
}  // namespace

struct detail::direction::state {
    FSChaCha20 lengths;
    FSChaCha20Poly1305 payloads;

    state(length_key length, payload_key payload) noexcept
        : lengths(std::as_bytes(length.bytes), rekey_interval),
          payloads(std::as_bytes(payload.bytes), rekey_interval) {}
};

detail::direction::direction(length_key length, payload_key payload) noexcept {
    [[maybe_unused]] secure::timing_guard const timing_scope;
    static_assert(sizeof(state) <= sizeof storage_ && alignof(state) <= alignof(direction));
    std::construct_at(reinterpret_cast<state*>(storage_), length, payload);
}

detail::direction::state& detail::direction::engines() noexcept {
    return *std::launder(reinterpret_cast<state*>(storage_));
}

detail::direction::~direction() {
    [[maybe_unused]] secure::timing_guard const timing_scope;
    std::destroy_at(&engines());
    secure::erase_secret(storage_);
}

bool bip324_sender::seal(std::span<std::uint8_t> frame, std::span<std::uint8_t const> contents,
                         std::span<std::uint8_t const> aad, packet_kind kind) noexcept {
    [[maybe_unused]] secure::timing_guard const timing_scope;
    if (contents.size() > max_contents || frame.size() != contents.size() + packet_overhead ||
        overlaps(frame, contents) || overlaps(frame, aad) ||
        (kind != packet_kind::deliver && kind != packet_kind::ignore))
        return false;

    auto size = contents.size();
    std::array<std::byte, 3> prefix{static_cast<std::byte>(size & 0xff),
                                    static_cast<std::byte>((size >> 8) & 0xff),
                                    static_cast<std::byte>(size >> 16)};
    auto output = std::as_writable_bytes(frame);
    engines().lengths.Crypt(prefix, output.first<3>());
    const std::array header{static_cast<std::byte>(kind)};
    engines().payloads.Encrypt(header, std::as_bytes(contents), std::as_bytes(aad),
                               output.subspan(3));
    return true;
}

std::optional<std::size_t> bip324_receiver::read_length(std::span<std::uint8_t const, 3> prefix,
                                                        std::size_t limit) noexcept {
    [[maybe_unused]] secure::timing_guard const timing_scope;
    if (next_ != phase::prefix)
        return std::nullopt;
    std::array<std::byte, 3> bytes{};
    engines().lengths.Crypt(std::as_bytes(prefix), bytes);
    pending_ = std::to_integer<std::size_t>(bytes[0]) |
               (std::to_integer<std::size_t>(bytes[1]) << 8) |
               (std::to_integer<std::size_t>(bytes[2]) << 16);
    if (pending_ > limit) {
        next_ = phase::failed;
        return std::nullopt;
    }
    next_ = phase::body;
    return pending_;
}

std::optional<packet_kind> bip324_receiver::open(std::span<std::uint8_t> contents,
                                                 std::span<std::uint8_t const> body,
                                                 std::span<std::uint8_t const> aad) noexcept {
    [[maybe_unused]] secure::timing_guard const timing_scope;
    if (next_ != phase::body || contents.size() != pending_ ||
        body.size() != pending_ + packet_overhead - 3 || overlaps(contents, body) ||
        overlaps(contents, aad))
        return std::nullopt;
    std::array<std::byte, 1> header{};
    if (!engines().payloads.Decrypt(std::as_bytes(body), std::as_bytes(aad), header,
                                    std::as_writable_bytes(contents))) {
        next_ = phase::failed;
        return std::nullopt;
    }
    next_ = phase::prefix;
    return (header.front() & std::byte{0x80}) == std::byte{0} ? packet_kind::deliver
                                                              : packet_kind::ignore;
}

}  // namespace webcpp::bitcoin::transport
