// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "cases.hpp"

int main() {
    sample::fixtures([](sample::fixture const& f) {
        std::cout << f.name << ' ' << f.repeats << ' ' << f.input.size() << '\n' << f.input;
    });
    return std::cout.flush() ? 0 : 1;
}
