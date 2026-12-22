// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

void rejected(
    const bitcoin::chainstate<
        bitcoin::backends::decoder, bitcoin::networks::mainnet>& chain,
    const bitcoin::chain_parameters<
        bitcoin::backends::decoder, bitcoin::networks::regtest>& parameters)
{
    bitcoin::accept_chain_configuration_contract(chain, parameters);
}
