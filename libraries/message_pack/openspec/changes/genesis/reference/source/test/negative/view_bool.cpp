// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: an integer value never converts to bool; use as_bool() for booleans.
#include <webcpp/message_pack/views.hpp>

void reject(webcpp::message_pack::views::value_view v) {
    (void)v.as_integer<bool>();
}

int main() {
    return 0;
}
