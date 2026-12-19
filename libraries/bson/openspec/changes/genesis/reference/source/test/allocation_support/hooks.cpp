// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The global allocation functions, replaced for the allocation test: each
// allocation is counted, and storage comes from malloc or aligned_alloc.

#include "hooks.hpp"

#include <cstddef>
#include <cstdlib>
#include <new>

namespace {

/** The allocation count, kept without allocating. */
std::size_t& allocation_count() noexcept {
    static std::size_t value{};
    return value;
}

void* allocate(std::size_t n, std::size_t alignment) {
    ++allocation_count();
    void* p = nullptr;
    if (alignment > alignof(std::max_align_t)) {
        auto const rounded = (n + alignment - 1) / alignment * alignment;
        p = std::aligned_alloc(alignment, (rounded != 0u) ? rounded : alignment);
    } else {
        p = std::malloc((n != 0u) ? n : 1);
    }
    if (p == nullptr) {
        std::abort();
    }
    return p;
}

}  // namespace

void* operator new(std::size_t n) {
    return allocate(n, alignof(std::max_align_t));
}

void* operator new[](std::size_t n) {
    return allocate(n, alignof(std::max_align_t));
}

void* operator new(std::size_t n, std::align_val_t a) {
    return allocate(n, static_cast<std::size_t>(a));
}

void* operator new[](std::size_t n, std::align_val_t a) {
    return allocate(n, static_cast<std::size_t>(a));
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete[](void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete[](void* p, std::size_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete(void* p, std::align_val_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete[](void* p, std::align_val_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t /*unused*/, std::align_val_t /*unused*/) noexcept {
    std::free(p);
}

void operator delete[](void* p, std::size_t /*unused*/, std::align_val_t /*unused*/) noexcept {
    std::free(p);
}

namespace allocation_hooks {

std::size_t count() noexcept {
    return allocation_count();
}

}  // namespace allocation_hooks
