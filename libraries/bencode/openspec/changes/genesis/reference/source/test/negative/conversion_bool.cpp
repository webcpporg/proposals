// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/conversion.hpp>

int main() {
    // reason: A boolean has no native representation.
    (void)webcpp::bencode::value_from(true);
}
