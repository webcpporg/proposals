// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_TRANSPORT_BIP324_HPP
#define WEBCPP_BITCOIN_TRANSPORT_BIP324_HPP

#include <webcpp/config.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace webcpp::bitcoin::transport {

/** Borrow distinct, freshly derived keys for one direction during construction only.
 *  The caller owns the original bytes and their erasure. */
struct length_key {
    std::span<std::uint8_t const, 32> bytes;
};

struct payload_key {
    std::span<std::uint8_t const, 32> bytes;
};
enum class packet_kind : std::uint8_t { deliver = 0, ignore = 0x80 };
inline constexpr std::size_t packet_overhead = 3 + 1 + 16;
inline constexpr std::size_t max_contents = 0xffffff;

namespace detail {
class direction {
    alignas(std::max_align_t) std::byte storage_[384];

protected:
    struct state;
    direction(length_key length, payload_key payload) noexcept;
    direction(direction const&) = delete;
    direction& operator=(direction const&) = delete;
    ~direction();
    state& engines() noexcept;
};
}  // namespace detail

/** One outbound packet stream. Serialize calls and supply the transport AAD for each packet. */
class bip324_sender final : private detail::direction {
public:
    bip324_sender(length_key length, payload_key payload) noexcept : direction(length, payload) {}

    /** Write the entire frame into a disjoint buffer. A rejected call consumes no counters. */
    [[nodiscard]] bool seal(std::span<std::uint8_t> frame, std::span<std::uint8_t const> contents,
                            std::span<std::uint8_t const> aad,
                            packet_kind kind = packet_kind::deliver) noexcept;
};

/** One inbound packet stream. Serialize calls and close the connection on failure. */
class bip324_receiver final : private detail::direction {
    enum class phase { prefix, body, failed };
    phase next_ = phase::prefix;
    std::size_t pending_ = 0;

public:
    bip324_receiver(length_key length, payload_key payload) noexcept : direction(length, payload) {}

    /** The three-byte length is unauthenticated. Enforce a local cap before buffering a body. */
    [[nodiscard]] std::optional<std::size_t> read_length(std::span<std::uint8_t const, 3> prefix,
                                                         std::size_t limit) noexcept;

    /** Supply exactly length + 17 bytes after the prefix. Write into a disjoint output only
     * after authentication. Discard ignored contents. Local size and alias errors allow retry. */
    [[nodiscard]] std::optional<packet_kind> open(std::span<std::uint8_t> contents,
                                                  std::span<std::uint8_t const> body,
                                                  std::span<std::uint8_t const> aad) noexcept;

    /** Authentication failure and exceeding the configured length cap are terminal. */
    [[nodiscard]] bool failed() const noexcept { return next_ == phase::failed; }
};
}  // namespace webcpp::bitcoin::transport
#endif  // WEBCPP_BITCOIN_TRANSPORT_BIP324_HPP
