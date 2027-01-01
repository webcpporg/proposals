// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The runner crosses the shared object boundary only before and after each sample.
// A second translation unit prevents hoisting or eliding repeated calls without LTO.
#include "frontier_probe.hpp"

#include <boost/endian/conversion.hpp>

#include <chrono>
#include <ctime>
#include <vector>

namespace {
using clock_type = std::chrono::steady_clock;
std::vector<transaction> corpus;

struct sample {
    std::uint64_t wall;
    std::uint64_t cpu;
    std::uint64_t checksum;
    calls observed;
    output final;
};
}  // namespace

// Explicit exports belong only to this Linux control.
extern "C" __attribute__((visibility("default"))) transaction const* make_corpus(std::size_t n,
                                                                                 bool repeat_last) {
    corpus.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        boost::endian::store_little_u64(corpus[i].id.data(), i + 1);
    }
    if (repeat_last && n > 1) {
        corpus[n - 1] = corpus[n - 2];
    }
    return corpus.data();
}

extern "C" __attribute__((visibility("default"))) void dimensions(layout_info* info) {
    probe_layout(info);
}

extern "C" __attribute__((visibility("default"))) bool measure(unsigned operation,
                                                               transaction const* input,
                                                               std::size_t n, std::size_t repeat,
                                                               sample* out) {
    using namespace std::chrono;
    *out = {};
    if (repeat == 0 || n > (std::size_t{1} << 20) - 1)
        return false;
    output current{};
    std::uint64_t seed = 1;
    bool good = true;
    probe_counts(&out->observed);
    auto const cpu_begin = std::clock();
    auto const begin = clock_type::now();
    switch (operation) {
        case 0:
            for (std::size_t i = 0; i < repeat; ++i)
                good &= probe_reduce(input, n, &current);
            break;
        case 1:
            for (std::size_t i = 0; i < repeat; ++i)
                good &= probe_fill(input, n);
            break;
        case 2:
            for (std::size_t i = 0; i < repeat; ++i)
                good &= probe_finish(&current);
            break;
        case 3:
            for (std::size_t i = 0; i < repeat; ++i)
                good &= probe_leaf(input, &current);
            break;
        case 4:
            for (std::size_t i = 0; i < repeat; ++i)
                good &= probe_pair(input, &current);
            break;
        case 5:
            for (std::size_t i = 0; i < repeat; ++i)
                seed = probe_walk(seed);
            break;
        case 6:
            for (std::size_t i = 0; i < repeat; ++i)
                seed = probe_reverse(seed);
            break;
        case 7:
            for (std::size_t i = 0; i < repeat; ++i)
                seed = probe_roots(seed);
            break;
        default: return false;
    }
    auto const end = clock_type::now();
    auto const cpu_end = std::clock();
    probe_counts(&out->observed);
    out->wall = duration_cast<nanoseconds>(end - begin).count();
    out->cpu = static_cast<std::uint64_t>(cpu_end - cpu_begin) * 1000000000ULL / CLOCKS_PER_SEC;
    out->checksum = seed;
    // Validate the build-only path outside the timed interval.
    if (operation == 1)
        good &= probe_finish(&current);
    out->final = current;
    return good;
}
