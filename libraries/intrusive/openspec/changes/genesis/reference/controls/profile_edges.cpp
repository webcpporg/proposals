// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/config.hpp>

#include <webcpp/hash/byte_pieces.hpp>
#include <webcpp/hash/config.hpp>
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/algorithm/forest.hpp>
#include <webcpp/intrusive/algorithm/sequence.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <intrusive/examples/bitcoin/fixture.hpp>
#include <intrusive/examples/bitcoin/frontier.hpp>
#include <intrusive/examples/mssmt/tree.hpp>
#include <intrusive/examples/support/digest.hpp>
#include <intrusive/examples/support/hash_provider.hpp>
#include <intrusive/examples/support/sequence_fixture.hpp>
#include <intrusive/examples/torrent/fixture.hpp>
#include <intrusive/examples/torrent/frontier.hpp>
#include <intrusive/examples/utreexo/forest.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <string_view>

namespace bitcoin_api = webcpp::intrusive::examples::bitcoin;
namespace torrent_api = webcpp::intrusive::examples::torrent;
namespace digest_api = webcpp::intrusive::examples::support;

namespace {
namespace wi = webcpp::intrusive;
namespace btc = example::bitcoin;
namespace bt = example::torrent;
using boost::system::result;
using example::digest;
using webcpp::intrusive::examples::utreexo::hex;

// Print the candidate values only. The oracle runs in a separate process.
void emit(std::string_view tag, digest const& hash) {
    std::cout << tag << ' ' << hex(hash) << '\n';
}

void bitcoin_edges() {
    constexpr std::string_view display =
        "4a5e1e4baab89f3a32518a88c31bc87f618f76673e2cc77ab2127b7afdeda33b";
    auto raw = example::from_hex(display);
    std::ranges::reverse(raw);
    bitcoin_api::bitcoin_frontier::storage_for<7> storage{}, scratch{};
    bitcoin_api::bitcoin_frontier stream(storage), batch(scratch);
    if (!BOOST_TEST(stream.append(raw)))
        return;
    auto singleton = stream.root();
    if (!BOOST_TEST(singleton && singleton->hash_value == raw && !singleton->mutated))
        return;
    auto never = [](std::size_t, std::size_t) -> result<digest> {
        BOOST_ERROR("singleton attempted to read a sibling");
        return wi::error::missing_node;
    };
    BOOST_TEST(wi::make_inclusion_proof(0, 1, never, std::span<digest>{}) == 0u);
    BOOST_TEST(wi::verify_inclusion(singleton->hash_value, raw, 0, 1, {}, btc::hash_pair) == true);
    auto encoded = singleton->hash_value;
    std::ranges::reverse(encoded);
    BOOST_TEST(hex(encoded) == display);

    std::array<digest, 65> ids{};
    for (bool repeat : {false, true}) {
        stream.clear();
        for (std::size_t n = 1; n <= ids.size(); ++n) {
            ids[n - 1][0] = static_cast<std::uint8_t>(repeat && n % 6 == 0 ? n - 1 : n);
            if (!BOOST_TEST(stream.append(ids[n - 1])))
                return;
            auto current = stream.root();
            auto fresh = wi::compute_root(std::span(ids).first(n), batch);
            if (!BOOST_TEST(current && fresh && *current == *fresh))
                return;
            std::cout << "prefix " << hex(current->hash_value) << ' ' << current->mutated << '\n';
        }
    }
    btc::level_reader read{};
    std::ranges::copy(std::span(ids).first(5), read.txids.begin());
    for (std::size_t target = 0; target < 5; ++target) {
        std::array<digest, 3> path{};
        if (!BOOST_TEST(wi::make_inclusion_proof(target, 5, read, std::span(path)) == 3u))
            return;
        for (auto const& sibling : path)
            emit("sibling", sibling);
    }
}

// Observe actual provider inputs without introducing a second hash implementation.
struct trace {
    unsigned leaf_calls{};
    unsigned parent_calls{};
    std::array<digest, 4> children{};
};

struct observed_provider {
    using algorithm_type = webcpp::hash::digests::sha2_256;
    trace& log;

    result<digest> operator()(webcpp::hash::byte_pieces pieces) const {
        if (pieces.size() == 1) {
            ++log.leaf_calls;
        } else {
            if (pieces.size() != 2)
                return wi::error::invalid_parameters;
            std::size_t index = 2 * log.parent_calls++;
            for (auto field : pieces) {
                if (field.size() != digest{}.size())
                    return wi::error::invalid_parameters;
                if (index < log.children.size())
                    std::ranges::copy(field, log.children[index++].begin());
            }
        }
        return digest_api::hash_provider<algorithm_type>{}(pieces);
    }
};

void bittorrent_edges() {
    using model = torrent_api::basic_bittorrent_v2<observed_provider>;
    using frontier = torrent_api::basic_bittorrent_v2_frontier<observed_provider>;
    trace log;
    frontier::storage_for<3> storage{};
    frontier state(storage, model{.crypto = {log}});
    std::array<std::uint8_t, bt::block_size> block{};
    for (std::size_t i = 0; i < block.size(); ++i)
        block[i] = static_cast<std::uint8_t>(i % 251);
    if (!BOOST_TEST(state.append(block)))
        return;
    auto first = state.root();
    BOOST_TEST(first && first == digest_api::sha256({block}));
    BOOST_TEST(log.leaf_calls == 1 && log.parent_calls == 0);
    for (std::size_t i = 0; i < block.size(); ++i)
        block[i] = static_cast<std::uint8_t>((block.size() + i) % 251);
    if (!BOOST_TEST(state.append(block)))
        return;
    std::array<std::uint8_t, 1> last{static_cast<std::uint8_t>(2 * block.size() % 251)};
    if (!BOOST_TEST(state.append(last)))
        return;
    auto root = state.root();
    if (!BOOST_TEST(root && log.leaf_calls == 3 && log.parent_calls == 3))
        return;
    BOOST_TEST(log.children[3] == digest{});
    for (auto const& child : log.children)
        emit("block", child);
    emit("file", *root);
}

void forest_edges() {
    using namespace webcpp::intrusive::examples::utreexo;
    stump state{};
    BOOST_TEST(state.allocated == 0 && state.roots().empty());
    std::array<digest, 6> leaves{};
    std::array<claim, 6> all{};
    for (std::size_t i = 0; i < leaves.size(); ++i) {
        auto value = leaf(static_cast<std::uint8_t>(i));
        if (!BOOST_TEST(value && wi::append_forest(state, *value, parent{})))
            return;
        leaves[i] = *value;
        all[i] = {{0, i}, *value};
    }
    if (!BOOST_TEST(state.roots().size() == 2))
        return;
    for (auto const& peak : state.roots()) {
        if (!BOOST_TEST(peak.has_value()))
            return;
        emit("peak", *peak);
    }
    auto const snapshot = state;
    std::array<cell, 128> scratch{};
    for (auto group : {std::span(all).first(0), std::span(all).first(4), std::span(all).last(2)}) {
        BOOST_TEST(wi::verify_forest_proof(state, {group, {}}, scratch, parent{}) == true);
        BOOST_TEST(state == snapshot);
    }
    std::array targets{all[5], all[1], all[0]};
    auto lookup = [&](wi::forest_position pos) -> result<digest> {
        if (pos == wi::forest_position{0, 4})
            return leaves[4];
        if (pos == wi::forest_position{1, 1})
            return parent{}(leaves[2], leaves[3]);
        return wi::error::missing_node;
    };
    std::array<digest, 2> path{};
    if (!BOOST_TEST(wi::make_forest_proof(state, targets, scratch, path, lookup, parent{}) == 2u))
        return;
    BOOST_TEST(wi::verify_forest_proof(snapshot, {targets, path}, scratch, parent{}) == true);
    for (auto const& node : path)
        emit("auxiliary", node);
}

void sparse_edges() {
    using namespace webcpp::intrusive::examples::mssmt;
    empty_chain table{};
    if (!BOOST_TEST(fill(table)))
        return;
    for (auto const& zero : table)
        BOOST_TEST_EQ(zero.total, 0u);
    constexpr std::array<std::uint8_t, 12> bytes{'l', 'e', 'f', 't', 1, 2, 3, 4, 5, 6, 7, 8};
    auto tagged = leaf("left", 0x0102030405060708ULL);
    BOOST_TEST(tagged && digest_api::sha256({bytes}) == tagged->digest);
    auto left = leaf("left", 3), right = leaf("right", 5);
    if (!BOOST_TEST(left && right))
        return;
    std::array<wi::sparse_slot<sum>, 513> storage{};
    wi::sparse_aos<sum> arena{storage};
    std::array<tree::frame_type, 257> scratch{};
    proof path{};
    wi::lsb_path<256> bits{};
    zero_table empty{&table};
    for (bool version : {false, true, false}) {
        branch combine{&table, version};
        branch other{&table, !version};
        for (auto bit : {0u, 7u, 8u, 255u}) {
            tree model{arena, empty, combine};
            if (!BOOST_TEST(model.status() && model.empty() && model.root() == table.back()))
                return;
            key next{};
            next[bit / 8] = static_cast<std::uint8_t>(1u << (bit % 8));
            if (!BOOST_TEST(model.insert_or_assign(key{}, *left, scratch) &&
                            model.insert_or_assign(next, *right, scratch)))
                return;
            auto full = model.root();
            if (!BOOST_TEST(full && full->total == 8 && model.prove(key{}, path) == true))
                return;
            emit("both", full->digest);
            BOOST_TEST_EQ(model.size(), 513u - bit);
            for (unsigned level = 0; level < path.size(); ++level)
                BOOST_TEST((path[level] != table[level]) == (level == 255u - bit));
            BOOST_TEST(wi::verify_sparse_inclusion<256>(*full, key{}, *left, path, bits, empty,
                                                        combine) == true);
            BOOST_TEST(wi::verify_sparse_inclusion<256>(*full, key{}, *left, path, bits, empty,
                                                        other) == false);
            {
                tree conflicting{arena, empty, other};
                BOOST_TEST(conflicting.status().error() == wi::error::already_linked);
                BOOST_TEST(conflicting.root().error() == wi::error::already_linked);
            }
            BOOST_TEST(model.root() == *full);
            if (!BOOST_TEST(model.erase(next, scratch)))
                return;
            auto survivor = model.root();
            if (!BOOST_TEST(survivor && survivor->total == 3 && model.size() == 257 &&
                            model.leaf_count() == 1))
                return;
            emit("survivor", survivor->digest);
            BOOST_TEST(model.prove(next, path) == false);
            BOOST_TEST(wi::verify_sparse_absence<256>(*survivor, next, path, bits, empty,
                                                      combine) == true);
            BOOST_TEST(model.prove(key{}, path) == true);
            BOOST_TEST(wi::verify_sparse_inclusion<256>(*survivor, key{}, *left, path, bits, empty,
                                                        combine) == true);
        }
    }
}
}  // namespace

int main() {
    bitcoin_edges();
    bittorrent_edges();
    forest_edges();
    sparse_edges();
    return boost::report_errors();
}
