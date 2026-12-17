// SPDX-License-Identifier: BSL-1.0
#include "type_contracts.hpp"
namespace bitcoin = webcpp::bitcoin::reference;

constexpr auto negative_money = bitcoin::money_constant<-1>();
constexpr auto excessive_money = bitcoin::money_constant<bitcoin::max_money + 1>();
