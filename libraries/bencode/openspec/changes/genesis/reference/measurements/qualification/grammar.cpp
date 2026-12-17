// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const*, std::size_t);

namespace {
namespace bc = webcpp::bencode;

// Generate the wire representation independently of the library. Each seed
// names one reproducible stream of trees and one schedule of fragment sizes.
void generate(std::mt19937& rng, std::string& out, unsigned depth) {
    auto tag = rng() % (depth ? 4 : 2);
    if (tag == 0) {
        auto digits = 1 + rng() % 80;
        out += 'i';
        if (rng() % 8 == 0) {
            out += '0';
        } else {
            if (rng() % 2)
                out += '-';
            out += static_cast<char>('1' + rng() % 9);
            for (unsigned i = 1; i < digits; ++i)
                out += static_cast<char>('0' + rng() % 10);
        }
        out += 'e';
    } else if (tag == 1) {
        auto n = rng() % 160;
        out += std::to_string(n) + ":";
        for (unsigned i = 0; i < n; ++i)
            out += static_cast<char>(rng() % 256);
    } else {
        out += tag == 2 ? 'l' : 'd';
        auto children = rng() % 4;
        for (unsigned i = 0; i < children; ++i) {
            if (tag == 3) {
                // Disjoint unsigned intervals keep binary keys in wire order.
                out += "1:";
                out += static_cast<char>(i * 85 + rng() % 85);
            }
            generate(rng, out, depth - 1);
        }
        out += 'e';
    }
}

bool check(std::string_view wire, std::mt19937& rng, std::uint64_t& writes) {
    auto in = bc::as_bytes(wire);
    if (in.size() > 65536 ||
        LLVMFuzzerTestOneInput(reinterpret_cast<std::uint8_t const*>(in.data()), in.size()) != 0)
        return false;
    bc::stream_parser parser;
    while (!in.empty()) {
        auto n = (std::min)(in.size(), std::size_t{1} + rng() % 61);
        if (!parser.write(in.first(n)))
            return false;
        ++writes;
        in = in.subspan(n);
    }
    if (!parser.finish())
        return false;
    auto tree = parser.release();
    if (!tree)
        return false;
    auto encoded = bc::serialize(*tree);
    return encoded && bc::as_text(*encoded) == wire;
}
}  // namespace

int main() {
    constexpr std::array<unsigned, 4> seeds{103, 1109, 9041, 20261217};
    constexpr unsigned count = 500000;
    for (auto seed : seeds) {
        std::mt19937 rng(seed);
        std::uint64_t bytes = 0, writes = 0;
        for (unsigned i = 0; i < count; ++i) {
            std::string sample;
            generate(rng, sample, 5);
            bytes += sample.size();
            if (!check(sample, rng, writes)) {
                std::cerr << "Mismatch for seed " << seed << " at item " << i << '\n';
                return 1;
            }
        }
        std::cout << seed << ',' << count << ',' << bytes << ',' << writes << std::endl;
    }
}
