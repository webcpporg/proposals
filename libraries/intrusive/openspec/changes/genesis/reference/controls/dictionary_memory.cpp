// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Optional single-threaded native benchmark control. Count ordinary C++ new/new[] only.
// Keep input strings and previous trials outside the allocation accounting window.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <new>

namespace {
struct alignas(std::max_align_t) header {
    std::size_t generation;
    std::size_t size;
};

std::size_t generation, current, peak, allocations, releases;

void* allocate(std::size_t size) {
    if (size > std::numeric_limits<std::size_t>::max() - sizeof(header))
        throw std::bad_alloc();
    auto* block = static_cast<header*>(std::malloc(sizeof(header) + size));
    if (!block)
        throw std::bad_alloc();
    *block = {generation, size};
    current += size;
    peak = (std::max)(current, peak);
    ++allocations;
    return block + 1;
}

void release(void* address) {
    if (address) {
        auto* block = static_cast<header*>(address) - 1;
        if (block->generation == generation) {
            ++releases;
            current -= block->size;
        }
        std::free(block);
    }
}
}  // namespace

void dictionary_reset() {
    ++generation;
    current = peak = allocations = releases = 0;
}

std::array<std::size_t, 4> dictionary_memory() {
    return {current, peak, allocations, releases};
}

void* operator new(std::size_t size) {
    return allocate(size);
}

void* operator new[](std::size_t size) {
    return allocate(size);
}

void operator delete(void* address) noexcept {
    release(address);
}

void operator delete(void* address, std::size_t) noexcept {
    release(address);
}

void operator delete[](void* address) noexcept {
    release(address);
}

void operator delete[](void* address, std::size_t) noexcept {
    release(address);
}
