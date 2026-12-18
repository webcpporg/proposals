// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <iostream>
#include <string>
#include "cases.hpp"

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    auto samples = study::cases(argv[1]);
    if (samples.size() != 10)
        return 3;
    for (auto const& sample : samples) {
        auto const* input = sample.wire.data();
        auto const size = sample.wire.size();
        study::trace original, reserved;
        auto a = study::make_automatic().inspect(input, size, original);
        auto b = study::make_hint().inspect(input, size, reserved);
        if (original.empty() || a != b || original != reserved || original.front()[1] != 0 ||
            original.front()[2] != size) {
            std::cerr << "Index comparison failed for " << sample.name << '\n';
            return 4;
        }
        // One line per input. Keep each field so a digest collision cannot hide a mismatch.
        std::string line =
            sample.name + "," + std::to_string(size) + "," + std::to_string(original.size());
        for (auto const& node : original) {
            for (auto field : node) {
                line += ',';
                line += std::to_string(field);
            }
        }
        std::cout << line << '\n';
    }
    return std::cout ? 0 : 5;
}
