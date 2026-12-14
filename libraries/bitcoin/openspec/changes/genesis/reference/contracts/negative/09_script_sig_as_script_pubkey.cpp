// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

void rejected(
    const bitcoin::script_sig<bitcoin::backends::verifier>& script,
    const bitcoin::structure_checked_transaction<bitcoin::backends::verifier>& checked)
{
    bitcoin::accept_script_verification_contract(script, checked);
}
