// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::autocomplete[]
#include <webcpp/intrusive/succinct.hpp>

#include <array>
#include <cstdio>
#include <string_view>

using namespace std::literals;
constexpr std::array words{"carta"sv, "car"sv, "casa"sv, "carro"sv, "casamento"sv, "carroceria"sv};
constexpr auto image = webcpp::intrusive::make_static_trie<words, true>();

int main() {
    auto const dictionary = image.view();
    for (auto const id : dictionary.prefix_range("car")) {
        auto const word = words[id];
        std::printf("%.*s\n", static_cast<int>(word.size()), word.data());
    }
}

// end::autocomplete[]
