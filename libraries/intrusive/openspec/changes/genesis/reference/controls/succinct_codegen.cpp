// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// BIT-002, SUC-002, SUC-006. One-word controls with runtime words and indices.
#include <webcpp/intrusive/succinct.hpp>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace wi = webcpp::intrusive;
using word = std::uint64_t;
using position = std::size_t;
using bits = wi::bit_vector_view;

extern "C" {
position direct_rank(word, position);
position view_rank(word, position);
position direct_select(word, position);
position view_select(word, position);
position direct_parent(word, position);
position view_parent(word, position);
position static_lookup(char const*, position);
#ifndef WEBCPP_TEST_DRIVER
position direct_rank(word input, position end) {
    if (end > 64)
        return bits::npos;
    if (end != 64)
        input &= (word{1} << end) - 1;
    return static_cast<position>(std::popcount(input));
}

position view_rank(word input, position end) {
    return bits{{&input, 1}, 64}.rank1(end);
}

position direct_select(word input, position ordinal) {
    if (ordinal >= static_cast<position>(std::popcount(input)))
        return bits::npos;
    while (ordinal != 0) {
        input &= input - 1;
        --ordinal;
    }
    return static_cast<position>(std::countr_zero(input));
}

position view_select(word input, position ordinal) {
    return bits{{&input, 1}, 64}.select1(ordinal);
}

position direct_parent(word input, position child) {
    return direct_select(input & (~word{} >> 1), child - 1) - (child - 1);
}

position view_parent(word input, position child) {
    return wi::trees::layout_traits<wi::louds_layout>::parent(bits{{&input, 1}, 63}, child);
}
#endif
}  // extern "C"

#ifndef WEBCPP_TEST_DRIVER
namespace {
constexpr std::array<std::string_view, 4> methods{"POST", "PUT", "GET", "HEAD"};
constexpr auto image = wi::make_static_trie<methods>();
}  // namespace

extern "C" position static_lookup(char const* text, position length) {
    if (auto const* id = image.view().find({text, length}))
        return *id;
    return bits::npos;
}
#else
int main() {
    for (word input : std::array<word, 5>{0, 1, ~word{}, 0x412, 0xbaddeedbaddecafeULL}) {
        for (position i = 0; i <= 65; ++i) {
            if (direct_rank(input, i) != view_rank(input, i) ||
                direct_select(input, i) != view_select(input, i))
                return 1;
        }
    }
    // A star and a single path, both with 32 nodes in 63 logical bits.
    for (word input : std::array<word, 2>{0x7fffffff, 0x1555555555555555ULL}) {
        for (position i = 1; i < 32; ++i)
            if (direct_parent(input, i) != view_parent(input, i))
                return 1;
    }
    return static_lookup("GET", 3) != 2 || static_lookup("GE", 2) != bits::npos;
}
#endif
