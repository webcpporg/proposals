// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <atomic>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <span>
#include <string_view>
#include <webcpp/intrusive/succinct.hpp>

namespace {
struct totals {
    std::atomic<std::size_t> allocations{};
    std::atomic<std::size_t> releases{};
};

static_assert(std::atomic<std::size_t>::is_always_lock_free);

totals& counters() noexcept {
    static constinit totals counts{};
    return counts;
}
}  // namespace

// The measured types have ordinary alignment. Count C++ scalar and array
// forms in this executable without interposing the target's C runtime.
void* operator new(std::size_t size) {
    auto* block = std::malloc(size == 0 ? 1 : size);
    if (block == nullptr) {
        std::abort();
    }
    ++counters().allocations;
    return block;
}

void operator delete(void* block) noexcept {
    if (block != nullptr) {
        ++counters().releases;
    }
    std::free(block);
}

void operator delete(void* block, [[maybe_unused]] std::size_t size) noexcept {
    ::operator delete(block);
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete[](void* block) noexcept {
    ::operator delete(block);
}

void operator delete[](void* block, [[maybe_unused]] std::size_t size) noexcept {
    ::operator delete(block);
}

namespace {
namespace wi = webcpp::intrusive;

bool exercise() {
    using dictionary = std::array<std::string_view, 6>;
    constexpr dictionary words{"carro", "carroceria", "casa", "car", "carta", "casamento"};
    std::array<std::size_t, 24> scratch{};
    std::array<std::uint64_t, 1> degrees{};
    std::array<std::uint64_t, 1> flags{};
    std::array<std::size_t, 1> ranks{};
    std::array<std::size_t, 1> terminal_rank{};
    std::array<std::size_t, 1> ones{};
    std::array<std::size_t, 1> zeros{};
    std::array<std::uint8_t, 31> labels{};
    std::array<std::uint8_t, 31> tails{};
    std::array<std::size_t, 6> ids{};
    std::array<std::size_t, 7> offsets{};
    std::array<char, 12> output{};
    wi::succinct_storage const storage{
        .topology = degrees,
        .labels = labels,
        .terminals = flags,
        .ids = ids,
        .topology_rank = ranks,
        .terminal_rank = terminal_rank,
        .tail_offsets = offsets,
        .tails = tails,
    };
    using trie = wi::basic_succinct_trie_view<std::string_view>;
    auto built = trie::build(words, words, storage, scratch);
    if (!built) {
        return false;
    }
    auto bound = trie::bind(words, built->tables(), scratch);
    if (!bound || bound->find("car") == nullptr || bound->find("cab") != nullptr ||
        bound->longest_prefix("carros") == nullptr) {
        return false;
    }
    std::size_t count = 0;
    for (auto const word : bound->prefix_range("car")) {
        count += static_cast<std::size_t>(!word.empty());
    }
    for (auto const word : bound->common_prefixes("carrocerias")) {
        count += static_cast<std::size_t>(!word.empty());
    }
    if (count != 7 || !bound->reverse_lookup(1, output) || bound->reverse_lookup(1, {})) {
        return false;
    }
    if (trie::build(words, words, storage, std::span{scratch}.first(23))) {
        return false;
    }
    auto const map = wi::bit_vector_view{degrees, (2 * built->node_count()) - 1};
    return map.indexed(ranks, ones, zeros) && !map.indexed({});
}

void run_tests() {
    auto const before = counters().allocations.load();
    auto const released = counters().releases.load();
    bool const valid = exercise();
    bool const unchanged =
        counters().allocations.load() == before && counters().releases.load() == released;
    BOOST_TEST(valid);
    BOOST_TEST(unchanged);
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        run_tests();
    } catch (...) {
        BOOST_ERROR("unexpected exception while checking dictionary tables");
    }
#else
    run_tests();
#endif
    return boost::report_errors();
}
