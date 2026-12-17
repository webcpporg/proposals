// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_VALUES_HPP
#define WEBCPP_BITCOIN_VALUES_HPP

#include <array>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <span>
#include <vector>
#include <webcpp/bitcoin/config.hpp>

namespace webcpp::bitcoin {
using byte = unsigned char;
using bytes = std::pmr::vector<byte>;
using wire = std::span<byte const>;
using header_bytes = std::array<byte, 80>;
using resource = std::pmr::memory_resource;
template <class T>
using result = boost::system::result<T>;
enum class error {
    malformed = 1,
    encoding,
    size,
    range,
    empty,
    backend,
    profile,
    alignment,
    instance,
    stale,
    unavailable,
    parameters,
    closed
};

namespace detail {
struct category final : boost::system::error_category {
    const char* name() const noexcept override { return "webcpp.bitcoin"; }

    std::string message(int code) const override {
        constexpr const char* messages[] = {"success",
                                            "malformed input",
                                            "encoding mismatch",
                                            "wrong size",
                                            "out of range",
                                            "empty handle",
                                            "kernel failure",
                                            "invalid flags",
                                            "prevout mismatch",
                                            "foreign instance",
                                            "stale revision",
                                            "data unavailable",
                                            "parameter mismatch",
                                            "closed manager"};
        return code >= 0 && code < 14 ? messages[code] : "unknown error";
    }
};
}  // namespace detail

inline boost::system::error_code failure(error e) {
    static const detail::category domain;
    return {static_cast<int>(e), domain};
}

template <class Tag, class T>
struct nominal {
    T value{};
    bool operator==(nominal const&) const = default;
};
using txid = nominal<struct txid_tag, std::array<byte, 32>>;
using block_hash = nominal<struct block_hash_tag, std::array<byte, 32>>;
using wtxid = nominal<struct wtxid_tag, std::array<byte, 32>>;
using input_index = nominal<struct input_index_tag, std::uint32_t>;
using output_index = nominal<struct output_index_tag, std::uint32_t>;
using transaction_index = nominal<struct transaction_index_tag, std::uint32_t>;
using sequence = nominal<struct sequence_tag, std::uint32_t>;
using locktime = nominal<struct locktime_tag, std::uint32_t>;
using timestamp = nominal<struct timestamp_tag, std::uint32_t>;
using nonce = nominal<struct nonce_tag, std::uint32_t>;
using bits = nominal<struct bits_tag, std::uint32_t>;
using height = nominal<struct height_tag, std::int32_t>;
using version = nominal<struct version_tag, std::int32_t>;
using raw_satoshi_value = nominal<struct raw_satoshi_value_tag, std::int64_t>;
using input_count = nominal<struct input_count_tag, std::size_t>;
using output_count = nominal<struct output_count_tag, std::size_t>;
using transaction_count = nominal<struct transaction_count_tag, std::size_t>;
using byte_count = nominal<struct byte_count_tag, std::size_t>;
using weight_units = nominal<struct weight_units_tag, std::uint64_t>;
using virtual_bytes = nominal<struct virtual_bytes_tag, std::uint64_t>;

using merkle_root = nominal<struct merkle_root_tag, std::array<byte, 32>>;
using vout_index = nominal<struct vout_tag, std::uint32_t>;
using confirmation_count = nominal<struct confirmations_tag, std::uint32_t>;
using transaction_version = nominal<struct tx_version_tag, std::int32_t>;
template <class T>
concept identifier = std::same_as<T, txid> || std::same_as<T, wtxid> || std::same_as<T, block_hash>;

template <identifier T>
struct wire_hash_bytes {
    std::array<byte, 32> data;

    constexpr T identifier_value() const { return T{data}; }
};

template <identifier T>
struct display_hash_hex {
    std::array<char, 64> text;
};

template <identifier T>
constexpr display_hash_hex<T> display(T id) {
    constexpr auto alphabet = "0123456789abcdef";
    display_hash_hex<T> hex{};
    for (std::size_t i = 0; i < 32; ++i) {
        auto c = id.value[31 - i];
        hex.text[2 * i] = alphabet[c >> 4];
        hex.text[2 * i + 1] = alphabet[c & 15];
    }
    return hex;
}

template <identifier T>
inline result<T> parse_display(display_hash_hex<T> const& hex) {
    auto digit = [](char x) {
        if (x >= '0' && x <= '9')
            return x - '0';
        if (x >= 'a' && x <= 'f')
            return x - 'a' + 10;
        if (x >= 'A' && x <= 'F')
            return x - 'A' + 10;
        return -1;
    };
    T id{};
    for (size_t i = 0; i < 32; ++i) {
        int a = digit(hex.text[2 * i]), b = digit(hex.text[2 * i + 1]);
        if (a < 0 || b < 0)
            return failure(error::encoding);
        id.value[31 - i] = static_cast<byte>(16 * a + b);
    }
    return id;
}

struct outpoint {
    txid id;
    vout_index index;
    bool operator==(outpoint const&) const = default;

    bool is_null() const { return id == txid{} && index.value == UINT32_MAX; }
};

/** A checked amount in satoshis. Arithmetic rejects a result outside MoneyRange. */
class money {
    std::int64_t n;

    explicit constexpr money(std::int64_t v) : n(v) {}

public:
    static constexpr std::int64_t limit = 2100000000000000;

    constexpr auto value() const { return n; }

    static result<money> make(raw_satoshi_value raw) {
        if (raw.value < 0 || raw.value > limit)
            return failure(error::range);
        return money(raw.value);
    }

    template <std::int64_t V>
    static consteval money constant() {
        static_assert(V >= 0 && V <= limit, "money outside satoshi range");
        return money(V);
    }

    result<money> add(money v) const { return make({n + v.n}); }

    result<money> subtract(money v) const { return make({n - v.n}); }
};

struct script_pubkey {
    bytes data;
};

struct script_sig {
    bytes data;
};

struct witness {
    bytes data;
};

struct kernel {};
enum class capability {
    script,
    chain,
    check,
    construction,
    wtxid,
    tx_version,
    witness_presence,
    merkle_root
};
template <class B, capability C>
inline constexpr bool supports_v =
    std::same_as<B, kernel> && (C == capability::script || C == capability::chain ||
                                C == capability::check || C == capability::construction);
template <class B>
concept script_backend = supports_v<B, capability::script>;

struct mainnet {};

struct testnet {};

struct testnet4 {};

struct signet {};

struct regtest {};
template <class N>
concept network = std::same_as<N, mainnet> || std::same_as<N, testnet> ||
                  std::same_as<N, testnet4> || std::same_as<N, regtest> || std::same_as<N, signet>;
}  // namespace webcpp::bitcoin

namespace webcpp::bitcoin::backends {
using bitcoinkernel = kernel;
}

namespace webcpp::bitcoin::primitives {
using bitcoin::block_hash;
using bitcoin::money;
using bitcoin::outpoint;
using bitcoin::raw_satoshi_value;
using bitcoin::script_pubkey;
using bitcoin::script_sig;
using bitcoin::txid;
using bitcoin::wtxid;
}  // namespace webcpp::bitcoin::primitives

#endif  // WEBCPP_BITCOIN_VALUES_HPP
