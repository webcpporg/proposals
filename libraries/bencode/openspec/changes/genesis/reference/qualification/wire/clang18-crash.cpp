// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Reduced from webcpp::wire::detail::input_state: an empty member marked
// [[no_unique_address]] inside a member that is value-initialized.
// Ubuntu clang 18.1.3 on arm64 crashes at -O0 (also with -fno-global-isel):
//   clang++-18 -std=c++23 -O0 -c clang18-crash.cpp
// It compiles at -O1, without the attribute, and with GCC 14 and Apple Clang 21.
#include <variant>

struct leaf {
    [[no_unique_address]] std::monostate decimal{};
    bool started{};
};

struct pair_state {
    leaf a{};
    leaf b{};
};

int main() {
    pair_state s{};
    return s.a.started;
}
