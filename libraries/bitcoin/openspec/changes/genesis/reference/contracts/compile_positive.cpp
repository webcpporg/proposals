// SPDX-License-Identifier: BSL-1.0
// Distributed under the Boost Software License, Version 1.0.
// See LICENSE_1_0.txt or https://www.boost.org/LICENSE_1_0.txt.

#include "type_contracts.hpp"

namespace bitcoin = webcpp::bitcoin::reference;
using decoder = bitcoin::backends::decoder;
using verifier = bitcoin::backends::verifier;
using mainnet = bitcoin::networks::mainnet;
using regtest = bitcoin::networks::regtest;

template<class value>
concept accepts_block_hash = requires(const value& input) {
    bitcoin::accept_block_hash_contract(input);
};

template<class value>
concept accepts_checked_transaction = requires(const value& input) {
    bitcoin::accept_checked_transaction_contract(input);
};

template<class script, class transaction>
concept accepts_script_verification = requires(
    const script& input, const transaction& checked)
{
    bitcoin::accept_script_verification_contract(input, checked);
};

static_assert(!std::same_as<bitcoin::txid, bitcoin::block_hash>);
static_assert(!std::same_as<bitcoin::txid, bitcoin::wtxid>);
static_assert(!std::convertible_to<bitcoin::txid, bitcoin::block_hash>);
static_assert(!std::convertible_to<std::int64_t, bitcoin::money>);
static_assert(!std::constructible_from<bitcoin::money, std::int64_t>);
static_assert(!std::default_initializable<bitcoin::money>);

static_assert(bitcoin::money_constant<0>().value() == 0);
static_assert(bitcoin::money_constant<100'000'000>().value() == 100'000'000);
static_assert(bitcoin::money_constant<bitcoin::max_money>().value() ==
    bitcoin::max_money);

static_assert(accepts_block_hash<bitcoin::block_hash>);
static_assert(!accepts_block_hash<bitcoin::txid>);
static_assert(!accepts_block_hash<bitcoin::wtxid>);
static_assert(accepts_checked_transaction<
    bitcoin::structure_checked_transaction<decoder>>);
static_assert(!accepts_checked_transaction<bitcoin::transaction<decoder>>);
static_assert(!std::constructible_from<
    bitcoin::structure_checked_transaction<decoder>,
    const bitcoin::transaction<decoder>&>);

static_assert(accepts_script_verification<
    bitcoin::script_pubkey<verifier>,
    bitcoin::structure_checked_transaction<verifier>>);
static_assert(!accepts_script_verification<
    bitcoin::script_pubkey<decoder>,
    bitcoin::structure_checked_transaction<decoder>>);
static_assert(!accepts_script_verification<
    bitcoin::script_sig<verifier>,
    bitcoin::structure_checked_transaction<verifier>>);

static_assert(bitcoin::same_backend_family<
    bitcoin::block<decoder>, bitcoin::chain_parameters<decoder, mainnet>>);
static_assert(!bitcoin::same_backend_family<
    bitcoin::block<decoder>, bitcoin::chain_parameters<verifier, mainnet>>);
static_assert(bitcoin::same_network<
    bitcoin::chainstate<decoder, mainnet>,
    bitcoin::chain_parameters<decoder, mainnet>>);
static_assert(!bitcoin::same_network<
    bitcoin::chainstate<decoder, mainnet>,
    bitcoin::chain_parameters<decoder, regtest>>);
static_assert(!bitcoin::network_bound_type<bitcoin::block<decoder>>);
static_assert(!bitcoin::network_bound_type<bitcoin::transaction<decoder>>);
static_assert(bitcoin::header_extent_80<const std::byte, 80>);
static_assert(!bitcoin::header_extent_80<const std::byte, 79>);
static_assert(!bitcoin::header_extent_80<const std::byte, std::dynamic_extent>);

constexpr bool backend_diagnostics()
{
    bitcoin::diagnose_backend<decoder>();
    bitcoin::diagnose_backend<verifier>();
    return true;
}
static_assert(backend_diagnostics());

// This translation unit is checked with -fsyntax-only and is never linked.
// The parameters demonstrate possible type relations, not constructed evidence.
void positive_contract_calls(
    const bitcoin::txid& transaction_id,
    const bitcoin::block_hash& hash,
    const bitcoin::block<decoder>& raw_block,
    const bitcoin::chain_parameters<decoder, mainnet>& mainnet_parameters,
    const bitcoin::chain_parameters<decoder, regtest>& regtest_parameters,
    const bitcoin::chainstate<decoder, mainnet>& chain,
    const bitcoin::structure_checked_transaction<decoder>& checked,
    const bitcoin::script_pubkey<verifier>& script,
    const bitcoin::structure_checked_transaction<verifier>& script_transaction,
    std::span<const std::byte, 80> header_bytes)
{
    bitcoin::accept_txid_contract(transaction_id);
    bitcoin::accept_block_hash_contract(hash);
    bitcoin::accept_money_contract(bitcoin::money_constant<1>());
    bitcoin::accept_checked_transaction_contract(checked);
    bitcoin::accept_block_context_contract(raw_block, mainnet_parameters);
    bitcoin::accept_block_context_contract(raw_block, regtest_parameters);
    bitcoin::accept_chain_configuration_contract(chain, mainnet_parameters);
    bitcoin::accept_script_verification_contract(script, script_transaction);
    bitcoin::accept_header_bytes_contract(header_bytes);
}
