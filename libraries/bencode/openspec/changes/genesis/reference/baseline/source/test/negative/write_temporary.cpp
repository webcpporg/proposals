// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/serializer.hpp>

// reason: A retained serializer must not borrow a temporary owning value.
int main() {
    webcpp::bencode::serializer writer;
    (void)writer.reset(webcpp::bencode::value{});
}
