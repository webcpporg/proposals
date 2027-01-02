// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <intrusive/examples/bitcoin/frontier.hpp>
#include <intrusive/examples/ct/frontier.hpp>
#include <intrusive/examples/support/hash_provider.hpp>
#include <intrusive/examples/torrent/frontier.hpp>
#include <intrusive/examples/utreexo/frontier.hpp>

#include <webcpp/hash/byte_pieces.hpp>
#include <webcpp/hash/config.hpp>
#include <webcpp/hash/error.hpp>
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include <webcpp/intrusive/merkle/frontier.hpp>
#include "../example/intrusive/examples/support/sequence_fixture.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/intrusive/options.hpp>
#include <boost/system/result.hpp>
#include "support/checked_main.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>

namespace bitcoin_api = webcpp::intrusive::examples::bitcoin;
namespace torrent_api = webcpp::intrusive::examples::torrent;
namespace ct_api = webcpp::intrusive::examples::ct;
namespace forest_api = webcpp::intrusive::examples::utreexo;
namespace digest_api = webcpp::intrusive::examples::support;

namespace {
namespace wi = webcpp::intrusive;
namespace wh = webcpp::hash;
using example::digest;
using example::from_hex;
using sha256 = wh::digests::sha2_256;
using sha512_256 = wh::digests::sha2_512_256;

template <class Rules, class Ready>
constexpr bool canonical =
    std::same_as<Ready, wi::merkle::frontier<Rules>> &&
    std::same_as<Ready, wi::basic_frontier<typename Rules::value_type, Rules, std::size_t>>;

template <class Crypto>
concept bitcoin_provider = requires { typename bitcoin_api::basic_bitcoin<Crypto>; };

template <class State>
concept single_root = requires(State const& state) { state.root(); };

template <class State>
concept computes_root =
    requires(State& state, std::array<digest, 2>& leaves) { wi::compute_root(leaves, state); };

struct missing_digest {
    using algorithm_type = sha256;
};

struct mutable_pieces_only {
    using algorithm_type = sha256;

    boost::system::result<digest> operator()([[maybe_unused]] wh::byte_pieces& pieces) const {
        return wh::error::backend_failure;
    }
};

struct two_inputs : bitcoin_api::bitcoin_crypto {
    using bitcoin_api::bitcoin_crypto::operator();
    boost::system::result<digest> operator()(std::span<std::uint8_t const>) const = delete;
};

static_assert(!bitcoin_provider<mutable_pieces_only>);
static_assert(bitcoin_provider<two_inputs>);

static_assert(canonical<bitcoin_api::bitcoin, bitcoin_api::bitcoin_frontier>);
static_assert(canonical<torrent_api::bittorrent_v2, torrent_api::bittorrent_v2_frontier>);
static_assert(canonical<forest_api::utreexo, forest_api::utreexo_frontier>);
static_assert(canonical<ct_api::rfc9162, ct_api::rfc9162_frontier>);
template <class State>
concept accepts_preformed =
    requires(State& current, State::value_type value) { current.append(value); };
static_assert(!accepts_preformed<bitcoin_api::bitcoin_frontier>);
static_assert(single_root<bitcoin_api::bitcoin_frontier> &&
              computes_root<bitcoin_api::bitcoin_frontier>);
static_assert(!single_root<forest_api::utreexo_frontier> &&
              !computes_root<forest_api::utreexo_frontier>);
static_assert(bitcoin_provider<bitcoin_api::bitcoin_crypto>);
static_assert(!bitcoin_provider<digest_api::hash_provider<sha512_256>>);
static_assert(!bitcoin_provider<missing_digest> && !bitcoin_provider<int>);
static_assert(std::same_as<bitcoin_api::basic_bitcoin_crypto<wh::backends::hash2>,
                           bitcoin_api::bitcoin_crypto>);
static_assert(
    std::same_as<
        bitcoin_api::basic_bitcoin_frontier<bitcoin_api::bitcoin_crypto,
                                            boost::intrusive::size_type<std::uint16_t>>,
        wi::basic_frontier<bitcoin_api::bitcoin::value_type, bitcoin_api::bitcoin, std::uint16_t>>);
static_assert(
    std::same_as<torrent_api::basic_bittorrent_v2_frontier<digest_api::hash_provider<sha256>>,
                 torrent_api::bittorrent_v2_frontier>);
static_assert(
    std::same_as<forest_api::basic_utreexo_frontier<digest_api::hash_provider<sha512_256>>,
                 forest_api::utreexo_frontier>);
static_assert(std::same_as<ct_api::basic_rfc9162_frontier<digest_api::hash_provider<sha256>>,
                           ct_api::rfc9162_frontier>);

struct transaction {
    digest txid;
};

constexpr std::array<transaction, 5> block{{{{1}}, {{2}}, {{3}}, {{4}}, {{5}}}};
constexpr auto bitcoin_anchor =
    from_hex("2740649f88688e32e5e55053398a26bdb9900d6c4f82f5015f80c0775d20e9e7");

// MRK-001. Synthetic raw transaction IDs, including ambiguous duplicate-last inputs.
void bitcoin() {
    // Overloads for a single span must never affect piece-list calls.
    BOOST_TEST(ct_api::basic_rfc9162<two_inputs>{}.empty_root() == ct_api::rfc9162{}.empty_root());
    bitcoin_api::bitcoin_commitment const empty_tx{};
    auto const pair = bitcoin_api::basic_bitcoin<two_inputs>{}.parent(0, empty_tx, empty_tx);
    BOOST_TEST(pair && pair->mutated);
    bitcoin_api::bitcoin_frontier::storage_for<3> storage{};
    bitcoin_api::bitcoin_frontier state(storage);
    auto empty = state.root();
    BOOST_TEST(empty && !empty->mutated && empty->hash_value == digest{});
    BOOST_TEST(state.append(block[0].txid));
    auto first = state.root();
    BOOST_TEST(first && first->hash_value == block[0].txid && !first->mutated);
    auto root = wi::compute_root(block, state, &transaction::txid);
    BOOST_TEST(root && root->hash_value == bitcoin_anchor && !root->mutated);
    BOOST_TEST(state.size() == 2 && state.leaf_count() == 5);
    if (!BOOST_TEST(std::ranges::equal(state, state.roots()) && state.size() == 2)) {
        return;
    }
    BOOST_TEST(state.back().hash_value == block.back().txid);
    BOOST_TEST(state.append(digest{6}));
    auto six = state.root();
    BOOST_TEST(six && !six->mutated &&
               six->hash_value ==
                   from_hex("e607497d88566bfa8be054c34687757a8de02d8296133614c8d37f1fbf49fcc1"));
    auto const evaluate = [&](auto const& ids, bool mutated) {
        auto result = wi::compute_root(ids, state, [](std::uint8_t id) { return digest{id}; });
        BOOST_TEST(result && result->mutated == mutated);
        return result;
    };
    auto odd = evaluate(std::array{1, 2, 3}, false);
    auto even = evaluate(std::array{1, 2, 3, 3}, true);
    BOOST_TEST(odd && even && odd->hash_value == even->hash_value);
    evaluate(std::array{1, 2, 2, 3}, false);
    evaluate(std::array{1, 2, 1, 2}, true);
}

// MRK-005. Count individual hash invocations, including second passes.
struct observed_provider {
    using algorithm_type = sha256;
    std::size_t& calls;
    std::size_t& fail_at;

    boost::system::result<digest> operator()(wh::byte_pieces pieces) const {
        if (++calls == fail_at) {
            return wh::error::backend_failure;
        }
        return bitcoin_api::bitcoin_crypto{}(pieces);
    }
};

void failures() {
    using model = bitcoin_api::basic_bitcoin<observed_provider>;
    using frontier = bitcoin_api::basic_bitcoin_frontier<observed_provider>;
    std::size_t calls = 0;
    std::size_t fail_at = 0;
    frontier::storage_for<3> storage{};
    frontier state(storage, model{.crypto = {.calls = calls, .fail_at = fail_at}});
    BOOST_TEST(state.assign_range(block, &transaction::txid));
    BOOST_TEST_EQ(calls, 6u);
    auto const saved = storage;
    auto root = state.root();
    BOOST_TEST(root && root->hash_value == bitcoin_anchor);
    BOOST_TEST_EQ(calls, 12u);
    BOOST_TEST(saved == storage);
    for (auto const& peak : state.roots()) {
        BOOST_TEST(!peak.mutated);
    }
    BOOST_TEST_EQ(calls, 12u);
    for (std::size_t round = 1; round <= 6; ++round) {
        fail_at = calls + round;
        BOOST_TEST(state.root().error() == wh::error::backend_failure);
        BOOST_TEST(storage == saved && state.leaf_count() == 5);
    }
    for (std::size_t round = 1; round <= 4; ++round) {
        fail_at = 0;
        BOOST_TEST(state.assign_range(std::span(block).first(3), &transaction::txid));
        auto const before = storage;
        fail_at = calls + round;
        BOOST_TEST(state.append(block[3].txid).error() == wh::error::backend_failure);
        BOOST_TEST(storage == before && state.leaf_count() == 3);
    }
    fail_at = calls + 2;
    BOOST_TEST(wi::compute_root(block, state, &transaction::txid).error() ==
               wh::error::backend_failure);
    BOOST_TEST(state.size() == 1 && state.leaf_count() == 1);
}

// One provider failure can also originate in a virtual subtree or a tagged leaf.
void input_failures() {
    std::size_t calls = 0;
    std::size_t fail_at = 0;
    torrent_api::basic_bittorrent_v2<observed_provider> const torrent{
        .crypto = {.calls = calls, .fail_at = fail_at},
    };
    fail_at = calls + 1;
    BOOST_TEST(torrent.unpaired(1, digest{}).error() == wh::error::backend_failure);
    ct_api::basic_rfc9162<observed_provider> const log{
        .crypto = {.calls = calls, .fail_at = fail_at},
    };
    fail_at = calls + 1;
    BOOST_TEST(log.leaf({}).error() == wh::error::backend_failure);
}

// MRK-002. The short last block is hashed as supplied. Three missing blocks are virtual.
void bittorrent() {
    torrent_api::bittorrent_v2_frontier::storage_for<3> storage{};
    torrent_api::bittorrent_v2_frontier state(storage);
    BOOST_TEST(state.root().error() == wi::error::invalid_parameters);
    std::array<std::uint8_t, 16385> buffer{};
    BOOST_TEST(state.append(std::span<std::uint8_t const>{}).error() ==
               wi::error::invalid_parameters);
    BOOST_TEST(state.append(buffer).error() == wi::error::invalid_parameters);
    BOOST_TEST(state.empty());
    BOOST_TEST(state.traits().unpaired(64, digest{}).error() == wi::error::depth_exceeded);
    // A 32-byte real block must be hashed even though it has the digest's type.
    BOOST_TEST(state.append(digest{}));
    BOOST_TEST(state.root() ==
               from_hex("66687aadf862bd776c8fc18b8e9f8e20089714856ee233b3902a591d0d5f2925"));
    state.clear();
    constexpr std::size_t length = 65537;
    for (std::size_t offset = 0; offset < length; offset += 16384) {
        auto const count = std::min<std::size_t>(length - offset, 16384);
        for (std::size_t i = 0; i < count; ++i) {
            buffer[i] = static_cast<std::uint8_t>((offset + i) % 251);
        }
        BOOST_TEST(state.append(std::span(buffer).first(count)));
    }
    BOOST_TEST(state.root() ==
               from_hex("27e4ccf8e3d554bfce504235da1292c2c8beb24ba5b3e1cd62f41bd692517fbe"));
}

// MRK-003. The one-byte SHA-256 preimages are a fixture convention.
void forest() {
    forest_api::utreexo_frontier::storage_for<4> storage{};
    forest_api::utreexo_frontier state(storage);
    for (std::uint8_t i = 0; i < 8; ++i) {
        auto leaf = digest_api::hash_provider<sha256>{}({std::array{i}});
        if (!BOOST_TEST(leaf && state.append(*leaf))) {
            return;
        }
        if (i == 6) {
            constexpr std::array expected{
                from_hex("df46b17be5f66f0750a4b3efa26d4679db170a72d41eb56c3e4ff75a58c65386"),
                from_hex("9eec588c41d87b16b0ee226cb38da3864f9537632321d8be855a73d5616dcc73"),
                from_hex("67586e98fad27da0b9968bc039a1ef34c939b9b8e523a8bef89d478608c5ecf6"),
            };
            BOOST_TEST(std::ranges::equal(state.roots(), expected));
        }
    }
    BOOST_TEST(state.size() == 1 &&
               state.front() ==
                   from_hex("b151a956139bb821d4effa34ea95c17560e0135d1e4661fc23cedc3af49dac42"));
}

// MRK-004. Python hashlib reference with the largest-power-of-two split of RFC 9162.
void transparency() {
    ct_api::rfc9162_frontier::storage_for<3> storage{};
    ct_api::rfc9162_frontier log(storage);
    BOOST_TEST(log.root() ==
               from_hex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    BOOST_TEST(log.append(std::span<std::uint8_t const>{}));
    BOOST_TEST(log.root() ==
               from_hex("6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d"));
    log.clear();
    BOOST_TEST(log.append(digest{}));
    BOOST_TEST(log.root() ==
               from_hex("7f9c9e31ac8256ca2f258583df262dbc7d6f68f2a03043d5c99a4ae5a7396ce9"));
    log.clear();
    for (std::uint8_t letter = 'a'; letter <= 'g'; ++letter) {
        BOOST_TEST(log.append(std::array{letter}));
        if (letter == 'b') {
            BOOST_TEST(
                log.root() ==
                from_hex("b137985ff484fb600db93107c77b0365c80d78f5b429ded0fd97361d077999eb"));
        }
        if (letter == 'c') {
            BOOST_TEST(
                log.root() ==
                from_hex("36642e73c2540ab121e3a6bf9545b0a24982cd830eb13d3cd19de3ce6c021ec1"));
        }
    }
    BOOST_TEST(log.root() ==
               from_hex("4ae191939f548d9934740b88dea2c5cb89bb8870fc4505cd79dec6bbfaaee9cb"));
}
}  // namespace

namespace {
void run_tests() {
    bitcoin();
    failures();
    input_failures();
    bittorrent();
    forest();
    transparency();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
