// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

struct unknown_backend {};

constexpr bool rejected()
{
    bitcoin::diagnose_backend<unknown_backend>();
    return true;
}

static_assert(rejected());
