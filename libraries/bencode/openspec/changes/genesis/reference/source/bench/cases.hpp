// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_BENCH_CASES_HPP
#define WEBCPP_BENCODE_BENCH_CASES_HPP

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

namespace sample {
struct counts {
    std::size_t calls{}, peak{}, live{};
};

#ifdef COUNT_HEAP
void start_count();
counts stop_count();
#endif

inline void require(bool ok, std::string_view operation) {
    if (!ok) {
        std::cerr << "Benchmark check failed in " << operation << '\n';
        std::exit(2);
    }
}

// The barrier exposes the result and reachable memory, including allocated rows.
template <class T>
void observe(T const& value) {
    asm volatile("" : : "g"(&value) : "memory");
}

struct fixture {
    std::string_view name;
    std::string wire;
    std::size_t iterations;
    bool check_only;

    template <class F>
    void measure(std::string_view operation, F run) const {
        run(true);
        if (check_only)
            return;
#ifdef COUNT_HEAP
        start_count();
        run(false);
        auto allocation = stop_count();
        require(allocation.live == 0, operation);
        std::cout << name << ',' << operation << ',' << wire.size() << ',' << allocation.calls
                  << ',' << allocation.peak << '\n';
#else
        using clock = std::chrono::steady_clock;
        for (int j = 0; j != 4; ++j)
            run(false);
        for (int i = 1; i <= 31; ++i) {
            auto start = clock::now();
            for (std::size_t j = 0; j != iterations; ++j)
                run(false);
            auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(clock::now() - start);
            require(ns.count() > 0, operation);
            std::cout << name << ',' << operation << ',' << wire.size() << ',' << i << ','
                      << iterations << ',' << ns.count() << '\n';
        }
#endif
    }
};
}  // namespace sample
#endif
