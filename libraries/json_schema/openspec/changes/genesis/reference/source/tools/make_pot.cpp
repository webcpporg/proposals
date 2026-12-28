// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Prints the .pot catalogue to the standard output, for i18n/webcpp_json_schema.pot.

#include "pot.hpp"

#include <iostream>

int main() {
    webcpp::tools::write_pot(std::cout);
}
