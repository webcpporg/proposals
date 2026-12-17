// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: Dictionary iteration must not expose mutable keys.
#include <webcpp/bencode/value.hpp>

void overwrite_key(webcpp::bencode::dictionary& input) {
    input.begin()->first = webcpp::bencode::byte_string{"invalid"};
}
