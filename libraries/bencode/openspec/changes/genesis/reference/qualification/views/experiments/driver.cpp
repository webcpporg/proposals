// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <chrono>
#include <random>
#include "verify_api.hpp"
#ifdef COUNT_HEAP
#include "../../../source/bench/cases.hpp"
#else
#include <valgrind/callgrind.h>
#endif

namespace study {
struct phase {
    std::string_view name;
    fn operation::* run;
};

constexpr phase stages[] = {
    {"build", &operation::build}, {"walk", &operation::walk}, {"total", &operation::total}};

#ifndef COUNT_HEAP
static u64 empty_call(char const* p, size n) {
    asm volatile("" : : "g"(p), "g"(n) : "memory");
    return n;
}

[[gnu::noinline]] static u64 region(fn f, char const* p, size n, int loops) {
    u64 sum = 0;
    CALLGRIND_TOGGLE_COLLECT;
    for (int i = 0; i < loops; ++i)
        sum += f(p, n);
    CALLGRIND_TOGGLE_COLLECT;
    return sum;
}

void instructions(input const& c, phase job, std::string_view op, fn f, u64 expected) {
    check(RUNNING_ON_VALGRIND, "Run with Callgrind --collect-atstart=no");
    auto p = c.wire.data();
    auto n = c.wire.size();
    for (int i = 0; i < 3; ++i)
        check(f(p, n) == expected, op);
    for (int ndx = 0; ndx < 3; ++ndx) {
        auto label = c.name + "-" + std::string(job.name) + "-" + std::string(op) + "-" +
                     std::to_string(ndx);
        auto loops = ndx + 4;
        CALLGRIND_ZERO_STATS;
        auto r = region(f, p, n, loops);
        CALLGRIND_DUMP_STATS_AT(label.c_str());
        check(r == expected * loops, op);
        std::cout << c.name << ',' << job.name << ',' << op << ',' << ndx << ',' << loops << ','
                  << label << '\n';
    }
}
#else
void memory(input const& c, operation const& op, facts stats) {
    auto p = c.wire.data();
    auto n = c.wire.size();
    sample::start_count();
    auto built = op.prepare(p, n);
    auto held = sample::stop_count();
    check(built == n && held.live > 0, "no index storage");
    for (auto job : stages) {
        sample::start_count();
        u64 got = (op.*(job.run))(p, n);
        auto allocated = sample::stop_count();
        check(got == (job.name == "build" ? n : stats.hash) && !allocated.live, "heap imbalance");
        check(job.name != "build" || (held.peak == allocated.peak && held.calls == allocated.calls),
              "build vs prepare");
        std::cout << c.name << ',' << job.name << ',' << op.name << ',' << n << ',' << stats.tokens
                  << ',' << stats.containers << ',' << allocated.peak << ',' << held.live << ','
                  << allocated.calls << ',' << op.handle << '\n';
    }
    op.clear();
}
#endif

int run(int argc, char** argv) {
    if (argc < 3)
        return 2;
    std::vector<operation> ops{make_base(),       make_automatic(), make_hint(),   make_natural(),
                               make_lt_matched(), make_lt_strict(), make_lt_soft()};
    std::string mode = argv[2];
    if (mode == "policy") {
        acceptance(ops);
        return 0;
    }
    auto inputs = cases(argv[1]);
#ifdef COUNT_HEAP
    std::cout << "input,phase,op,bytes,tokens,containers,peak_bytes,retained_bytes,allocations,"
                 "handle_bytes\n";
#else
    auto count = mode == "count";
    std::mt19937 rng(count ? 0 : std::stoul(mode));
    if (count)
        std::cout << "input,phase,op,round,loops,label\n";
    else
        std::cout << "input,phase,op,block,loops,ns\n";
#endif
    for (auto const& c : inputs) {
        auto stats = audit(c, ops);
#ifdef COUNT_HEAP
        for (auto op : ops)
            memory(c, op, stats);
#else
        auto p = c.wire.data();
        auto n = c.wire.size();
        for (auto job : stages) {
            auto expected = job.name == "build" ? n : stats.hash;
            if (job.name == "walk")
                for (auto op : ops)
                    check(op.prepare(p, n) == n, op.name);
            if (count) {
                instructions(c, job, "empty_call", empty_call, n);
                for (auto op : ops)
                    instructions(c, job, op.name, op.*(job.run), expected);
            } else {
                std::array<size, 7> order = {0, 1, 2, 3, 4, 5, 6};
                for (int block = -3; block < 31; ++block) {
                    std::shuffle(order.begin(), order.end(), rng);
                    for (auto i : order) {
                        auto op = ops[i];
                        auto f = op.*(job.run);
                        using clock = std::chrono::steady_clock;
                        auto loops = c.repeats;
                        u64 sum = 0;
                        auto before = clock::now();
                        for (int j = 0; j < loops; ++j)
                            sum += f(p, n);
                        auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                      clock::now() - before)
                                      .count();
                        check(sum == expected * loops, op.name);
                        if (block >= 0)
                            std::cout << c.name << ',' << job.name << ',' << op.name << ',' << block
                                      << ',' << loops << ',' << ns << '\n';
                    }
                }
            }
            if (job.name == "walk")
                for (auto op : ops)
                    op.clear();
        }
#endif
    }
    return 0;
}
}  // namespace study

int main(int argc, char** argv) {
    try {
        return study::run(argc, argv);
    } catch (std::exception const& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
