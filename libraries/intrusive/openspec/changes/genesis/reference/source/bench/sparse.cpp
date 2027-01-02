// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/mssmt/tree.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string_view>
#include <vector>

namespace {
using namespace webcpp::intrusive::examples::mssmt;

template <class Index>
bool measure(empty_chain const& table, std::size_t n, bool timed) {
    using slot_type = wi::sparse_slot<sum, Index>;
    using model = wi::sparse_tree<sum, wi::sparse_empty<zero_table>, wi::sparse_parent<branch>,
                                  wi::sparse_storage<wi::sparse_aos<sum, Index>>>;
    auto bound = wi::sparse_storage_size<256, Index>(n);
    if (!bound) {
        return false;
    }
    std::vector<slot_type> storage(*bound);
    wi::sparse_aos<sum, Index> arena{storage};
    model candidate{arena, zero_table{&table}, branch{.values = &table, .version_one = false}};
    std::vector<typename model::frame_type> scratch(model::workspace_size);
    auto left = leaf("left", 3);
    auto right = leaf("right", 5);
    if (!left || !right || !candidate.status()) {
        return false;
    }
    std::array<long long, 21> samples{};
    for (std::size_t run = 0; run <= (timed ? samples.size() : 0); ++run) {
        candidate.clear();
        auto const start = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < n; ++i) {
            key const address{static_cast<std::uint8_t>(i), static_cast<std::uint8_t>(i >> 8U)};
            if (!candidate.insert_or_assign(address, (i % 2) != 0 ? *right : *left, scratch)) {
                return false;
            }
        }
        auto const elapsed = std::chrono::steady_clock::now() - start;
        auto root = candidate.root();
        if (!root || root->total != (8 * (n / 2)) + (3 * (n % 2))) {
            return false;
        }
        if (n == 2 &&
            hex(*root) != "0b37c4a105f9d928c87dfbe9f1329b4e7d41746fe956dfdb33cedce26348dd42") {
            return false;
        }
        if (run > 0) {
            samples[run - 1] =
                std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
        }
    }
    if (timed) {
        std::ranges::sort(samples);
        std::printf("%zu,%zu,%zu,%zu,%zu,%zu,%lld,%lld,%lld,%lld,%s\n", sizeof(Index), n,
                    candidate.size(), *bound, sizeof(slot_type),
                    scratch.size() * sizeof(typename model::frame_type), samples[0], samples[10],
                    samples[19], samples[20], hex(*candidate.root()).c_str());
    }
    return true;
}

int run_benchmark(std::span<char*> arguments) {
    bool const timed = arguments.size() == 2 && std::string_view(arguments[1]) == "--measure";
    empty_chain table{};
    if (!fill(table) || !measure<std::uint32_t>(table, 2, false)) {
        return 1;
    }
    if (timed) {
        std::puts(
            "index_bytes,leaves,nodes,slots,slot_bytes,workspace_bytes,min_ns,median_ns,p95_ns,max_"
            "ns,root");
    }
    for (auto const n : {0u, 1u, 2u, 3u, 7u, 8u, 9u, 255u, 256u, 257u, 1000u, 10000u}) {
        if (!timed && n > 9) {
            continue;
        }
        if (n <= 257 && !measure<std::uint16_t>(table, n, timed)) {
            return 1;
        }
        if (!measure<std::uint32_t>(table, n, timed) || !measure<std::size_t>(table, n, timed)) {
            return 1;
        }
    }
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_benchmark(std::span<char*>{argv, static_cast<std::size_t>(argc)});
    } catch (...) {
        return std::fputs("Unexpected exception in sparse benchmark\n", stderr) == EOF ? 3 : 1;
    }
#else
    return run_benchmark(std::span<char*>{argv, static_cast<std::size_t>(argc)});
#endif
}
