// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::bitcoin-frontier-source[]
#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/bitcoin/frontier.hpp>

#include <webcpp/hash/config.hpp>
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/incremental_tree.hpp>
#include <webcpp/intrusive/trees/options.hpp>

#include <array>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <span>

namespace wi = webcpp::intrusive;
namespace btc = webcpp::intrusive::examples::bitcoin;

namespace {

// tag::bitcoin-frontier-types[]
using frontier_type = btc::bitcoin_frontier;
using provider = btc::basic_bitcoin_crypto<webcpp::hash::backends::hash2>;
static_assert(std::same_as<frontier_type, btc::basic_bitcoin_frontier<provider>>);
static_assert(
    std::same_as<frontier_type, wi::basic_incremental_tree<
                                    btc::commitment, wi::reduction<btc::basic_bitcoin<provider>>>>);

struct transaction {
    std::array<std::uint8_t, 32> txid;
};

// end::bitcoin-frontier-types[]

int run_example() {
    // tag::bitcoin-frontier[]
    // Five synthetic TXIDs in Bitcoin's internal byte order.
    constexpr std::array<transaction, 5> transactions{{{{1}}, {{2}}, {{3}}, {{4}}, {{5}}}};
    frontier_type::storage_for<32> storage{};
    frontier_type frontier(storage);
    if (!frontier.append(transactions.front().txid)) {
        return 1;
    }
    auto const rest = std::span(transactions).subspan(1);
    if (!frontier.append_range(rest, &transaction::txid)) {
        return 1;
    }

    auto root = frontier.root();
    if (!root) {
        return 1;
    }
    if (root->mutated) {
        return 2;
    }
    // end::bitcoin-frontier[]

    // tag::bitcoin-frontier-peaks[]
    std::printf("%zu transactions, %zu occupied slots out of %zu\n", frontier.leaf_count(),
                frontier.size(), frontier.capacity());
    std::printf("First byte of each peak");
    for (auto const& peak : frontier) {
        std::printf(" %02x", static_cast<unsigned>(peak.hash_value.front()));
    }
    std::printf("\nRaw root ");
    for (auto const byte : root->hash_value) {
        std::printf("%02x", static_cast<unsigned>(byte));
    }
    std::puts("");
    // end::bitcoin-frontier-peaks[]

    // tag::bitcoin-frontier-batch[]
    // Reuse the same slots. compute_root first discards the preceding prefix.
    auto batch = wi::compute_root(transactions, frontier, &transaction::txid);
    if (!batch || *batch != *root) {
        return 1;
    }
    // end::bitcoin-frontier-batch[]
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

// end::bitcoin-frontier-source[]
