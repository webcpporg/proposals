// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_BENCH_CASES_HPP
#define WEBCPP_BENCODE_BENCH_CASES_HPP

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace sample {

struct counts {
    std::size_t calls{}, peak{}, live{};
};

#ifdef COUNT_HEAP
void start_count();
counts stop_count();
#endif

inline void require(bool valid) {
    if (!valid) {
        std::cerr << "Unexpected benchmark result\n";
        std::exit(2);
    }
}

template <class T>
inline void observe(T const& obj) {
    // Expose the object and reachable memory to the compiler barrier.
    asm volatile("" : : "g"(&obj) : "memory");
}

struct fixture {
    std::string name, input;
    std::size_t repeats;

    template <class F>
    void measure(std::string_view operation, F&& run) const {
#ifdef COUNT_HEAP
        run();
        start_count();
        run();
        auto c = stop_count();
        require(c.live == 0);
        std::cout << name << ',' << operation << ',' << c.calls << ',' << c.peak << '\n';
#else
        using clock = std::chrono::steady_clock;
        for (std::size_t i = 0; i < 4; ++i)
            run();
        std::array<double, 31> samples{};
        for (auto& ns : samples) {
            auto t = clock::now();
            for (std::size_t i = 0; i < repeats; ++i)
                run();
            ns = std::chrono::duration<double, std::nano>(clock::now() - t).count() / repeats;
        }
        std::sort(samples.begin(), samples.end());
        std::cout << name << ',' << operation << ',' << input.size() << ',' << repeats << ','
                  << samples[15] << ',' << samples[29] << ',' << 1e9 / samples[15] << ','
                  << 1e9 * input.size() / samples[15] << '\n';
#endif
    }
};

template <class F>
void fixtures(F run) {
    run(fixture{"datagram", "d1:ad2:id20:abcdefghij0123456789e1:q4:ping1:t2:aa1:y1:qe", 300});
    std::string payload(262140, ' ');
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<char>(i & 255);
    run(fixture{"metadata",
                "d4:infod6:lengthi2147483648e4:name4:data12:piece lengthi16384e6:pieces262140:" +
                    payload + "ee",
                4});
    run(fixture{"depth48", std::string(48, 'l') + "i1e" + std::string(48, 'e'), 32});
    std::string pairs = "d";
    for (std::size_t i = 1000; i < 1256; ++i)
        pairs += "12:common__" + std::to_string(i) + "i" + std::to_string(i) + "e";
    run(fixture{"keys256", pairs + 'e', 8});
}

}  // namespace sample

#endif
