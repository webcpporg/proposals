// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// DIC-002. Time one redistribution and recycling in a fixed, fully occupied arena.
#include <webcpp/intrusive/bucket_tree.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace wi = webcpp::intrusive;

namespace {
using timer = std::chrono::steady_clock;
constexpr std::size_t repeats = 31;
constexpr std::size_t limit = 64;
constexpr std::size_t keys = limit + 1;
constexpr std::array operations{"insert", "split", "erase", "reuse", "find"};
constexpr std::array counts{1, 1, 33, 33, 65};

void require(bool success) {
    if (!success) {
        std::abort();
    }
}

struct series {
    std::size_t cases{};
    std::array<std::array<long long, repeats>, operations.size()> times{};

    void add(std::size_t op, timer::time_point from, timer::time_point until) {
        auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(until - from).count();
        require(elapsed > 0);
        // Case zero validates this exact operation sequence before recording any data.
        if (cases != 0) {
            times[op][cases - 1] = elapsed;
        }
    }

    void finish(std::string_view group, std::size_t prefix, std::size_t total, std::size_t holes,
                std::size_t reserved) {
        if (++cases != repeats + 1) {
            return;
        }
        for (std::size_t op = 0; op < operations.size(); ++op) {
            auto samples = times[op];
            std::sort(samples.begin(), samples.end());
            auto count = counts[op];
            auto median = static_cast<double>(samples[repeats / 2]) / count;
            auto p95 = static_cast<double>(samples[(95 * repeats + 99) / 100 - 1]) / count;
            std::printf("%.*s,%zu,%s,%zu,%zu,%zu,%d,%.3f,%.3f,", static_cast<int>(group.size()),
                        group.data(), prefix, operations[op], total, holes, reserved, count, median,
                        p95);
            for (std::size_t i = 0; i < repeats; ++i) {
                std::printf("%s%lld", i == 0 ? "" : " ", times[op][i]);
            }
            std::puts("");
        }
    }
};

template <class Order, class Layout = wi::bitmap_layout>
void exercise(std::size_t prefix_size, std::string_view group) {
    static std::array<series, 2> samples;
    auto& trial = samples[prefix_size != 0];
    using arena = wi::bucket_arena<std::size_t, std::uint32_t, Order>;
    using tree =
        wi::basic_burst_trie<std::size_t, limit, wi::storage<arena>, wi::node_layout<Layout>>;
    auto q = tree::requirements(prefix_size + 1 + keys);
    require(q.has_value());
    std::vector<wi::bucket_node<std::uint32_t>> nodes(q->nodes);
    std::vector<wi::bucket_entry<std::size_t>> entries(q->entries), scratch(q->scratch);
    std::vector<std::uint32_t> links(q->links);
    const auto reserved = sizeof(nodes.front()) * nodes.size() +
                          sizeof(links.front()) * links.size() +
                          sizeof(entries.front()) * (entries.size() + scratch.size());

    std::array<std::array<char, 65>, keys> bytes{};
    std::array<std::string_view, keys> labels{};
    std::array<std::size_t, keys> records{};
    tree index(arena{nodes, entries, links, scratch});
    for (std::size_t i = 0; i < keys; ++i) {
        // The permutation is coprime to 65. The common prefix consists of zero bytes.
        bytes[i][prefix_size] = static_cast<char>((i * 17) % keys);
        labels[i] = std::string_view(bytes[i].data(), prefix_size + 1);
        records[i] = i;
        if (i < limit - 1) {
            require(index.insert(labels[i], records[i]).has_value());
        }
    }
    auto verify = [&](bool fragmented) {
        for (std::size_t i = 0; i < keys; ++i) {
            auto expected = fragmented && i % 2 == 0 ? nullptr : &records[i];
            require(index.find(labels[i]) == expected);
        }
    };
    auto insert = [&](std::size_t position, std::size_t operation) {
        const auto start = timer::now();
        auto result = index.insert(labels[position], records[position]);
        trial.add(operation, start, timer::now());
        require(result.has_value());
    };
    insert(limit - 1, 0);
    require(index.size() == limit && index.node_count() == 1);
    insert(limit, 1);
    auto total = index.node_count();
    require(total == q->nodes && index.size() == keys && index.leaf_count() == keys);
    verify(false);

    auto start = timer::now();
    for (std::size_t i = 0; i < keys; i += 2) {
        require(index.erase(labels[i]));
    }
    trial.add(2, start, timer::now());
    auto holes = index.node_count();
    require(holes == total - 33 && index.size() == 32 && index.leaf_count() == 32);
    verify(true);

    start = timer::now();
    for (std::size_t i = 0; i < keys; i += 2) {
        auto pos = keys - 1 - i;
        require(index.insert(labels[pos], records[pos]).has_value());
    }
    trial.add(3, start, timer::now());
    require(index.node_count() == total && index.size() == keys && index.leaf_count() == keys);
    verify(false);
    start = timer::now();
    verify(false);
    trial.add(4, start, timer::now());
    trial.finish(group, prefix_size, total, holes, reserved);
}
}  // namespace

int main() {
    std::puts(
        "method,prefix_bytes,operation,split_nodes,fragmented_nodes,arena_bytes,operations,"
        "median_ns_each,p95_ns_each,batch_ns");
    for (std::size_t round = 0; round <= repeats; ++round) {
        for (std::size_t trial = 0; trial < 8; ++trial) {
            auto order = (trial + round) % 8;
            auto prefix = order >= 4 ? 64u : 0u;
            switch (order % 4) {
                case 0: exercise<wi::linear_bucket>(prefix, "linear"); break;
                case 1: exercise<wi::ordered_bucket>(prefix, "ordered"); break;
                case 2: exercise<wi::hash_bucket>(prefix, "hash"); break;
                case 3: exercise<wi::hash_bucket, wi::dense_byte_layout>(prefix, "direct"); break;
            }
        }
    }
}
