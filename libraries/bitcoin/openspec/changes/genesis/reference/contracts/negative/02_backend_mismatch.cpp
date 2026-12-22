// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

void rejected(
    const bitcoin::block<bitcoin::backends::decoder>& block,
    const bitcoin::chain_parameters<
        bitcoin::backends::alternate_decoder,
        bitcoin::networks::mainnet>& parameters)
{
    bitcoin::accept_block_context_contract(block, parameters);
}
