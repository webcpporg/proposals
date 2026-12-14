// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bitcoin/transport/bip324.hpp>

#include <boost/core/lightweight_test.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace {
namespace wire = webcpp::bitcoin::transport;
using byte = std::uint8_t;
using wire::packet_kind;

static_assert(!std::is_copy_constructible_v<wire::bip324_sender>);
static_assert(!std::is_move_constructible_v<wire::bip324_sender>);
static_assert(!std::is_copy_constructible_v<wire::bip324_receiver>);
static_assert(!std::is_move_constructible_v<wire::bip324_receiver>);
static_assert(!std::is_convertible_v<wire::length_key, wire::payload_key>);

template <std::size_t N>
consteval auto hex(char const (&input)[N]) {
    static_assert(N % 2 == 1);
    auto digit = [](char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; };
    std::array<byte, N / 2> result{};
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = static_cast<byte>(digit(input[2 * i]) * 16 + digit(input[2 * i + 1]));
    return result;
}

// BIP 324 packet encoding rows 1 and 2, using the directional keys after HKDF.
// https://github.com/bitcoin/bips/blob/master/bip-0324/packet_encoding_test_vectors.csv
constexpr auto initiator_l =
    hex("9a6478b5fbab1f4dd2f78994b774c03211c78312786e602da75a0d1767fb55cf");
constexpr auto initiator_p =
    hex("7d0c7820ba6a4d29ce40baf2caa6035e04f1e1cefd59f3e7e59e9e5af84f1f51");

template <std::size_t N>
void check_vector(std::size_t index, wire::length_key length, wire::payload_key payload,
                  std::array<byte, N> const& message,
                  std::array<byte, N + wire::packet_overhead> const& expected) {
    wire::bip324_sender sender(length, payload);
    wire::bip324_receiver receiver(length, payload);
    for (std::size_t i = 0; i < index; ++i) {
        std::array<byte, wire::packet_overhead> dummy{};
        BOOST_TEST(sender.seal(dummy, {}, {}, packet_kind::ignore));
        BOOST_TEST(receiver.read_length(std::span(dummy).first<3>(), N) == 0);
        BOOST_TEST(receiver.open({}, std::span(dummy).subspan(3), {}) == packet_kind::ignore);
    }
    std::array<byte, N + wire::packet_overhead> packet{};
    BOOST_TEST(sender.seal(packet, message, {}));
    BOOST_TEST(packet == expected);
    std::array<byte, N> recovered{};
    BOOST_TEST(receiver.read_length(std::span(expected).template first<3>(), N) == N);
    BOOST_TEST(receiver.open(recovered, std::span(expected).subspan(3), {}) ==
               packet_kind::deliver);
    BOOST_TEST(recovered == message);
}

// The second packet in the first vector encodes 01 00 00 as 75 30 d2.
// Apply that keystream to 03 02 01 to exercise all three length octets.
void check_length_encoding() {
    wire::bip324_sender sender({initiator_l}, {initiator_p});
    wire::bip324_receiver receiver({initiator_l}, {initiator_p});
    std::array<byte, wire::packet_overhead> dummy{};
    BOOST_TEST(sender.seal(dummy, {}, {}, packet_kind::ignore));
    BOOST_TEST(receiver.read_length(std::span(dummy).first<3>(), 0) == 0);
    BOOST_TEST(receiver.open({}, std::span(dummy).subspan(3), {}) == packet_kind::ignore);
    std::array<byte, 0x010203> message{};
    std::array<byte, message.size() + wire::packet_overhead> packet{};
    BOOST_TEST(sender.seal(packet, message, {}));
    auto prefix = std::span(packet).first<3>();
    BOOST_TEST(std::ranges::equal(prefix, hex("7732d3")));
    BOOST_TEST(receiver.read_length(prefix, message.size()) == message.size());
    BOOST_TEST(receiver.open(message, std::span(packet).subspan(3), {}) == packet_kind::deliver);
}

void check_boundary_and_errors() {
    constexpr wire::length_key length{initiator_l};
    constexpr wire::payload_key payload{initiator_p};
    wire::bip324_sender sender(length, payload);
    wire::bip324_receiver receiver(length, payload);
    constexpr auto message = hex("fe42");
    constexpr auto aad = hex("ffac43");
    std::array<byte, wire::packet_overhead + message.size()> packet{};
    std::array<byte, message.size()> recovered{};
    auto prefix = std::span(packet).first<3>();
    auto body = std::span(packet).subspan(3);
    BOOST_TEST(!sender.seal(body, message, aad));
    BOOST_TEST(!sender.seal(packet, prefix.first<2>(), aad));
    BOOST_TEST(!sender.seal(packet, message, prefix));
    BOOST_TEST(!receiver.open(recovered, body, aad));
    for (unsigned i = 0; i < 225; ++i) {
        auto associated = i == 0 ? std::span<byte const>(aad) : std::span<byte const>{};
        BOOST_TEST(sender.seal(packet, message, associated));
        BOOST_TEST(receiver.read_length(prefix, message.size()) == message.size());
        BOOST_TEST(!receiver.read_length(prefix, message.size()));
        BOOST_TEST(!receiver.open({}, body, associated));
        BOOST_TEST(!receiver.open(recovered, body.first(1), associated));
        BOOST_TEST(!receiver.open(body.first(2), body, associated));
        BOOST_TEST(receiver.open(recovered, body, associated) == packet_kind::deliver);
        BOOST_TEST(recovered == message);
    }

    wire::bip324_sender fresh(length, payload);
    BOOST_TEST(fresh.seal(packet, message, aad));
    wire::bip324_receiver bounded(length, payload);
    BOOST_TEST(!bounded.read_length(prefix, 1));
    BOOST_TEST(bounded.failed());
    BOOST_TEST(!bounded.read_length(prefix, message.size()));

    for (bool alter_tag : {false, true}) {
        wire::bip324_receiver target(length, payload);
        BOOST_TEST(target.read_length(prefix, message.size()) == message.size());
        if (alter_tag)
            packet.back() ^= 1;
        recovered.fill(0x5a);
        auto supplied = alter_tag ? std::span<byte const>(aad) : std::span<byte const>{};
        BOOST_TEST(!target.open(recovered, body, supplied));
        BOOST_TEST(recovered == hex("5a5a"));
        BOOST_TEST(target.failed());
        if (alter_tag)
            packet.back() ^= 1;
        BOOST_TEST(!target.open(recovered, body, aad));
        BOOST_TEST(!target.read_length(prefix, message.size()));
    }
}
}  // namespace

void test_transport() {
    check_vector(1, {initiator_l}, {initiator_p}, hex("8e"),
                 hex("7530d2a18720162ac09c25329a60d75adf36eda3c3"));
    constexpr auto responder_l =
        hex("7f457572e4260c611a6858acc8f325d87a3c8af8a59ce1da26ef6041f35715e8");
    constexpr auto responder_p =
        hex("1fe4d56334f5b0a5bd3c71ce4e338f40fc7e194925daa7ee6ce98aecf1766d7c");
    check_vector(999, {responder_l}, {responder_p}, hex("3eb1d4e98035cfd8eeb29bac969ed3824a"),
                 hex("d78adbcba0eebfb15cfbd8142c84dc729d233d0dc11b1d851e46a114122b8d5b96b7d59317"));
    check_length_encoding();
    check_boundary_and_errors();
}
