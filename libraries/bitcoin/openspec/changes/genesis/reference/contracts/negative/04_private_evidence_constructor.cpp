// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

void rejected(const bitcoin::transaction<bitcoin::backends::decoder>& input)
{
    bitcoin::structure_checked_transaction<bitcoin::backends::decoder> forged{input};
    (void)forged;
}
