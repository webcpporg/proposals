// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/parse.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <memory_resource>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    // The array and resource must outlive the allocator-aware document.
    std::array<std::byte, 16384> memory{};
    std::pmr::monotonic_buffer_resource arena(memory.data(), memory.size(),
                                              std::pmr::null_memory_resource());
    std::pmr::polymorphic_allocator<std::byte> allocator{&arena};
    auto const input = bc::as_bytes("d2:id20:abcdefghij01234567894:porti6881ee");
    auto document = bc::parse(input, {}, allocator);
    if (!document || !document->is_dictionary()) {
        return 1;
    }

    auto port = document->if_dictionary()->at("port");
    if (!port || !port->is_integer()) {
        return 1;
    }
    std::cout << "Port " << port->if_integer()->decimal() << '\n';
    return 0;
}

// end::program[]
