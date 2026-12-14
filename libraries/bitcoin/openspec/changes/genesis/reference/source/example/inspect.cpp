// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <iostream>
#include <webcpp/bitcoin.hpp>

int main() {
    using namespace webcpp::bitcoin;
    auto amount = money::constant<5000000000>().subtract(money::constant<1000>());
    if (!amount)
        return 1;
    std::cout << amount->value() << " sat\n";
}
