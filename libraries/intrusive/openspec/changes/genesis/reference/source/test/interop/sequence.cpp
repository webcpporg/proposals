// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstdint>
#include <intrusive/examples/bitcoin/frontier.hpp>
#include <intrusive/examples/ct/frontier.hpp>
#include <intrusive/examples/torrent/frontier.hpp>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <webcpp/intrusive/consistency.hpp>
#include <webcpp/intrusive/frontier.hpp>
#include "../../example/intrusive/examples/bitcoin/fixture.hpp"
#include "../../example/intrusive/examples/torrent/fixture.hpp"

namespace bitcoin_api = webcpp::intrusive::examples::bitcoin;
namespace torrent_api = webcpp::intrusive::examples::torrent;
namespace ct_api = webcpp::intrusive::examples::ct;
namespace digest_api = webcpp::intrusive::examples::support;

namespace {
namespace wi = webcpp::intrusive;
namespace btc = example::bitcoin;
namespace bt = example::torrent;
using example::digest;

bool decode(std::string_view input, std::span<std::uint8_t> output) {
    if (input.size() != 2 * output.size())
        return false;
    for (auto& byte : output) {
        auto end = input.data() + 2;
        auto result = std::from_chars(input.data(), end, byte, 16);
        if (result.ec != std::errc{} || result.ptr != end)
            return false;
        input.remove_prefix(2);
    }
    return true;
}

bool read_digest(digest& value) {
    std::string hex;
    return (std::cin >> hex) && decode(hex, value);
}

auto read_transaction() {
    std::string hex;
    std::cin >> hex;
    std::vector<std::uint8_t> bytes(hex.size() / 2);
    if (bytes.empty() || !decode(hex, bytes))
        return boost::system::result<digest>(wi::error::invalid_parameters);
    auto first = digest_api::sha256({bytes});
    if (!first)
        return first;
    return digest_api::sha256({*first});
}

bool block() {
    std::size_t height = 0, count = 0;
    digest anchor{};
    if (!(std::cin >> height >> count) || !count || !read_digest(anchor))
        return false;
    std::array<std::optional<btc::commitment>, 32> tx_slots{}, witness_slots{};
    wi::frontier<btc::commitment> transactions(tx_slots), witnesses(witness_slots);
    bitcoin_api::bitcoin_frontier::storage_for<32> tx_storage{}, witness_storage{};
    bitcoin_api::bitcoin_frontier txs(tx_storage), wtxs(witness_storage);
    for (std::size_t i = 0; i < count; ++i) {
        auto txid = read_transaction(), wtxid = read_transaction();
        if (!txid || !wtxid)
            return false;
        if (!i)
            *wtxid = {};
        if (!txs.append(*txid) || !wtxs.append(*wtxid) ||
            !wi::append(transactions, btc::commitment{*txid}, btc::parent) ||
            !wi::append(witnesses, btc::commitment{*wtxid}, btc::parent))
            return false;
    }
    auto actual = wi::root(transactions, btc::parent, btc::duplicate, btc::empty);
    auto tx_root = txs.root();
    if (!actual || actual->mutated || actual->hash_value != anchor || !tx_root ||
        tx_root->mutated || tx_root->hash_value != anchor)
        return false;
    if (height != 926485 && height != 1263442) {
        std::string marker;
        return (std::cin >> marker) && marker == "-";
    }
    digest witness{}, reserve{}, expected{};
    if (!read_digest(witness) || !read_digest(reserve) || !read_digest(expected))
        return false;
    auto root = wi::root(witnesses, btc::parent, btc::duplicate, btc::empty);
    auto witness_root = wtxs.root();
    if (!root || root->hash_value != witness || !witness_root ||
        witness_root->hash_value != witness || witness_root->mutated != root->mutated)
        return false;
    auto result = btc::hash_pair(0, root->hash_value, reserve);
    return result && *result == expected && *result != witness;
}

bool file() {
    std::size_t length = 0, piece = 0;
    std::string hash, layer;
    if (!(std::cin >> length >> piece >> hash >> layer))
        return false;
    std::array<digest, 9> pieces{};
    auto actual = bt::hash_file(length, piece, 4095, pieces);
    if (!actual)
        return false;
    digest expected{};
    if (length && (!decode(hash, expected) || actual->root != expected))
        return false;
    if (!length && (hash != "-" || actual->root))
        return false;
    // The file reader continues to check its published layer independently.
    torrent_api::bittorrent_v2_frontier::storage_for<8> slots{};
    torrent_api::bittorrent_v2_frontier blocks(slots);
    std::array<std::uint8_t, bt::block_size> buffer{};
    for (std::size_t offset = 0; offset < length;) {
        auto count = std::min(length - offset, buffer.size());
        for (std::size_t i = 0; i < count; ++i)
            buffer[i] = static_cast<std::uint8_t>((offset + i) % 251);
        if (!blocks.append(std::span(buffer).first(count)))
            return false;
        offset += count;
    }
    auto root = blocks.root();
    if (length ? !(root == expected) : root.error() != wi::error::invalid_parameters)
        return false;
    if (!actual->published)
        return layer == "-";
    if (layer.size() != 64 * actual->published)
        return false;
    for (std::size_t i = 0; i < actual->published; ++i)
        if (!decode(std::string_view(layer).substr(64 * i, 64), expected) || expected != pieces[i])
            return false;
    return true;
}

bool txids() {
    digest anchor{};
    bool expected = false;
    std::string raw;
    if (!read_digest(anchor) || !(std::cin >> expected >> raw) || raw.size() % 64)
        return false;
    std::array<std::optional<btc::commitment>, 16> slots{};
    wi::frontier<btc::commitment> peaks(slots);
    bitcoin_api::bitcoin_frontier::storage_for<16> storage{};
    bitcoin_api::bitcoin_frontier configured(storage);
    for (std::size_t offset = 0; offset < raw.size(); offset += 64) {
        digest value{};
        if (!decode(std::string_view(raw).substr(offset, 64), value))
            return false;
        if (!configured.append(value) || !wi::append(peaks, btc::commitment{value}, btc::parent))
            return false;
    }
    auto computed = wi::root(peaks, btc::parent, btc::duplicate, btc::empty);
    auto actual = configured.root();
    return computed && computed->hash_value == anchor && computed->mutated == expected && actual &&
           actual->hash_value == anchor && actual->mutated == expected;
}

bool metadata() {
    std::string expected;
    std::size_t piece = 0, entries = 0;
    if (!(std::cin >> expected >> piece >> entries) || piece < bt::block_size ||
        !std::has_single_bit(piece))
        return false;
    bool malformed = false, pending = false;
    for (std::size_t i = 0; i < entries; ++i) {
        std::size_t length = 0;
        std::string root, layer;
        if (!(std::cin >> length >> root >> layer))
            return false;
        if (!length) {
            malformed |= root != "-" || layer != "-";
            continue;
        }
        digest anchor{};
        if (!decode(root, anchor))
            return false;
        if (length <= piece) {
            malformed |= layer != "-";
            continue;
        }
        if (layer == "-") {
            pending = true;
            continue;
        }
        auto count = (length - 1) / piece + 1;
        if (layer.size() % 64 || layer.size() / 64 != count) {
            malformed = true;
            continue;
        }
        std::vector<digest> nodes(count);
        for (std::size_t j = 0; j < count; ++j)
            if (!decode(std::string_view(layer).substr(j * 64, 64), nodes[j]))
                return false;
        auto computed = bt::rebuild(nodes, std::bit_width(piece / bt::block_size) - 1);
        if (!computed)
            return false;
        malformed |= *computed != anchor;
    }
    return expected == (malformed ? "invalid" : pending ? "incomplete" : "valid");
}

bool transparency(std::string_view mode) {
    std::size_t first = 0;
    std::size_t old_count = 0, new_count = 0, path_count = 0;
    bool expect = false;
    if (!(std::cin >> first >> old_count >> new_count >> expect >> path_count))
        return false;
    // Upstream uses opaque unequal-length byte strings in structural probes.
    // Equality at equal nonzero sizes must work without invoking SHA-256.
    using bytes = std::vector<std::uint8_t>;
    auto read = [](bytes& value) {
        std::string hex;
        if (!(std::cin >> hex))
            return false;
        if (hex == "-")
            return true;
        value.resize(hex.size() / 2);
        return decode(hex, value);
    };
    bytes old_root, new_root;
    if (!read(old_root) || !read(new_root))
        return false;
    std::vector<bytes> proof(path_count);
    for (auto& node : proof)
        if (!read(node))
            return false;
    // transparency-dev rejects zero-size prefixes, unlike the vacuous generic convention.
    if (mode == "consistency" && !old_count)
        return !expect;
    wi::log_interval interval{first, old_count};
    if (mode.ends_with("inclusion")) {
        if (!wi::log_interval{old_count, new_count}.valid_for(new_count) || first < old_count ||
            first >= new_count)
            return !expect;
        new_count -= old_count;
        first -= old_count;
        interval = {first, first + 1};
        if (old_root.size() != 32)
            return !expect;
    }
    if (!interval.valid_for(new_count))
        return !expect;
    if (interval.first == interval.last) {
        auto empty = digest_api::sha256({});
        if (!empty || !(ct_api::rfc9162{}.empty_root() == *empty))
            return false;
        return (proof.empty() && std::ranges::equal(old_root, *empty)) == expect;
    }
    if ((interval.first || interval.last != new_count) &&
        (old_root.size() != 32 ||
         std::ranges::any_of(proof, [](auto const& node) { return node.size() != 32; })))
        return !expect;
    bool agreed = true;
    auto join = [&](bytes const& left, bytes const& right) -> boost::system::result<bytes> {
        constexpr std::array<std::uint8_t, 1> tag{1};
        auto hash = digest_api::sha256({tag, left, right});
        if (!hash) {
            agreed = false;
            return hash.error();
        }
        digest first_child{}, second_child{};
        if (left.size() != first_child.size() || right.size() != second_child.size()) {
            agreed = false;
            return wi::error::invalid_parameters;
        }
        std::ranges::copy(left, first_child.begin());
        std::ranges::copy(right, second_child.begin());
        agreed = agreed && ct_api::rfc9162{}.parent(0, first_child, second_child) == *hash;
        return bytes(hash->begin(), hash->end());
    };
    auto verified = wi::verify_consistency(old_root, interval, new_root, new_count, proof, join);
    return agreed && (verified && *verified) == expect;
}
}  // namespace

int main() {
    std::string action;
    std::size_t row = 0;
    while (std::cin >> action) {
        ++row;
        if ((action == "block" && block()) || (action == "file" && file()) ||
            (action == "txids" && txids()) || (action == "metadata" && metadata()) ||
            ((action == "consistency" || action == "inclusion" || action == "subtreeconsistency" ||
              action == "subtreeinclusion") &&
             transparency(action)))
            std::cout << "ok " << action << '\n';
        else {
            std::cerr << "Rejected " << action << " row " << row << '\n';
            return 1;
        }
    }
    return row && std::cin.eof() ? 0 : 1;
}
