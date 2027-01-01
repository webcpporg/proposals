// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// This is an untimed rebuild. The measured ELF objects contain no wipe recorder.
#include "frontier_probe.hpp"
#include "support/counting.hpp"
#include "support/wipe_record.hpp"

#include <algorithm>
#include <boost/endian/conversion.hpp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifdef WEBCPP_HASH_HAS_BEARSSL
#include <bearssl_hash.h>

namespace {
std::size_t events{};
bool correct = true;
txid first_pass{};

void event(char kind) {
    constexpr char sequence[] = "iuuoiuo";
    correct &= (kind == sequence[events % 7]);
    ++events;
}
}  // namespace

// Link-time wrappers forward unchanged to the same pinned B2 archive.
extern "C" {
void __real_br_sha256_init(br_sha256_context*);
void __real_br_sha224_update(br_sha224_context*, void const*, std::size_t);
void __real_br_sha256_out(br_sha256_context const*, void*);

void __wrap_br_sha256_init(br_sha256_context* ctx) {
    event('i');
    __real_br_sha256_init(ctx);
}

void __wrap_br_sha224_update(br_sha224_context* ctx, void const* bytes, std::size_t size) {
    correct &= (size == first_pass.size());
    if (events % 7 == 5 && size == first_pass.size()) {
        correct &= (std::memcmp(bytes, first_pass.data(), size) == 0);
    }
    event('u');
    __real_br_sha224_update(ctx, bytes, size);
}

void __wrap_br_sha256_out(br_sha256_context const* ctx, void* bytes) {
    __real_br_sha256_out(ctx, bytes);
    if (events % 7 == 3)
        std::memcpy(first_pass.data(), bytes, first_pass.size());
    event('o');
}
}
#endif

namespace {
struct checkpoint {
    std::size_t leaves;
    std::size_t pairs;
};

bool audit(transaction const* tx, checkpoint target) {
    using namespace webcpp::test;
    layout_info layout{};
    probe_layout(&layout);
    calls recorded{};
    probe_counts(&recorded);
    output result{};
    clear_wipes();
#ifdef WEBCPP_HASH_HAS_BEARSSL
    events = 0;
    correct = true;
    constexpr std::size_t wipes_per_hash = 2;
#else
    constexpr std::size_t wipes_per_hash = 3;
#endif
    auto before = allocations();
    bool ok = probe_reduce(tx, target.leaves, &result);
    auto allocated = allocations() - before;
    probe_counts(&recorded);
    auto hashes = target.pairs * 2;
    if (!ok || result.mutated || allocated || wipes.not_zero ||
        wipes.count != hashes * wipes_per_hash)
        return false;
    for (std::size_t i = 0; i < std::min(wipes.count, wipes.sizes.size()); ++i) {
        auto width = wipes_per_hash == 3 && i % 3 == 1 ? sizeof(txid) : layout.engine;
        if (wipes.sizes[i] != width)
            return false;
    }
    std::size_t observed_hashes = 0;
    std::size_t observed_updates = 0;
#ifdef WEBCPP_HASH_HAS_BEARSSL
    if (!correct || events != target.pairs * 7)
        return false;
    observed_hashes = 2 * (events / 7);
    observed_updates = 3 * (events / 7);
#endif
#ifdef CASE_OBSERVED
    if (recorded.hashes != hashes || recorded.updates != target.pairs * 3 ||
        recorded.bytes != target.pairs * 96)
        return false;
    observed_hashes = recorded.hashes;
    observed_updates = recorded.updates;
#endif
    std::printf("%zu,%zu,%zu,%zu,%zu,%zu,%zu,", target.leaves, target.pairs, observed_hashes,
                observed_updates, wipes.count, wipes.not_zero, allocated);
    for (auto byte : result.hash_value)
        std::printf("%02x", static_cast<unsigned>(byte));
    std::puts("");
    return true;
}
}  // namespace

int main() {
    static_assert(webcpp::test::c_allocations_counted);
    auto const initial = webcpp::test::allocations();
    auto* trial = std::malloc(8);
    if (!trial)
        return 1;
    *static_cast<volatile unsigned char*>(trial) = 42;
    std::free(trial);
    auto const allocated = webcpp::test::allocations();
    if (allocated <= initial)
        return 1;
    std::vector<transaction> data(1000000);
    for (std::size_t i = 0; i < data.size(); ++i)
        boost::endian::store_little_u64(data[i].id.data(), i + 1);
    if (webcpp::test::allocations() <= allocated)
        return 1;
    constexpr checkpoint cases[] = {{1, 0}, {2, 1}, {5, 6}, {65537, 65552}, {1000000, 1000007}};
    for (auto item : cases)
        if (!audit(data.data(), item))
            return 1;
    return boost::report_errors();
}
