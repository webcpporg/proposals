// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A namespace alias cannot be reopened; specializations use qualified names.

#include <webcpp/grammars/bencode.hpp>

namespace webcpp::grammars::bencode {
int reopened = 0;
}

int main() {}
