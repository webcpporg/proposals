// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef FRONTIER_PROBE_HPP
#define FRONTIER_PROBE_HPP

#include <array>
#include <cstddef>
#include <cstdint>

// Private ABI of the native measurement control. No library-owned objects cross this boundary.
using txid = std::array<std::uint8_t, 32>;

struct transaction {
    txid id;
};

struct output {
    txid hash_value;
    std::uint8_t mutated;
};

struct calls {
    std::uint64_t hashes;
    std::uint64_t updates;
    std::uint64_t bytes;
};

struct layout_info {
    std::size_t object;
    std::size_t storage;
    std::size_t value;
    std::size_t slot;
    std::size_t iterator;
    std::size_t traits;
    std::size_t engine;
    std::size_t hasher;
};

extern "C" {
bool probe_reduce(transaction const*, std::size_t, output*);
bool probe_fill(transaction const*, std::size_t);
bool probe_finish(output*);
bool probe_leaf(transaction const*, output*);
bool probe_pair(transaction const*, output*);
std::uint64_t probe_walk(std::uint64_t);
std::uint64_t probe_reverse(std::uint64_t);
std::uint64_t probe_roots(std::uint64_t);
void probe_layout(layout_info*);
void probe_counts(calls*);
}
#endif
