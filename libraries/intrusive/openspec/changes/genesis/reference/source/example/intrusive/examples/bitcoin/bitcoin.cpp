// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Bitcoin Core's ordered double-SHA-256 rule on the five raw little-endian
// synthetic txids from the protocol fixture. The anchor is supplied independently.
// tag::bitcoin-source[]
#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/algorithm/sequence.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include "fixture.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <span>

namespace wi = webcpp::intrusive;
namespace btc = example::bitcoin;

namespace {
struct transaction {
    btc::commitment txid;
};

int run_example() {
    // tag::bitcoin-root[]
    std::array<transaction, 5> block{};
    for (std::size_t i = 0; i < block.size(); ++i) {
        block[i].txid.hash_value[0] = static_cast<std::uint8_t>(i + 1);
    }
    std::array<std::optional<btc::commitment>, wi::required_levels(block.size())> slots{};
    wi::frontier<btc::commitment> peaks(slots);
    auto root =
        wi::compute_root(block, peaks, btc::parent, btc::duplicate, btc::empty, &transaction::txid);
    if (!root || root->hash_value != btc::anchor() || root->mutated) {
        return 1;
    }
    // end::bitcoin-root[]
    std::printf("Raw root ");
    for (auto const byte : root->hash_value) {
        std::printf("%02x", static_cast<unsigned>(byte));
    }
    std::printf("\n%zu leaves, %zu peaks, %zu slots\n", peaks.leaf_count(), peaks.size(),
                peaks.capacity());
    // tag::bitcoin-path[]
    std::array<btc::digest, 5> ids{};
    std::ranges::transform(block, ids.begin(), [](auto const& tx) { return tx.txid.hash_value; });
    std::array<btc::digest, wi::inclusion_size(ids.size())> proof{};
    auto used = wi::make_inclusion_proof(4, ids.size(), btc::level_reader{ids}, std::span(proof));
    if (!used || *used != proof.size()) {
        return 1;
    }
    auto verified =
        wi::verify_inclusion(btc::anchor(), ids[4], 4, ids.size(), proof, btc::hash_pair);
    if (!verified || !*verified) {
        return 1;
    }
    // end::bitcoin-path[]
    std::printf("Last transaction verified with %zu siblings\n", *used);

    // tag::bitcoin-errors[]
    std::array<std::optional<btc::commitment>, slots.size() - 1> short_slots{};
    wi::frontier<btc::commitment> limited(short_slots);
    auto const short_result = wi::append_range(limited, block, btc::parent, &transaction::txid);
    if (short_result.error() != wi::error::insufficient_capacity || limited.leaf_count() != 3) {
        return 1;
    }
    auto wrong_root = btc::anchor();
    wrong_root[0] ^= 1u;
    auto mismatch = wi::verify_inclusion(wrong_root, ids[4], 4, ids.size(), proof, btc::hash_pair);
    auto const truncated = wi::verify_inclusion(btc::anchor(), ids[4], 4, ids.size(),
                                                std::span(proof).first(2), btc::hash_pair);
    if (!mismatch || *mismatch || truncated.error() != wi::error::invalid_parameters) {
        return 1;
    }
    // end::bitcoin-errors[]
    std::puts("Short storage retained 3 leaves. Wrong root and short proof rejected.");
    return 0;
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 2;
    }
#else
    return run_example();
#endif
}

// end::bitcoin-source[]
