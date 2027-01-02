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

// tag::ipv6[]
int main() {
    using key = wi::radix_key<16>;
    std::array routes{0, 32, 65};
    std::array<wi::radix_slot<int, 16>, 5> node_slots{};
    wi::basic_radix_tree<int, 16> route_index{std::span(node_slots)};
    key const default_route{};
    if (!route_index.insert(default_route, routes[0]) ||
        !route_index.insert(key{.data = {0x20, 1, 0x0d, 0xb8}, .bits = 32}, routes[1]) ||
        !route_index.insert(key{.data = {0x20, 1, 0x0d, 0xb8, 0x44, 0, 0, 0, 128}, .bits = 65},
                            routes[2])) {
        return 1;
    }
    key const address_key{.data = {0x20, 1, 0x0d, 0xb8, 0x44, 0, 0, 0, 191}, .bits = 128};
    auto const* route_ptr = wi::longest_prefix(route_index, address_key);
    if (route_ptr == nullptr) {
        return 1;
    }
    std::printf("route /%d\n", *route_ptr);
}

// end::ipv6[]
