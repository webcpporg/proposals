// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Build separately against each include root. Never link two library revisions together.
#ifdef REVIEW_EXTERNAL
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#else
#include <webcpp/intrusive/frontier.hpp>
#endif

#include <intrusive/examples/support/digest.hpp>
#include <intrusive/examples/support/sequence_fixture.hpp>

#include <array>
#include <bit>
#include <boost/endian/conversion.hpp>
#include <boost/system/result.hpp>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <new>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace digest_api = webcpp::intrusive::examples::support;

namespace {
std::size_t allocations{};
}

void* operator new(std::size_t bytes) {
    if (auto* p = std::malloc(bytes == 0 ? 1 : bytes)) {
        ++allocations;
        return p;
    }
    std::abort();
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
    ::operator delete(p);
}

void* operator new[](std::size_t n) {
    return ::operator new(n);
}

void operator delete[](void* p) noexcept {
    ::operator delete(p);
}

void operator delete[](void* p, std::size_t) noexcept {
    ::operator delete(p);
}

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using example::digest;
constexpr std::size_t count = 65537;
constexpr auto levels = wi::required_levels(count);
// SHA-256 row oracle for little-endian ordinals with zero leaves, computed by stream_oracle.py.
constexpr auto anchor =
    example::from_hex("521a03663d4ca3550a4a21168d27354b0a5b822619034d96b45cd0fa53b3553d");
#ifdef REVIEW_EXTERNAL
struct reversed {
    using value_type = digest;
    std::array<digest, levels> memory{};
    std::size_t accepted{};

    std::size_t leaf_count() const noexcept { return accepted; }

    std::size_t leaf_capacity() const noexcept { return (std::size_t{1} << levels) - 1; }

    digest const* peak(std::size_t h) const noexcept {
        return h < levels && ((accepted >> h) & 1u) != 0 ? &memory[levels - 1 - h] : nullptr;
    }

    void publish(std::size_t h, digest const& value) noexcept {
        memory[levels - 1 - h] = value;
        ++accepted;
    }

    void clear() noexcept { accepted = 0; }
};
#endif
}  // namespace

int main() {
    std::vector<digest> inputs(count);
    for (std::size_t n = 0; n < count; ++n)
        boost::endian::store_little_u64(inputs[n].data(), n + 1);
    if (allocations == 0)
        return 1;
    std::array<digest, levels> empty_nodes{};
    for (std::size_t h = 1; h < levels; ++h) {
        auto value = digest_api::sha256({empty_nodes[h - 1], empty_nodes[h - 1]});
        if (!value)
            return 1;
        empty_nodes[h] = *value;
    }
#ifdef REVIEW_EXTERNAL
    reversed peaks;
    auto const storage = sizeof(peaks);
#else
    std::array<std::optional<digest>, levels> slots{};
    wi::frontier<digest> binding(slots);
    auto const storage = sizeof(binding) + sizeof(slots);
#ifdef REVIEW_SELECTED
    // Control for the cost of selecting identical storage at each algorithm entry.
    auto& peaks = wi::frontier_access<wi::frontier<digest>>::access(binding);
#else
    auto& peaks = binding;
#endif
#endif
    std::size_t calls = 0;
    auto const parent = [&](std::size_t, digest const& l, digest const& r) {
        ++calls;
        return digest_api::sha256({l, r});
    };
    auto const pad = [&](std::size_t level, digest const& l) {
        return parent(level, l, empty_nodes[level]);
    };
    auto const empty = []() -> result<digest> { return wi::error::invalid_parameters; };
    // Failure before publication must leave the three original inputs available.
    auto const before_failure = allocations;
    auto const fail = [&](std::size_t h, digest const& l, digest const& r) -> result<digest> {
        if (h == 1)
            return wi::error::conflict;
        return parent(h, l, r);
    };
    auto const bad = wi::append_range(peaks, std::span(inputs).first(4), fail);
    if (bad.error() != wi::error::conflict || peaks.leaf_count() != 3 ||
        before_failure != allocations)
        return 1;
    std::puts("sample,elapsed_ns,cpu_ns,hash_calls,new_calls,state_bytes");
    for (int trial = -1; trial < 21; ++trial) {
        calls = 0;
        auto const before = allocations;
        auto const start_cpu = std::clock();
        auto const begin = std::chrono::steady_clock::now();
        auto const out = wi::compute_root(std::span(inputs), peaks, parent, pad, empty);
        auto const end = std::chrono::steady_clock::now();
        auto const stop_cpu = std::clock();
        auto const cpu_ns =
            static_cast<long long>(stop_cpu - start_cpu) * 1000000000LL / CLOCKS_PER_SEC;
        if (!out || *out != anchor || calls != 65552 || before != allocations || cpu_ns <= 0)
            return 1;
        if (trial >= 0) {
            auto const ns =
                std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count();
            std::printf("%d,%lld,%lld,%zu,%zu,%zu\n", trial, static_cast<long long>(ns), cpu_ns,
                        calls, allocations - before, storage);
        }
    }
}
