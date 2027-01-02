// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::merkle-profiles-source[]
#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/ct/frontier.hpp>
#include <intrusive/examples/torrent/frontier.hpp>
#include <intrusive/examples/utreexo/frontier.hpp>

#include <intrusive/examples/support/hash_provider.hpp>
#include <webcpp/hash/config.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>

namespace torrent = webcpp::intrusive::examples::torrent;
namespace ct = webcpp::intrusive::examples::ct;
namespace utreexo = webcpp::intrusive::examples::utreexo;

namespace {

void print_digest(std::span<std::uint8_t const> bytes) {
    for (auto const byte : bytes) {
        std::printf("%02x", static_cast<unsigned>(byte));
    }
    std::puts("");
}

int run_example() {
    // tag::merkle-profiles[]
    // tag::bittorrent-frontier[]
    // Two full blocks and one final byte. The fourth leaf is virtual.
    torrent::bittorrent_v2_frontier::storage_for<2> block_slots{};
    torrent::bittorrent_v2_frontier file(block_slots);
    std::array<std::uint8_t, 16384> buffer{};
    for (std::size_t offset = 0; offset < 32769; offset += buffer.size()) {
        auto const count = offset == 32768 ? 1u : buffer.size();
        for (std::size_t i = 0; i < count; ++i) {
            buffer[i] = static_cast<std::uint8_t>((offset + i) % 251);
        }
        if (!file.append(std::span(buffer).first(count))) {
            return 1;
        }
    }
    auto file_root = file.root();
    if (!file_root) {
        return 1;
    }
    std::puts("File root");
    print_digest(*file_root);
    // end::bittorrent-frontier[]

    // tag::log-frontier[]
    // Log records are raw byte strings. The log policy adds the leaf tag.
    ct::rfc9162_frontier::storage_for<2> log_slots{};
    ct::rfc9162_frontier log(log_slots);
    for (std::uint8_t letter = 'a'; letter <= 'c'; ++letter) {
        if (!log.append(std::array{letter})) {
            return 1;
        }
    }
    auto log_root = log.root();
    if (!log_root) {
        return 1;
    }
    std::puts("Log root");
    print_digest(*log_root);
    // end::log-frontier[]

    // tag::utreexo-frontier[]
    // Rustreexo fixtures hash each one-byte input before insertion.
    utreexo::utreexo_frontier::storage_for<2> peak_slots{};
    utreexo::utreexo_frontier forest(peak_slots);
    webcpp::intrusive::examples::support::hash_provider<webcpp::hash::digests::sha2_256> const
        fixture_hash{};
    for (std::uint8_t i = 0; i < 3; ++i) {
        auto leaf = fixture_hash({std::array{i}});
        if (!leaf || !forest.append(*leaf)) {
            return 1;
        }
    }
    std::puts("Forest roots");
    for (auto const& peak : forest.roots()) {
        print_digest(peak);
    }
    // end::utreexo-frontier[]
    // end::merkle-profiles[]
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

// end::merkle-profiles-source[]
