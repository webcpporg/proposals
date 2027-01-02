// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// COV-004. Standalone Linux LP64 experiment. Keep out of ordinary test targets.
#include <webcpp/intrusive/succinct.hpp>

#include <webcpp/intrusive/error.hpp>

#include <cstddef>
#include <cstdio>
#include <limits>
#include <new>
#include <span>
#include <string_view>
#include <vector>

#include <sys/mman.h>

namespace {
namespace wi = webcpp::intrusive;
constexpr auto size_limit = std::numeric_limits<std::size_t>::max();
static_assert(std::numeric_limits<std::size_t>::digits == 64);
constexpr std::size_t key_count = std::size_t{1} << 20u;
constexpr std::size_t key_length = std::size_t{1} << 44u;
constexpr std::size_t prefix_size = 3;
constexpr auto extent = key_length + (prefix_size * (key_count - 1));

bool check_lengths(char* key_data) {
    // A distinct three-byte big-endian prefix orders every window. Only the
    // planning pass is requested, so there is no allocation or copy of suffix
    // data.
    std::vector<std::string_view> keys(key_count);
    for (std::size_t key_index = 0; key_index < key_count; ++key_index) {
        char* const first_byte = key_data + (prefix_size * key_index);
        first_byte[0] = static_cast<char>(key_index >> 16u);
        first_byte[1] = static_cast<char>((key_index >> 8u) & 255u);
        first_byte[2] = static_cast<char>(key_index & 255u);
        keys[key_index] = {first_byte, key_length};
    }
    auto const required_words = wi::succinct_workspace_size(key_count);
    if (!required_words || *required_words != 4 * key_count) {
        return false;
    }
    std::vector<std::size_t> scratch(*required_words + 2);
    auto const work_space = std::span(scratch).subspan(1, *required_words);
    scratch.front() = 17;
    scratch.back() = 29;
    auto const guards_intact = [&] { return scratch.front() == 17 && scratch.back() == 29; };
    auto const over_size = wi::succinct_requirements(keys, work_space, true);
    if (over_size || over_size.error() != wi::error::overflow || !guards_intact()) {
        return false;
    }
    std::puts("COV-004 compact bytes=18446744073709551616 plan=overflow guards=intact");
    keys.back().remove_suffix(1);
    auto const exact_size = wi::succinct_requirements(keys, work_space, true);
    // The first two levels have 16 and 4096 distinct prefixes, then every key is
    // unique.
    if (!exact_size || exact_size->labels != 16 + 4096 + key_count ||
        exact_size->tails != size_limit - (prefix_size * key_count) ||
        exact_size->records != key_count || !guards_intact()) {
        return false;
    }
    std::printf("COV-004 compact bytes=%zu labels=%zu tails=%zu guards=intact\n", size_limit,
                exact_size->labels, exact_size->tails);
    auto const overflow = wi::succinct_requirements(keys, work_space, false);
    if (overflow || overflow.error() != wi::error::overflow || !guards_intact()) {
        return false;
    }
    std::puts("plain total bytes SIZE_MAX, topology overflow, guards=intact");
    keys.resize(key_count / 2);
    // 2^19 windows have 8 one-byte prefixes and 2048 two-byte prefixes.
    constexpr auto maximum_edges = (size_limit / 2) - 1;
    constexpr auto initial_edges = 8 + 2048 + ((key_count / 2) * (key_length - 2));
    constexpr auto delta = maximum_edges - initial_edges;
    constexpr auto window_offset = prefix_size * ((key_count / 2) - 1);
    static_assert(window_offset + key_length + delta + 1 <= extent);
    for (auto const extra : {std::size_t{0}, std::size_t{1}}) {
        keys.back() = {key_data + window_offset, key_length + delta + extra};
        auto const check = wi::succinct_requirements(keys, work_space, false);
        if (!guards_intact()) {
            return false;
        }
        if (extra == 0 &&
            (!check || check->labels != maximum_edges || check->records != key_count / 2)) {
            return false;
        }
        if (extra == 1 && (check || check.error() != wi::error::overflow)) {
            return false;
        }
        std::printf("edges=%zu result=%s guards=intact\n", maximum_edges + extra,
                    check ? "ok" : "overflow");
    }
    return true;
}
}  // namespace

int main() {
    // Reserve address space without touching the full mapping. Report inability
    // to reserve it as a failed prerequisite, never as a successful test.
    void* const mapping = mmap(nullptr, extent, PROT_READ | PROT_WRITE,
                               MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (mapping == MAP_FAILED) {
        std::perror("COV-004 mmap");
        return 1;
    }
    char* const key_data = ::new (mapping) char[extent];
    bool const passed = check_lengths(key_data);
    return munmap(mapping, extent) == 0 && passed ? 0 : 1;
}
