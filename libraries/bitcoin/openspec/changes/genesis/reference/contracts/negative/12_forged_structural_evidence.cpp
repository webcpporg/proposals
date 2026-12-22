// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

struct forged_checked_transaction {
    using backend_type = bitcoin::backends::decoder;
    using state_type = bitcoin::structure_checked_tag;
};

void rejected(const forged_checked_transaction& input)
{
    bitcoin::accept_checked_transaction_contract(input);
}
