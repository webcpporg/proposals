// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/radix_tree.hpp>

#include <array>
#include <cstdio>
#include <span>
#include <string_view>

namespace wi = webcpp::intrusive;
using namespace std::literals;

namespace {
// tag::prefix_search[]
int run_example() {
    using word = std::string_view;
    std::array words{"car"sv, "carro"sv, "carroceria"sv, "carta"sv, "casa"sv, "casamento"sv};
    std::array<wi::radix_slot<word, 16>, 11> node_slots{};
    wi::basic_radix_tree<word, 16> word_index{std::span(node_slots)};
    for (auto& text_value : words) {
        auto path_key = wi::make_radix_key<16>(text_value);
        if (!path_key || !word_index.insert(*path_key, text_value)) {
            return 1;
        }
    }
    auto short_key = wi::make_radix_key<16>("car"sv);
    auto long_key = wi::make_radix_key<16>("carrocerias"sv);
    if (!short_key || !long_key) {
        return 1;
    }
    for (word const text_value : wi::prefix_range(word_index, *short_key)) {
        std::printf("%.*s ", static_cast<int>(text_value.size()), text_value.data());
    }
    std::puts("extend car");
    for (word const text_value : wi::common_prefixes(word_index, *long_key)) {
        std::printf("%.*s ", static_cast<int>(text_value.size()), text_value.data());
    }
    std::puts("match carrocerias");
    return 0;
}

// end::prefix_search[]
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 2;
    }
#else
    return run_example();
#endif
}
