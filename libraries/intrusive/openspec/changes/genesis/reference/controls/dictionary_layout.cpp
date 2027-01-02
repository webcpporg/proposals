// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// DIC-002. Inspect the compiler ABI. No type in this control is serialized.
#include <webcpp/intrusive/bucket_tree.hpp>
#include <webcpp/intrusive/radix.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <type_traits>

namespace {
namespace wi = webcpp::intrusive;

template <class T, std::size_t Payload>
constexpr std::size_t padding() {
    static_assert(std::is_standard_layout_v<T>);
    static_assert(sizeof(T) >= Payload && sizeof(T) % alignof(T) == 0);
    return sizeof(T) - Payload;
}

template <class Field>
constexpr bool aligned(std::size_t offset) {
    return offset % alignof(Field) == 0;
}

template <std::size_t Width, class Index>
void radix() {
    using row = wi::radix_slot<std::size_t, Width, Index>;
    using key = wi::radix_key<Width>;
    static_assert(aligned<decltype(key::bits)>(offsetof(key, bits)));
    static_assert(aligned<key>(offsetof(row, prefix)));
    static_assert(aligned<decltype(row::links)>(offsetof(row, links)));
    static_assert(aligned<decltype(row::record)>(offsetof(row, record)));
    constexpr auto charge = sizeof(key) + sizeof(row::links) + sizeof(row::record);
    std::printf(
        "radix bytes=%zu index=%zu key_size=%zu key_align=%zu data=%zu bits=%zu "
        "key_pad=%zu aos=%zu row_align=%zu prefix=%zu links=%zu record=%zu "
        "row_pad=%zu soa=%zu\n",
        Width, sizeof(Index), sizeof(key), alignof(key), offsetof(key, data), offsetof(key, bits),
        padding<key, Width + sizeof(key::bits)>(), sizeof(row), alignof(row), offsetof(row, prefix),
        offsetof(row, links), offsetof(row, record), padding<row, charge>(), charge);
}

template <class Index>
void layout() {
    using node = wi::bucket_node<Index>;
    static_assert(aligned<decltype(node::symbols)>(offsetof(node, symbols)));
    static_assert(aligned<decltype(node::count)>(offsetof(node, count)));
    static_assert(aligned<Index>(offsetof(node, parent)));
    static_assert(aligned<Index>(offsetof(node, first)));
    static_assert(aligned<decltype(node::symbol)>(offsetof(node, symbol)));
    static_assert(aligned<decltype(node::branch)>(offsetof(node, branch)));
    constexpr auto charge = sizeof(node::symbols) + sizeof(node::count) + 2 * sizeof(Index) +
                            sizeof(node::symbol) + sizeof(node::branch);
    std::printf(
        "bucket index=%zu size=%zu align=%zu symbols=%zu count=%zu parent=%zu "
        "first=%zu symbol=%zu branch=%zu pad=%zu\n",
        sizeof(Index), sizeof(node), alignof(node), offsetof(node, symbols), offsetof(node, count),
        offsetof(node, parent), offsetof(node, first), offsetof(node, symbol),
        offsetof(node, branch), padding<node, charge>());
    radix<17, Index>();
    radix<128, Index>();
}
}  // namespace

int main() {
    using cell = wi::bucket_entry<std::size_t>;
    static_assert(aligned<decltype(cell::key)>(offsetof(cell, key)));
    static_assert(aligned<decltype(cell::value)>(offsetof(cell, value)));
    std::printf("entry size=%zu align=%zu key=%zu value=%zu pad=%zu\n", sizeof(cell), alignof(cell),
                offsetof(cell, key), offsetof(cell, value),
                padding<cell, sizeof(cell::key) + sizeof(cell::value)>());
    layout<std::uint16_t>();
    layout<std::uint32_t>();
    layout<std::uint64_t>();
}
