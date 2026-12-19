// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Deterministic smoke run of the encoder fuzz entry (splitmix64, seed
// 0x0e4c0de2026): random byte strings of every length up to 96, then
// operation sequences that follow the encoder's protocol nine times in ten
// and pick any operation otherwise, so completed documents and refusals at
// every state are both exercised.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const*, std::size_t);

int main() {
    std::uint64_t state = 0x0e4c0de2026ULL;
    auto next = [&] {
        std::uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    };
    std::size_t runs = 0;
    for (int round = 0; round < 400; ++round) {
        for (std::size_t n = 0; n <= 96; ++n) {
            std::vector<std::uint8_t> input(n);
            for (auto& b : input)
                b = static_cast<std::uint8_t>(next());
            LLVMFuzzerTestOneInput(input.data(), input.size());
            ++runs;
        }
    }

    // Protocol-following sequences: the opcodes of fuzz_encoder.cpp.
    enum ctx : std::uint8_t { document, value, array, scope, scope_done };

    for (int round = 0; round < 4000; ++round) {
        std::vector<std::uint8_t> ops{static_cast<std::uint8_t>(next() & 0xfe), 7, 0};
        std::vector<ctx> stack{document};
        auto text = [&] {
            auto const n = next() % 4;
            ops.push_back(static_cast<std::uint8_t>(n));
            for (std::uint64_t i = 0; i < n; ++i)
                ops.push_back(
                    static_cast<std::uint8_t>(next() % 3 == 0 ? next() : 'a' + next() % 26));
        };
        while (!stack.empty() && ops.size() < 200) {
            if (next() % 10 == 0) {
                ops.push_back(static_cast<std::uint8_t>(next() % 24));
                continue;
            }
            auto const top = stack.back();
            auto const r = next() % 8;
            if (top == document) {
                if (r == 0 || stack.size() > 6) {
                    ops.push_back(1);
                    stack.pop_back();
                } else {
                    ops.push_back(4);
                    text();
                    stack.push_back(value);
                }
                continue;
            }
            if (top == scope) {
                ops.push_back(0);
                stack.back() = scope_done;
                stack.push_back(document);
                continue;
            }
            if (top == scope_done) {
                ops.push_back(19);
                stack.pop_back();
                continue;
            }
            if (top == array && r == 0) {
                ops.push_back(3);
                stack.pop_back();
                continue;
            }
            if (top == value)
                stack.pop_back();
            switch (next() % 6) {
                case 0:
                    ops.push_back(0);
                    stack.push_back(document);
                    break;
                case 1:
                    ops.push_back(2);
                    stack.push_back(array);
                    break;
                case 2:
                    ops.push_back(18);
                    text();
                    stack.push_back(scope);
                    break;
                case 3:
                    ops.push_back(9);
                    text();
                    break;
                case 4:
                    ops.push_back(14);
                    text();
                    text();
                    break;
                default:
                    ops.push_back(static_cast<std::uint8_t>(6 + next() % 2));
                    ops.push_back(static_cast<std::uint8_t>(next()));
                    break;
            }
        }
        LLVMFuzzerTestOneInput(ops.data(), ops.size());
        ++runs;
    }
    // Capacity 0x40 (growable), depth 3: { "k": [1, "s"], "w": code with scope {} }.
    std::vector<std::uint8_t> const complete{0x40, 2,       // capacity, depth
                                             0,             // begin_document
                                             4,    1, 'k',  // key "k"
                                             2,             // begin_array
                                             6,    1,       // int32 1
                                             9,    1, 's',  // string "s"
                                             3,             // end_array
                                             5,    1, 'w',  // key "w"
                                             18,   0,       // begin_code_with_scope ""
                                             0,    1,       // scope document
                                             19,            // end_code_with_scope
                                             1};            // end_document
    LLVMFuzzerTestOneInput(complete.data(), complete.size());
    // The same into a 9-byte span: a sink failure, kept afterwards.
    auto small = complete;
    small[0] = 9;
    LLVMFuzzerTestOneInput(small.data(), small.size());
    std::printf("encoder fuzz smoke: %zu inputs\n", runs + 2);
    return 0;
}
