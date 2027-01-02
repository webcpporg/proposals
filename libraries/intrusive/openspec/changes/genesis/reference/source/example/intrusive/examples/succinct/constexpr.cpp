// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::constexpr-methods[]
#include <webcpp/intrusive/succinct.hpp>

#include <array>
#include <cstdio>
#include <string_view>

constexpr std::array<std::string_view, 4> methods{"POST", "PUT", "GET", "HEAD"};
constexpr auto image = webcpp::intrusive::make_static_trie<methods>();
constexpr auto index_view = image.view();
static_assert(index_view.find("GE") == nullptr);
static_assert(*index_view.find("GET") == 2);

int main() {
    std::printf("GET is record %zu\n", *index_view.find("GET"));
}

// end::constexpr-methods[]
