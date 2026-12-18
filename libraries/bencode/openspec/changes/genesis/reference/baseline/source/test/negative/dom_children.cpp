// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: Child references are read-only to enforce depth limits.
#include <webcpp/bencode/value.hpp>

void bypass_depth_check(webcpp::bencode::array& input) {
    input[0] = webcpp::bencode::value{0};
}
