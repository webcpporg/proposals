// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Independent ordered trace for a three-level sparse inclusion proof.
#include <webcpp/hash/digest.hpp>
#include <webcpp/intrusive/config.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/fold.hpp>
#include <webcpp/intrusive/sequence.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>

#include <intrusive/examples/support/digest.hpp>

namespace digest_api = webcpp::intrusive::examples::support;

namespace {
namespace wi = webcpp::intrusive;
namespace wh = webcpp::hash;
using boost::system::result;
using bytes = std::array<std::uint8_t, 32>;
using algorithm = wh::digests::sha2_256;

struct transcript {
    std::array<bytes, 15> nodes{};
    std::array<std::array<bytes, 3>, 8> paths{};
};

template <class Backend>
result<transcript> calculate() {
    static_assert(wh::backend_has_v<Backend, algorithm, void>);
    transcript output;
    std::array<wi::dense_slot<bytes>, 15> table{};
    auto index = wi::dense_tree<bytes>::bind(8, table, wi::layout::heap);
    if (!index)
        return index.error();

    // Include an empty message, the one-block padding boundary and a full block.
    std::array<std::uint8_t, 64> corpus{};
    for (std::size_t i = 0; i < corpus.size(); ++i)
        corpus[i] = static_cast<std::uint8_t>(i);
    constexpr std::array lengths{0u, 1u, 2u, 3u, 55u, 56u, 63u, 64u};
    for (std::size_t i = 0; i < lengths.size(); ++i) {
        auto data = std::span(corpus).first(lengths[i]);
        auto leaf = digest_api::digest<algorithm, 32, Backend>(
            {data.first(data.size() / 2), {}, data.subspan(data.size() / 2)});
        if (!leaf)
            return leaf.error();
        if (auto changed = index->update_leaf(i, *leaf); !changed)
            return changed.error();
    }
    auto pair = [](std::size_t, bytes const& left, bytes const& right) {
        return digest_api::digest<algorithm, 32, Backend>({left, right});
    };
    if (auto built = index->recompute_dirty(pair); !built)
        return built.error();
    for (auto position : index->nodes()) {
        auto value = index->find(position);
        if (!value)
            return wi::error::missing_node;
        output.nodes[position] = *value;
    }
    auto read = [&](std::size_t level, std::size_t ordinal) -> result<bytes> {
        if (level >= 3 || ordinal >= (8u >> level))
            return wi::error::invalid_parameters;
        return output.nodes[((2 * ordinal + 1) << level) - 1];
    };
    for (std::size_t i = 0; i < lengths.size(); ++i) {
        auto written =
            wi::make_inclusion_proof(i, lengths.size(), read, std::span(output.paths[i]));
        if (!written)
            return written.error();
        if (*written != output.paths[i].size())
            return wi::error::invalid_state;
        auto valid = wi::verify_inclusion(output.nodes[7], output.nodes[2 * i], i, lengths.size(),
                                          output.paths[i], pair);
        if (!valid)
            return valid.error();
        if (!*valid)
            return wi::error::conflict;
    }
    return output;
}

// GEN-046. Availability is checked independently of runtime result equality.
void backends() {
    static_assert(!wh::backend_has_v<wh::backends::bearssl, wh::digests::sha3_256, void>);
    std::puts("BearSSL SHA3-256 unavailable by backend_has_v (independent negative control)");
    auto hash2 = calculate<wh::backends::hash2>();
    auto openssl = calculate<wh::backends::openssl>();
    auto bearssl = calculate<wh::backends::bearssl>();
    if (!BOOST_TEST(hash2 && openssl && bearssl))
        return;
    // Independent Python hashlib reduction. See evidence/comparison.log.
    constexpr bytes expected{0x60, 0x9e, 0x06, 0x42, 0xdd, 0x00, 0x14, 0xea, 0xf5, 0x97, 0x79,
                             0xf2, 0xbd, 0x59, 0xfc, 0x21, 0xea, 0x61, 0x18, 0x8c, 0xf7, 0x04,
                             0x20, 0x5d, 0x6f, 0x5e, 0x45, 0x08, 0x0b, 0x20, 0x17, 0x4f};
    BOOST_TEST(hash2->nodes[7] == expected);
    BOOST_TEST(hash2->nodes == openssl->nodes && hash2->nodes == bearssl->nodes);
    BOOST_TEST(hash2->paths == openssl->paths && hash2->paths == bearssl->paths);
    std::puts(
        "SHA-256 Hash2 / OpenSSL / BearSSL, each 8 leaves, 7 parents including root, 8 proofs");
}

// GEN-018. The external format declares exactly two children on each nonterminal.
// A read at ordinal two must report exhaustion. Stop at the first extra child.
void invalid_shape() {
    enum class model { valid, missing, cyclic, excessive };
    for (auto kind : {model::valid, model::missing, model::cyclic, model::excessive}) {
        std::array<wi::fold_frame<unsigned, unsigned>, 2> frames{};
        unsigned reads = 0;
        auto read = [&](unsigned id, std::size_t nth) -> result<std::optional<unsigned>> {
            if (++reads > 5)
                return wi::error::invalid_state;
            if (id)
                return std::nullopt;
            if (nth >= 2) {
                if (kind == model::excessive)
                    return wi::error::overflow;
                return std::nullopt;
            }
            if (kind == model::missing && nth == 1)
                return wi::error::missing_node;
            if (kind == model::cyclic)
                return std::optional{0u};
            return std::optional{static_cast<unsigned>(nth) + 1};
        };
        auto start = [](unsigned id) -> result<unsigned> { return id; };
        auto add = [](unsigned& sum, unsigned next) -> result<void> {
            sum += next;
            return {};
        };
        auto finish = [](unsigned, unsigned sum) -> result<unsigned> { return sum; };
        auto emit = [](unsigned, unsigned) -> result<void> { return {}; };
        auto root = wi::fold_hashes(0u, read, start, add, finish, emit, std::span(frames));
        switch (kind) {
            case model::valid: BOOST_TEST(root && *root == 3 && reads == 5); break;
            case model::missing:
                BOOST_TEST(!root && root.error() == wi::error::missing_node && reads == 3);
                break;
            case model::cyclic:
                BOOST_TEST(!root && root.error() == wi::error::cycle && reads == 1);
                break;
            case model::excessive:
                BOOST_TEST(!root && root.error() == wi::error::overflow && reads == 5);
                break;
        }
        BOOST_TEST(!frames[0] && !frames[1]);
    }
    std::puts("External fold reads: valid 5, missing 3, cycle 1, degree excess 5");
}

// GEN-025. The client allows the final proof to overwrite its own input after the
// last read. The generator itself requires disjoint source and output. Reject
// overlapping staging buffers before calling it, including partial overlap.
void alias_contract() {
    std::array<unsigned, 8> arena{2, 3, 5, 7, 0, 0, 0, 0};
    auto cells = std::span(arena);
    auto leaves = cells.first(4);
    auto destination = leaves.subspan(1, 2);
    auto make = [&](std::span<unsigned> scratch) -> result<void> {
        for (auto& element : scratch)
            for (auto& input : leaves)
                if (&element == &input)
                    return wi::error::conflict;
        auto source = [&](std::size_t level, std::size_t index) -> result<unsigned> {
            if (level == 0 && index < leaves.size())
                return leaves[index];
            if (level == 1 && index < 2)
                return leaves[index * 2] + leaves[index * 2 + 1];
            return wi::error::invalid_parameters;
        };
        auto written = wi::make_inclusion_proof(0, leaves.size(), source, scratch);
        if (!written)
            return written.error();
        if (*written != destination.size())
            return wi::error::invalid_state;
        std::ranges::copy(scratch.first(*written), destination.begin());
        return {};
    };
    auto original = arena;
    BOOST_TEST(make(cells.first(2)).error() == wi::error::conflict);
    BOOST_TEST(make(cells.subspan(3, 2)).error() == wi::error::conflict);
    BOOST_TEST(make(cells.subspan(4, 1)).error() == wi::error::insufficient_capacity);
    BOOST_TEST(arena == original);
    if (!BOOST_TEST(make(cells.subspan(4, 2))))
        return;
    BOOST_TEST((arena == std::array<unsigned, 8>{2, 3, 12, 7, 3, 12, 0, 0}));
    auto sum = [](std::size_t, unsigned a, unsigned b) -> result<unsigned> { return a + b; };
    auto valid = wi::verify_inclusion(17u, leaves.front(), 0, 4, destination, sum);
    BOOST_TEST(valid && *valid);

    // A by-value update also accepts the borrowed value of the slot being replaced.
    std::array<wi::dense_slot<unsigned>, 1> storage{};
    auto one = wi::dense_tree<unsigned>::bind(1, storage);
    if (!BOOST_TEST(one && one->update_leaf(0, 23) && one->root()))
        return;
    BOOST_TEST(one->update_leaf(0, *one->root()));
    BOOST_TEST(one->root() && *one->root() == 23);
    std::puts(
        "Alias controls: same-slot copy, staged overlap, rejected full and partial scratch alias");
}

struct operation {
    char kind;
    std::size_t position;
    unsigned left;
    unsigned right;
    bool operator==(operation const&) const = default;
};

struct trace {
    std::array<operation, 7> events{};
    std::size_t count{};

    void record(operation event) noexcept {
        if (count < events.size())
            events[count] = event;
        ++count;
    }
};

// The mutable parent returns an error if the verifier selects the wrong overload.
struct profile {
    using key_type = unsigned;
    using commitment_type = unsigned;
    static constexpr std::size_t depth = 3;
    trace* log;

    bool bit(unsigned key, std::size_t index) const noexcept {
        log->record({'B', index, key, 0});
        return (key >> index) & 1u;
    }

    result<unsigned> empty_at(std::size_t height) const {
        log->record({'E', height, 0, 0});
        return 0u;
    }

    result<unsigned> parent(std::size_t height, unsigned left, unsigned right) const {
        log->record({'P', height, left, right});
        return 31 * left + right;
    }

    result<unsigned> parent(std::size_t height, unsigned left, unsigned right) {
        log->record({'M', height, left, right});
        return wi::error::invalid_state;
    }

    bool operator()(unsigned key, std::size_t index) const noexcept { return bit(key, index); }

    result<unsigned> operator()(std::size_t height) const { return empty_at(height); }

    result<unsigned> operator()(std::size_t height, unsigned left, unsigned right) const {
        return parent(height, left, right);
    }

    result<unsigned> operator()(std::size_t height, unsigned left, unsigned right) {
        return parent(height, left, right);
    }
};

// TOP-MIG-009. The verifier receives a mutable instance and must select const overloads.
void dispatch() {
    trace current{};
    profile new_rule{&current};
    constexpr std::array siblings{9u, 7u, 5u};
    constexpr unsigned anchor = 5 * 31 + ((9 * 31 + 4) * 31 + 7);
    auto new_ok =
        wi::verify_sparse_inclusion<3>(anchor, 5u, 4u, siblings, new_rule, new_rule, new_rule);
    constexpr std::array<operation, 7> expected{{{'E', 0, 0, 0},
                                                 {'B', 2, 5, 0},
                                                 {'P', 1, 9, 4},
                                                 {'B', 1, 5, 0},
                                                 {'P', 2, 283, 7},
                                                 {'B', 0, 5, 0},
                                                 {'P', 3, 5, 8780}}};
    BOOST_TEST(new_ok && *new_ok);
    BOOST_TEST(current.count == expected.size());
    BOOST_TEST(current.events == expected);
    std::puts("Sparse inclusion: expected trace E0 B2 P1(9,4) B1 P2(283,7) B0 P3(5,8780)");
}
}  // namespace

int main() {
    invalid_shape();
    alias_contract();
    dispatch();
    backends();
    return boost::report_errors();
}
