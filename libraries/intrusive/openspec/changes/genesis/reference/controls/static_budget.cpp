// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// SUC-006. The driver writes a single list of string literals per build.
#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <webcpp/intrusive/succinct.hpp>

namespace {
constexpr auto commands = std::to_array<std::string_view>({
#include "commands.inc"
});
constexpr auto dictionary = webcpp::intrusive::make_static_trie<commands>();
constexpr auto snapshot = dictionary.view();
static_assert(*snapshot.find(commands.front()) == 0);
static_assert(*snapshot.find(commands.back()) == commands.size() - 1);
static_assert(snapshot.find("missing") == nullptr);
}  // namespace

int main(int count, char** arguments) {
    auto const inputs = std::span<char const* const>(arguments, static_cast<std::size_t>(count));
    if (inputs.size() != commands.size() + 2) {
        return 1;
    }
    for (std::size_t index = 0; index < commands.size(); ++index) {
        auto const* result = snapshot.find(inputs[index + 1]);
        if (!result || *result != index) {
            return 2;
        }
    }
    return snapshot.find(inputs.back()) ? 3 : 0;
}
