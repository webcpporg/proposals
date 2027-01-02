// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::static-dictionary[]
#include <webcpp/intrusive/succinct.hpp>

#include <array>
#include <cstddef>
#include <cstdio>
#include <string_view>

namespace wi = webcpp::intrusive;
constexpr std::array<std::string_view, 3> types{"text/html", "text/css", "image/png"};
constexpr auto image = wi::make_static_trie<types, true>();

namespace {
int run_example() {
    auto const index = image.view();
    auto const* id = index.longest_prefix("text/html;charset=UTF-8");
    if (id == nullptr) {
        return 1;
    }
    std::array<char, 32> buffer{};
    auto type = index.reverse_lookup(*id, buffer);
    if (!type) {
        return 1;
    }
    std::printf("record %zu is %.*s\n", *id, static_cast<int>(type->size()), type->data());
    return 0;
}
}  // namespace

// end::static-dictionary[]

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
