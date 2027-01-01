// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Build one client per shared object. Only the separate timing harness is exported.
#include "frontier_probe.hpp"
#include <intrusive/examples/bitcoin/frontier.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/incremental_tree.hpp>
#include <webcpp/intrusive/trees/options.hpp>

#include <boost/hash2/sha2.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/system/result.hpp>
#include <webcpp/hash/digest.hpp>
#include <webcpp/secure/erase_secret.hpp>

#include <algorithm>
#include <bit>
#include <concepts>
#include <cstring>
#include <optional>
#include <ranges>
#include <span>
#include <utility>

namespace bitcoin_api = webcpp::intrusive::examples::bitcoin;

namespace {
namespace wh = webcpp::hash;
using boost::system::result;
using algorithm = wh::digests::sha2_256;
using engine = boost::hash2::sha2_256;
static_assert(std::same_as<wh::default_backend<algorithm>, wh::backends::hash2>);
constexpr std::size_t levels = 20;
using batch = std::span<transaction const>;
calls counter{};

namespace wi = webcpp::intrusive;
using node = bitcoin_api::bitcoin::value_type;
using canonical = wi::basic_frontier<node, bitcoin_api::bitcoin, std::size_t>;
using configured = wi::frontier<node, boost::intrusive::size_type<std::size_t>,
                                wi::frontier_traits<bitcoin_api::bitcoin>>;
using incremental = wi::basic_incremental_tree<node, wi::reduction<bitcoin_api::bitcoin>>;
static_assert(std::same_as<canonical, incremental>);
static_assert(std::same_as<canonical, configured>);
static_assert(std::same_as<canonical, bitcoin_api::bitcoin_frontier>);

struct static_rules {
    using value_type = node;

    static auto parent(std::size_t h, node const& l, node const& r) {
        return bitcoin_api::bitcoin{}.parent(h, l, r);
    }

    static auto unpaired(std::size_t h, node const& l) {
        return bitcoin_api::bitcoin{}.unpaired(h, l);
    }

    static auto empty_root() { return bitcoin_api::bitcoin{}.empty_root(); }

    static auto leaf(txid const& id) { return bitcoin_api::bitcoin{}.leaf(id); }
};

// Counter instrumentation is isolated to the stateful variant.
struct observed {
    using algorithm_type = algorithm;
    calls* record = &counter;

    result<txid> operator()(wh::byte_pieces pieces) const {
        ++record->hashes;
        for (auto piece : pieces) {
            ++record->updates;
            record->bytes += piece.size();
        }
        return bitcoin_api::bitcoin_crypto{}(pieces);
    }
};

// Boost.Hash2 is the native C++ backend. Its fixed SHA-256 primitive cannot fail.
// Retain the factory move and wipe of the initial state, the successful output
// copy, result wipe and final state wipe performed by WebCPP.Hash.
struct direct {
    using algorithm_type = algorithm;

    result<txid> operator()(wh::byte_pieces pieces) const {
        engine initial{};
        engine active(std::move(initial));
        webcpp::secure::erase_secret(std::span(&initial, 1));
        for (auto piece : pieces) {
            active.update(piece.data(), piece.size());
        }
        auto result_bytes = active.result();
        txid out{};
        static_assert(sizeof(result_bytes) == sizeof(out));
        std::memcpy(out.data(), result_bytes.data(), out.size());
        webcpp::secure::erase_secret(std::span(&result_bytes, 1));
        webcpp::secure::erase_secret(std::span(&active, 1));
        return out;
    }
};

#ifdef WEBCPP_HASH_HAS_BEARSSL
// BearSSL's fixed SHA-256 C interface has no fallible step. Keep both wipes,
// a volatile canary read and the same public digest return convention.
struct bear_direct {
    using algorithm_type = algorithm;

    result<txid> operator()(wh::byte_pieces pieces) const {
        br_sha256_context initial{};
        // This Linux-only control uses the extern C symbol declared by the public
        // BearSSL backend header for the pinned f8a2f3d/getentropy archive.
        char const volatile& canary =
            webcpp_hash_bearssl_f8a2f3d_getentropy__add_third_party_bearssl_to_your_link;
        char const link_check = canary;
        static_cast<void>(link_check);
        br_sha256_init(&initial);
        br_sha256_context active(std::move(initial));
        webcpp::secure::erase_secret(std::span(&initial, 1));
        for (auto piece : pieces) {
            br_sha256_update(&active, piece.data(), piece.size());
        }
        txid out{};
        br_sha256_out(&active, out.data());
        webcpp::secure::erase_secret(std::span(&active, 1));
        return out;
    }
};
#endif

#if defined(CASE_CANONICAL)
using tree = canonical;
#elif defined(CASE_OPTIONS)
using tree = configured;
#elif defined(CASE_STATIC)
using tree = wi::basic_frontier<node, static_rules>;
#elif defined(CASE_OBSERVED)
using tree = bitcoin_api::basic_bitcoin_frontier<observed>;
#elif defined(CASE_BEAR)
using tree =
    bitcoin_api::basic_bitcoin_frontier<bitcoin_api::basic_bitcoin_crypto<wh::backends::bearssl>>;
#elif defined(CASE_BEAR_DIRECT)
using tree = bitcoin_api::basic_bitcoin_frontier<bear_direct>;
#elif defined(CASE_DIRECT)
using tree = bitcoin_api::basic_bitcoin_frontier<direct>;
#else
using tree = bitcoin_api::bitcoin_frontier;
#endif

using traits = tree::traits_type;

struct context {
    tree::storage_for<levels> slots{};
    tree peaks{slots};
    static constexpr std::size_t storage_bytes = sizeof(slots);
};

result<node> leaf(txid const& in) {
    return traits{}.leaf(in);
}

result<node> pair(node const& a, node const& b) {
    return traits{}.parent(0, a, b);
}

result<void> fill(tree& target, batch leaves) {
#ifdef CASE_MEMBER
    return target.assign_range(leaves, &transaction::id);
#elif defined(CASE_APPEND)
    target.clear();
    return target.append_range(leaves, &transaction::id);
#else
    return wi::assign_range(target, leaves, &transaction::id);
#endif
}

result<node> finish(tree const& target) {
#if defined(CASE_MEMBER) || defined(CASE_APPEND)
    return target.root();
#else
    return wi::root(target);
#endif
}

result<node> reduce(tree& target, batch leaves) {
#ifdef CASE_MEMBER
    if (auto assigned = target.assign_range(leaves, &transaction::id); !assigned)
        return assigned.error();
    return target.root();
#elif defined(CASE_APPEND)
    if (auto assigned = target.append_range(leaves, &transaction::id); !assigned)
        return assigned.error();
    return target.root();
#else
    return wi::compute_root(leaves, target, &transaction::id);
#endif
}

auto roots(tree const& target) {
    return target.roots();
}

txid const& bytes(node const& in) {
    return in.hash_value;
}

context retained;

bool save(result<node> const& root, output* out) {
    if (!root)
        return false;
    *out = output{bytes(*root), static_cast<std::uint8_t>(root->mutated)};
    return true;
}

template <class Range>
std::uint64_t visit(Range&& row, std::uint64_t seed) {
    for (auto const& peak : row) {
        seed = std::rotl(seed, 7) ^ bytes(peak).front();
    }
    return seed;
}
}  // namespace

bool probe_reduce(transaction const* tx, std::size_t count, output* out) {
    context local;
    return save(reduce(local.peaks, {tx, count}), out);
}

bool probe_fill(transaction const* tx, std::size_t count) {
    return fill(retained.peaks, {tx, count}).has_value();
}

bool probe_finish(output* out) {
    return save(finish(retained.peaks), out);
}

bool probe_leaf(transaction const* tx, output* out) {
    return save(leaf(tx->id), out);
}

bool probe_pair(transaction const* tx, output* out) {
    auto const a = leaf(tx[0].id);
    auto const b = leaf(tx[1].id);
    return a && b && save(pair(*a, *b), out);
}

std::uint64_t probe_walk(std::uint64_t seed) {
    return visit(std::as_const(retained.peaks), seed);
}

std::uint64_t probe_reverse(std::uint64_t seed) {
    return visit(std::as_const(retained.peaks) | std::views::reverse, seed);
}

std::uint64_t probe_roots(std::uint64_t seed) {
    return visit(roots(retained.peaks), seed);
}

void probe_layout(layout_info* info) {
#ifdef WEBCPP_HASH_HAS_BEARSSL
    using provider_state = br_sha256_context;
    using backend = wh::backends::bearssl;
#else
    using provider_state = engine;
    using backend = wh::backends::hash2;
#endif
    using iterator = std::ranges::iterator_t<decltype(roots(retained.peaks))>;
    *info = {sizeof(tree),           context::storage_bytes,
             sizeof(node),           sizeof(std::optional<node>),
             sizeof(iterator),       sizeof(traits),
             sizeof(provider_state), sizeof(wh::hasher<algorithm, backend>)};
}

void probe_counts(calls* info) {
    *info = counter;
    counter = {};
}
