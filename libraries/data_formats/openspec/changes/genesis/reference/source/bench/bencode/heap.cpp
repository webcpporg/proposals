// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <new>
#include "cases.hpp"

// Single-threaded measurement executable only. Keep instrumentation out of timing.
namespace {
struct record {
    void* raw;
    std::size_t size;
    std::size_t generation;
};

sample::counts stats;
bool tracking{};
std::size_t generation{};

void* allocate(std::size_t size, std::size_t alignment) {
    alignment = (std::max)(alignment, alignof(record));
    auto const extra = alignment + sizeof(record);
    if (size > (std::numeric_limits<std::size_t>::max)() - extra)
        std::abort();
    auto* raw = std::malloc(size + extra);
    if (!raw)
        std::abort();
    auto addr = reinterpret_cast<std::uintptr_t>(raw) + sizeof(record);
    auto* p = reinterpret_cast<void*>((addr + alignment - 1) & ~(alignment - 1));
    ::new (static_cast<unsigned char*>(p) - sizeof(record))
        record{raw, size, tracking ? generation : 0};
    if (tracking) {
        ++stats.calls;
        stats.live += size;
        stats.peak = (std::max)(stats.live, stats.peak);
    }
    return p;
}

void release(void* p) noexcept {
    if (!p)
        return;
    auto* header = reinterpret_cast<record*>(static_cast<unsigned char*>(p) - sizeof(record));
    if (tracking && header->generation == generation) {
        if (stats.live < header->size)
            std::abort();
        stats.live -= header->size;
    }
    std::free(header->raw);
}
}  // namespace

void sample::start_count() {
    ++generation;
    stats = {};
    tracking = true;
}

void sample::retain_count() {
    if (tracking) {
        stats.retained = stats.live;
        stats.captured = true;
    }
}

sample::counts sample::stop_count() {
    tracking = false;
    return stats;
}

void* operator new(std::size_t n) {
    return allocate(n, alignof(std::max_align_t));
}

void* operator new[](std::size_t n) {
    return ::operator new(n);
}

void* operator new(std::size_t n, std::align_val_t a) {
    return allocate(n, std::size_t(a));
}

void* operator new[](std::size_t n, std::align_val_t a) {
    return ::operator new(n, a);
}

void operator delete(void* p) noexcept {
    release(p);
}

void operator delete[](void* p) noexcept {
    release(p);
}

void operator delete(void* p, std::size_t) noexcept {
    release(p);
}

void operator delete[](void* p, std::size_t) noexcept {
    release(p);
}

void operator delete(void* p, std::align_val_t) noexcept {
    release(p);
}

void operator delete[](void* p, std::align_val_t) noexcept {
    release(p);
}

void operator delete(void* p, std::size_t, std::align_val_t) noexcept {
    release(p);
}

void operator delete[](void* p, std::size_t, std::align_val_t) noexcept {
    release(p);
}
