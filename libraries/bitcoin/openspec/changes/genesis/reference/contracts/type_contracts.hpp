// SPDX-License-Identifier: BSL-1.0
// Distributed under the Boost Software License, Version 1.0.
// See LICENSE_1_0.txt or https://www.boost.org/LICENSE_1_0.txt.

#ifndef WEBCPP_BITCOIN_REFERENCE_TYPE_CONTRACTS_HPP
#define WEBCPP_BITCOIN_REFERENCE_TYPE_CONTRACTS_HPP

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

// This is a compile-only, standard-library-only contract prototype.
// It is NOT the future production API, a kernel adapter, or a consensus engine.
// All accept_* functions are declarations for unevaluated/syntax-only probes.
// They have no definitions, success paths, linkable implementation, or results.
namespace webcpp::bitcoin::reference {

namespace detail {
struct txid_tag;
struct wtxid_tag;
struct block_hash_tag;
class verification_authority;

template<class value>
using unqualified = std::remove_cvref_t<value>;
} // namespace detail

template<class tag>
class digest final {
public:
    explicit constexpr digest(std::array<std::byte, 32> bytes) noexcept
        : bytes_(bytes)
    {
    }

    [[nodiscard]] constexpr std::array<std::byte, 32> bytes() const noexcept
    {
        return bytes_;
    }

    friend constexpr bool operator==(const digest&, const digest&) = default;

private:
    std::array<std::byte, 32> bytes_;
};

using txid = digest<detail::txid_tag>;
using wtxid = digest<detail::wtxid_tag>;
using block_hash = digest<detail::block_hash_tag>;

template<class value>
concept txid_type = std::same_as<detail::unqualified<value>, txid>;

template<class value>
concept block_hash_type =
    std::same_as<detail::unqualified<value>, block_hash>;

// This bound is an explicit assumption of this reference contract.
// Production code must bind its money rules to the supported backend contract.
inline constexpr std::int64_t max_money =
    std::int64_t{21'000'000} * std::int64_t{100'000'000};

class money;

template<std::int64_t value>
consteval money money_constant();

class money final {
public:
    [[nodiscard]] constexpr std::int64_t value() const noexcept
    {
        return value_;
    }

private:
    explicit constexpr money(std::int64_t value) noexcept : value_(value) {}

    template<std::int64_t value>
    friend consteval money money_constant();

    std::int64_t value_;
};

template<std::int64_t value>
consteval money money_constant()
{
    static_assert(value >= 0,
        "[bitcoin.money.lower_bound] a money constant cannot be negative");
    static_assert(value <= max_money,
        "[bitcoin.money.upper_bound] a money constant exceeds max_money");
    return money{value};
}

template<class value>
concept money_type = std::same_as<detail::unqualified<value>, money>;

// Synthetic backend identifiers for testing type relations and capabilities.
// No identifier below is a usable decoder, verifier, or libbitcoinkernel adapter.
namespace backends {
struct decoder final {};
struct alternate_decoder final {};
struct verifier final {};
} // namespace backends

template<class backend>
concept recognized_backend =
    std::same_as<backend, backends::decoder> ||
    std::same_as<backend, backends::alternate_decoder> ||
    std::same_as<backend, backends::verifier>;

template<class backend>
concept transaction_decoding_backend = recognized_backend<backend>;

template<class backend>
concept script_verification_backend =
    recognized_backend<backend> &&
    std::same_as<backend, backends::verifier>;

// This opt-in diagnostic helper complements signature constraints.
// It does not act as an unconstrained fallback for any accept_* function.
template<class backend>
consteval void diagnose_backend()
{
    static_assert(recognized_backend<backend>,
        "[bitcoin.backend.recognized] the reference backend tag is not recognized");
    if constexpr (recognized_backend<backend>) {
        static_assert(transaction_decoding_backend<backend>,
            "[bitcoin.backend.transaction_decode] transaction decoding is required");
    }
}

namespace networks {
struct mainnet final {};
struct regtest final {};
} // namespace networks

template<class network>
concept recognized_network =
    std::same_as<network, networks::mainnet> ||
    std::same_as<network, networks::regtest>;

struct parsed_tag final {};
struct structure_checked_tag final {};

// These objects are intentionally nonconstructible marker classes.
// No storage, native handle, lifetime policy, or runtime parsing is implemented.
template<recognized_backend backend>
class transaction final {
public:
    using backend_type = backend;
    using state_type = parsed_tag;
    transaction() = delete;
};

template<recognized_backend backend>
class structure_checked_transaction final {
public:
    using backend_type = backend;
    using state_type = structure_checked_tag;

private:
    // A declaration only: there is no constructor body or verification factory.
    explicit structure_checked_transaction(const transaction<backend>&);
    friend class detail::verification_authority;
};

template<recognized_backend backend>
class block final {
public:
    using backend_type = backend;
    // Deliberately no network_type: decoded block bytes are network-neutral.
    block() = delete;
};

template<recognized_backend backend>
class script_pubkey final {
public:
    using backend_type = backend;
    script_pubkey() = delete;
};

template<recognized_backend backend>
class script_sig final {
public:
    using backend_type = backend;
    script_sig() = delete;
};

template<recognized_backend backend, recognized_network network>
class chain_parameters final {
public:
    using backend_type = backend;
    using network_type = network;
    chain_parameters() = delete;
};

template<recognized_backend backend, recognized_network network>
class chainstate final {
public:
    using backend_type = backend;
    using network_type = network;
    chainstate() = delete;
};

namespace detail {
template<class value>
struct is_block : std::false_type {};

template<recognized_backend backend>
struct is_block<block<backend>> : std::true_type {};

template<class value>
struct is_structure_checked_transaction : std::false_type {};

template<recognized_backend backend>
struct is_structure_checked_transaction<
    structure_checked_transaction<backend>> : std::true_type {};

template<class value>
struct is_script_pubkey : std::false_type {};

template<recognized_backend backend>
struct is_script_pubkey<script_pubkey<backend>> : std::true_type {};

template<class value>
struct is_chain_parameters : std::false_type {};

template<recognized_backend backend, recognized_network network>
struct is_chain_parameters<chain_parameters<backend, network>> : std::true_type {};

template<class value>
struct is_chainstate : std::false_type {};

template<recognized_backend backend, recognized_network network>
struct is_chainstate<chainstate<backend, network>> : std::true_type {};
} // namespace detail

template<class value>
concept block_type = detail::is_block<detail::unqualified<value>>::value;

template<class value>
concept structure_checked_transaction_type =
    detail::is_structure_checked_transaction<detail::unqualified<value>>::value;

template<class value>
concept script_pubkey_type =
    detail::is_script_pubkey<detail::unqualified<value>>::value;

template<class value>
concept chain_parameters_type =
    detail::is_chain_parameters<detail::unqualified<value>>::value;

template<class value>
concept chainstate_type =
    detail::is_chainstate<detail::unqualified<value>>::value;

template<class value>
concept backend_bound_type = requires {
    typename detail::unqualified<value>::backend_type;
} && recognized_backend<typename detail::unqualified<value>::backend_type>;

template<class left, class right>
concept same_backend_family =
    backend_bound_type<left> && backend_bound_type<right> &&
    std::same_as<
        typename detail::unqualified<left>::backend_type,
        typename detail::unqualified<right>::backend_type>;

template<class value>
concept network_bound_type = requires {
    typename detail::unqualified<value>::network_type;
} && recognized_network<typename detail::unqualified<value>::network_type>;

template<class left, class right>
concept same_network =
    network_bound_type<left> && network_bound_type<right> &&
    std::same_as<
        typename detail::unqualified<left>::network_type,
        typename detail::unqualified<right>::network_type>;

template<class byte, std::size_t extent>
concept header_extent_80 =
    std::same_as<std::remove_cv_t<byte>, std::byte> && extent == 80;

// Declaration-only acceptance probes. They do not validate or operate on data.
// Their role is to make availability observable through requires expressions.
template<txid_type value>
void accept_txid_contract(const value&);

template<block_hash_type value>
void accept_block_hash_contract(const value&);

template<money_type value>
void accept_money_contract(const value&);

template<structure_checked_transaction_type value>
void accept_checked_transaction_contract(const value&);

template<block_type object, chain_parameters_type parameters>
    requires same_backend_family<object, parameters>
void accept_block_context_contract(const object&, const parameters&);

template<chainstate_type chain, chain_parameters_type parameters>
    requires same_backend_family<chain, parameters> &&
        same_network<chain, parameters>
void accept_chain_configuration_contract(const chain&, const parameters&);

template<script_pubkey_type script,
         structure_checked_transaction_type checked_transaction>
    requires same_backend_family<script, checked_transaction> &&
        script_verification_backend<
            typename detail::unqualified<script>::backend_type>
void accept_script_verification_contract(
    const script&, const checked_transaction&);

template<class byte, std::size_t extent>
    requires header_extent_80<byte, extent>
void accept_header_bytes_contract(std::span<byte, extent>);

} // namespace webcpp::bitcoin::reference

#endif // WEBCPP_BITCOIN_REFERENCE_TYPE_CONTRACTS_HPP
