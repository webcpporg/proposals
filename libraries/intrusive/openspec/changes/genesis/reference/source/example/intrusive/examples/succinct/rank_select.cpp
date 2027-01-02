// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::rank-select[]
#include <webcpp/intrusive/bit_vector.hpp>

#include <array>
#include <cstdint>
#include <cstdio>

int main() {
    constexpr std::array<std::uint64_t, 1> words{0b101101};
    webcpp::intrusive::bit_vector_view const mask{words, 6};
    if (!mask.valid()) {
        return 1;
    }
    std::printf("%zu before bit 4, third set bit at %zu\n", mask.rank1(4), mask.select1(2));
}

// end::rank-select[]
