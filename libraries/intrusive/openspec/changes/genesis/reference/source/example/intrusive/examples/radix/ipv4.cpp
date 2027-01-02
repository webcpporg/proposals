// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/radix_tree.hpp>

#include <array>
#include <cstdio>
#include <span>

namespace wi = webcpp::intrusive;

// tag::ipv4[]
int main() {
    using key = wi::radix_key<4>;
    std::array routes{0, 8, 17};
    std::array<wi::radix_slot<int, 4>, 5> node_slots{};
    wi::basic_radix_tree<int, 4> route_index{std::span(node_slots)};
    key const default_route{};
    if (!route_index.insert(default_route, routes[0]) ||
        !route_index.insert(key{.data = {10, 0, 0, 0}, .bits = 8}, routes[1]) ||
        !route_index.insert(key{.data = {10, 1, 128, 0}, .bits = 17}, routes[2])) {
        return 1;
    }
    key const address_key{.data = {10, 1, 173, 9}, .bits = 32};
    auto const* route_ptr = wi::longest_prefix(route_index, address_key);
    if (route_ptr == nullptr) {
        return 1;
    }
    std::printf("route /%d\n", *route_ptr);
}

// end::ipv4[]
