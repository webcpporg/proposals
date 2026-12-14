// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

void rejected(const bitcoin::txid& input)
{
    bitcoin::accept_block_hash_contract(input);
}
