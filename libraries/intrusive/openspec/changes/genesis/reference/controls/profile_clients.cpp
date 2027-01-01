// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// One test client combines six examples using the explicit example include directory.
#include <webcpp/intrusive/config.hpp>
#include <webcpp/intrusive/error.hpp>

#include <intrusive/examples/bitcoin/frontier.hpp>
#include <intrusive/examples/bitcoin/merkle.hpp>
#include <intrusive/examples/bitcoin/taproot.hpp>
#include <intrusive/examples/ct/consistency.hpp>
#include <intrusive/examples/ct/frontier.hpp>
#include <intrusive/examples/mls/tree.hpp>
#include <intrusive/examples/mssmt/tree.hpp>
#include <intrusive/examples/support/digest.hpp>
#include <intrusive/examples/support/hash_provider.hpp>
#include <intrusive/examples/torrent/frontier.hpp>
#include <intrusive/examples/torrent/merkle.hpp>
#include <intrusive/examples/utreexo/forest.hpp>
#include <intrusive/examples/utreexo/frontier.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <span>

namespace {
namespace wi = webcpp::intrusive;
namespace btc = wi::examples::bitcoin;
namespace bt = wi::examples::torrent;
namespace ct = wi::examples::ct;
namespace mls = wi::examples::mls;
namespace msm = wi::examples::mssmt;
namespace utr = wi::examples::utreexo;
using digest = wi::examples::support::digest_type;
using bytes = std::span<std::uint8_t const>;

#ifdef WEBCPP_HAS_EXCEPTIONS
static_assert(EXPECT_EXCEPTIONS == 1);
#else
static_assert(EXPECT_EXCEPTIONS == 0);
#endif

static_assert(std::same_as<btc::bitcoin_crypto, decltype(bt::bittorrent_v2{}.crypto)>);
static_assert(!std::same_as<btc::bitcoin_crypto, decltype(utr::utreexo{}.crypto)>);

// The runner compares every output byte against independently generated answers.
void emit(char const* label, bytes value) {
    std::printf("%s ", label);
    for (auto byte : value)
        std::printf("%02x", static_cast<unsigned>(byte));
    std::puts("");
}

void scripts(bytes input) {
    constexpr std::array sizes{0u, 252u, 253u, 65535u, 65536u};
    std::array<digest, sizes.size()> leaves{};
    for (std::size_t index = 0; index < sizes.size(); ++index) {
        auto script = input.first(sizes[index]);
        auto hash = btc::tapleaf_hash(0xc0, script);
        if (!BOOST_TEST(hash))
            return;
        leaves[index] = *hash;
        emit("TapLeaf", *hash);
        BOOST_TEST(btc::tapleaf_hash(0xc1, script).error() == wi::error::invalid_parameters);
    }
    auto branch = btc::tapbranch_hash(leaves[1], leaves[2]);
    if (!BOOST_TEST(branch))
        return;
    BOOST_TEST(btc::tapbranch_hash(leaves[2], leaves[1]) == *branch);
    emit("TapBranch", *branch);
    // Equal prefixes force the ordering decision to inspect the last byte.
    digest high{}, low{};
    high.back() = 0x80;
    low.back() = 0x7f;
    auto tie = btc::tapbranch_hash(high, low);
    if (!BOOST_TEST(tie))
        return;
    BOOST_TEST(btc::tapbranch_hash(low, high) == *tie);
    emit("TapBranch", *tie);
    digest internal_key{};
    std::ranges::copy(input.first(internal_key.size()), internal_key.begin());
    auto tweak = btc::tweak_hash(internal_key, *branch);
    if (BOOST_TEST(tweak))
        emit("TapTweak", *tweak);

    // Bitcoin transaction commitments retain order and track real duplicates.
    btc::bitcoin_frontier::storage_for<2> slots{};
    btc::bitcoin_frontier tree(slots);
    if (!BOOST_TEST(tree.append(*branch) && tree.append(*branch)))
        return;
    auto root = tree.root();
    if (BOOST_TEST(root && root->mutated))
        emit("Bitcoin", root->hash_value);
}

constexpr auto maximum = std::numeric_limits<std::size_t>::max();

// A reader over a slice of a larger backing store. It rejects gaps, overlapping
// reads and out-of-bounds writes before accessing any input.
struct reader {
    bytes input;
    std::size_t stop_at = maximum;
    std::size_t consumed = 0;
    std::size_t calls = 0;
    bool stopped = false;

    boost::system::result<void> operator()(std::size_t offset, std::span<std::uint8_t> output) {
        ++calls;
        if (!BOOST_TEST(!stopped && offset == consumed && !output.empty() &&
                        output.size() <= input.size() - consumed))
            return wi::error::invalid_state;
        if (offset == stop_at) {
            stopped = true;
            return boost::system::errc::make_error_code(boost::system::errc::io_error);
        }
        std::ranges::copy(input.subspan(offset, output.size()), output.begin());
        consumed += output.size();
        return {};
    }
};

template <class Read>
concept readable = requires(Read& read) { bt::hash_file(1, bt::block_size, 1, {}, read); };
static_assert(readable<reader>);
static_assert(!readable<bool(std::size_t, std::span<std::uint8_t>)>);

void files(bytes input) {
    constexpr auto piece = 2 * bt::block_size;
    digest guard{};
    guard.fill(0xa5);
    std::array<digest, 5> storage{};
    storage.fill(guard);
    auto layer = std::span(storage).subspan<1, 3>();
    reader unused{input};
    auto empty = bt::hash_file(0, piece, 1, {}, unused);
    BOOST_TEST(empty && !empty->root && empty->published == 0);
    BOOST_TEST(bt::hash_file(input.size(), piece, 0, layer, unused).error() ==
               wi::error::invalid_parameters);
    BOOST_TEST(bt::hash_file(input.size(), piece + 1, 1, layer, unused).error() ==
               wi::error::invalid_parameters);
    BOOST_TEST(bt::hash_file(input.size(), piece, 1, layer.first(2), unused).error() ==
               wi::error::insufficient_capacity);
    BOOST_TEST(bt::hash_file(maximum, piece, maximum, layer, unused).error() ==
               wi::error::insufficient_capacity);
    BOOST_TEST(unused.calls == 0 && std::ranges::count(storage, guard) == 5);

    // Inject at the first read, inside a block, after one piece and at the short tail.
    for (std::size_t stop : {0u, 10007u, 32768u, 65536u}) {
        reader read{input, stop};
        auto failed = bt::hash_file(input.size(), piece, 10007, layer, read);
        BOOST_TEST(!failed && failed.error() == boost::system::errc::make_error_code(
                                                    boost::system::errc::io_error));
        BOOST_TEST(read.stopped && read.consumed == stop);
        BOOST_TEST(storage.front() == guard && storage.back() == guard);
        storage.fill(guard);
    }
    for (auto fragment : std::array<std::size_t, 4>{1, 10007, 16385, maximum}) {
        reader read{input};
        auto file = bt::hash_file(input.size(), piece, fragment, layer, read);
        if (!BOOST_TEST(file && file->root && file->published == layer.size()))
            return;
        BOOST_TEST(read.consumed == input.size());
        BOOST_TEST(storage.front() == guard && storage.back() == guard);
        BOOST_TEST(bt::rebuild(layer, 1) == *file->root);
        for (auto const& value : layer)
            emit("Piece", value);
        emit("File", *file->root);
        storage.fill(guard);
    }
    reader read{input};
    auto single = bt::hash_file(input.size(), 4 * piece, 8191, {}, read);
    if (BOOST_TEST(single && single->root && !single->published && read.consumed == input.size()))
        emit("File", *single->root);
}

void other_examples() {
    std::array<mls::bytes, 3> blank{}, cache{};
    auto tree = mls::tree_hash(1, blank, cache);
    if (BOOST_TEST(tree && cache[0] != cache[2]))
        emit("MLS", *tree);
    msm::empty_chain empty{};
    if (BOOST_TEST(msm::fill(empty) && empty.back().total == 0))
        emit("MS-SMT", empty.back().digest);

    auto first = utr::leaf(0);
    auto second = utr::leaf(1);
    if (!BOOST_TEST(first && second))
        return;
    auto pair = utr::parent{}(*first, *second);
    if (BOOST_TEST(pair && utr::utreexo{}.parent(0, *first, *second) == *pair))
        emit("Utreexo", *pair);
    auto log = ct::parent(*first, *second);
    if (BOOST_TEST(log && ct::rfc9162{}.parent(0, *first, *second) == *log))
        emit("CT", *log);
}
}  // namespace

int main() {
    std::array<std::uint8_t, 73 + 65573> buffer{};
    for (std::size_t index = 0; index < buffer.size(); ++index)
        buffer[index] = static_cast<std::uint8_t>(index * 73 + (index >> 8) * 19 + 37);
    auto source = std::span(buffer).subspan(73);
    scripts(source);
    files(source);
    other_examples();
    return boost::report_errors();
}
