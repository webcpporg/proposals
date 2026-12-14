// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

void rejected(std::span<const std::byte, 79> input)
{
    bitcoin::accept_header_bytes_contract(input);
}
