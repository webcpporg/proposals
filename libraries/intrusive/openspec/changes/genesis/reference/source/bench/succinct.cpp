// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// BIT-003 and SUC-007. Caller-owned buffers are allocated outside timed sections.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <webcpp/intrusive/succinct.hpp>

namespace {
namespace wi = webcpp::intrusive;
using bits = wi::bit_vector_view;
using trie = wi::basic_succinct_trie_view<std::size_t>;
using clock_type = std::chrono::steady_clock;

void check(bool condition) {
    if (!condition) {
        std::abort();
    }
}

constexpr std::size_t rounds = 21;
constexpr std::size_t queries = 1024;

struct trial {
    // Make each result observable within the timed interval.
    volatile std::size_t sink{};
    std::array<double, rounds> elapsed{};

    template <class Operation>
    void measure(std::size_t run, std::size_t count, Operation work) {
        auto const start = clock_type::now();
        auto const answer = work();
        sink = answer;
        auto const stop = clock_type::now();
        if (run != 0) {
            elapsed[run - 1] = std::chrono::duration<double, std::nano>(stop - start).count() /
                               static_cast<double>(count);
        }
    }

    void report(char const* family, char const* operation, std::size_t n, std::size_t units,
                std::size_t bytes, std::size_t scratch) {
        std::ranges::sort(elapsed);
        std::printf("%s,%s,%zu,%zu,%zu,%zu,%zu,%.3f,%.3f,%.0f\n", family, operation, n, units,
                    bytes, scratch, rounds, elapsed[10], elapsed[19], 1e9 / elapsed[10]);
    }
};

constexpr std::size_t bit_count = 65535;
using query_indices = std::array<std::size_t, queries>;

void prepare_bit_queries(std::span<std::uint64_t const> data, std::array<bits, 3> const& views,
                         query_indices& ends, query_indices& ordinals) {
    constexpr auto n = bit_count;
    std::size_t ones = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (((data[i / 64] >> (i % 64)) & 1u) != 0u) {
            check(views.back().select1(ones) == i);
            ++ones;
        }
        check(views.back().rank1(i + 1) == ones);
    }
    for (std::size_t i = 0; i < queries; ++i) {
        ends[i] = (i * 4379) % n;
        ordinals[i] = (i * 2179) % ones;
        for (auto const& view : views) {
            check(view.rank1(ends[i]) == views.back().rank1(ends[i]));
            check(view.select1(ordinals[i]) == views.back().select1(ordinals[i]));
        }
    }
}

void report_bits(std::array<trial, 3>& rank, std::array<trial, 3>& select,
                 std::array<trial, 3>& build, std::size_t sample_count) {
    constexpr auto n = bit_count;
    constexpr auto word_count = bits::word_count(n);
    for (std::size_t i = 0; i < 3; ++i) {
        auto const bytes = sizeof(std::array<std::uint64_t, word_count>) +
                           ((i != 0u) ? sizeof(std::array<std::size_t, word_count>) : 0) +
                           (i == 2 ? sample_count * sizeof(std::size_t) : 0);
        const auto* name = std::array{"scan", "rank", "sample"}[i];
        rank[i].report(name, "rank1", n, word_count, bytes, 0);
        select[i].report(name, "select1", n, word_count, bytes, 0);
        if (i != 0u) {
            build[i].report(name, "index", n, word_count, bytes, 0);
        }
    }
}

void bit_queries() {
    constexpr auto n = bit_count;
    std::array<std::uint64_t, bits::word_count(n)> data{};
    std::uint64_t state = 0x412;
    for (auto& word : data) {
        state = (state * 6364136223846793005ULL) + 1;
        word = state;
    }
    bits plain{data, n};
    std::array<std::size_t, data.size()> ranks{};
    std::vector<std::size_t> samples(bits::sample_count(plain.rank1(n)));
    auto ranked = plain.indexed(ranks);
    check(ranked.has_value());
    auto sampled_ranks = ranks;
    auto sampled = plain.indexed(sampled_ranks, samples);
    check(sampled.has_value());
    std::array<bits, 3> views{plain, *ranked, *sampled};
    query_indices ends{};
    query_indices ordinals{};
    prepare_bit_queries(data, views, ends, ordinals);
    auto work_ranks = ranks;
    auto work_samples = samples;
    std::array<trial, 3> rank{};
    std::array<trial, 3> select{};
    std::array<trial, 3> build{};
    for (std::size_t run = 0; run <= rounds; ++run) {
        for (std::size_t j = 0; j < views.size(); ++j) {
            auto k = (run + j) % views.size();
            if (k != 0u) {
                build[k].measure(run, 1, [&] {
                    auto fresh = plain.indexed(
                        work_ranks, k == 1 ? std::span<std::size_t>{} : std::span{work_samples});
                    check(fresh.has_value());
                    return fresh->rank1(n);
                });
            }
            rank[k].measure(run, queries, [&] {
                std::size_t total = 0;
                for (auto const end : ends) {
                    total += views[k].rank1(end);
                }
                return total;
            });
            select[k].measure(run, queries, [&] {
                std::size_t total = 0;
                for (auto const ordinal : ordinals) {
                    total += views[k].select1(ordinal);
                }
                return total;
            });
        }
    }
    report_bits(rank, select, build, samples.size());
}

struct dictionary {
    std::vector<std::uint64_t> degrees, terminals;
    std::vector<std::uint8_t> labels, tails;
    std::vector<std::size_t> ids, rank, terminal_rank, offsets, workspace;
    std::size_t bytes{};

    wi::succinct_storage storage() {
        return {
            .topology = degrees,
            .labels = labels,
            .terminals = terminals,
            .ids = ids,
            .topology_rank = rank,
            .terminal_rank = terminal_rank,
            .tail_offsets = offsets,
            .tails = tails,
        };
    }

    void prepare(std::span<std::string_view const> keys, bool compact) {
        auto w = wi::succinct_workspace_size(keys.size());
        check(w.has_value());
        workspace.resize(*w);
        auto q = wi::succinct_requirements(keys, workspace, compact);
        check(q.has_value());
        degrees.resize(q->topology_words);
        terminals.resize(q->terminal_words);
        labels.resize(q->labels);
        tails.resize(q->tails);
        ids.resize(q->records);
        rank.resize(q->topology_words);
        terminal_rank.resize(q->terminal_words);
        offsets.resize(q->tail_offsets);
        bytes = (sizeof(std::uint64_t) * (degrees.size() + terminals.size())) + labels.size() +
                tails.size() +
                (sizeof(std::size_t) *
                 (ids.size() + rank.size() + terminal_rank.size() + offsets.size()));
    }
};

void prepare_dictionaries(std::vector<std::string>& data, std::vector<std::string_view>& keys,
                          std::vector<std::size_t>& records, std::array<dictionary, 2>& stores,
                          bool long_suffix) {
    auto const n = data.size();
    for (std::size_t i = 0; i < n; ++i) {
        data[i] = std::to_string(((i * 37) % n) + n);
        if (long_suffix) {
            data[i].append("/resource/manifest-v1.json");
        }
        keys[i] = data[i];
        records[i] = i;
    }
    for (std::size_t k = 0; k < stores.size(); ++k) {
        auto& store = stores[k];
        store.prepare(keys, k != 0);
        auto index = trie::build(keys, records, store.storage(), store.workspace);
        check(index.has_value());
        for (std::size_t i = 0; i < n; ++i) {
            check(index->find(keys[i]) == &records[i]);
            check(index->find(keys[i].substr(0, keys[i].size() - 1)) == nullptr);
        }
    }
}

void dictionaries(std::size_t n, bool long_suffix) {
    std::vector<std::string> data(n);
    std::vector<std::string_view> keys(n);
    std::vector<std::size_t> records(n);
    std::array<dictionary, 2> stores{};
    prepare_dictionaries(data, keys, records, stores, long_suffix);
    std::array<trial, 2> build{};
    std::array<trial, 2> find{};
    std::array<trial, 2> miss{};
    std::array<trial, 2> reverse{};
    std::array<trial, 2> enumerate{};
    for (std::size_t run = 0; run <= rounds; ++run) {
        for (std::size_t j = 0; j < 2; ++j) {
            auto const k = (run + j) % 2;
            auto& store = stores[k];
            build[k].measure(run, n, [&] {
                auto fresh = trie::build(keys, records, store.storage(), store.workspace);
                check(fresh.has_value());
                return fresh->node_count();
            });
            auto index = trie::build(keys, records, store.storage(), store.workspace);
            check(index.has_value());
            find[k].measure(run, n, [&] {
                std::size_t total = 0;
                for (auto const key : keys) {
                    total += *index->find(key);
                }
                return total;
            });
            miss[k].measure(run, n, [&] {
                std::size_t total = 0;
                for (auto const key : keys) {
                    total += index->find(key.substr(0, key.size() - 1)) == nullptr;
                }
                return total;
            });
            enumerate[k].measure(run, n, [&] {
                std::size_t total = 0;
                for (auto const id : *index) {
                    total += id;
                }
                return total;
            });
            reverse[k].measure(run, n, [&] {
                std::size_t total = 0;
                std::array<char, 64> output{};
                for (auto const id : records) {
                    auto word = index->reverse_lookup(id, output);
                    check(word.has_value());
                    total += word->size() + static_cast<unsigned char>(word->front());
                }
                return total;
            });
        }
    }
    for (std::size_t k = 0; k < 2; ++k) {
        constexpr std::array long_names{"plain_long", "tail_long"};
        constexpr std::array short_names{"plain_short", "tail_short"};
        auto const* name = (long_suffix ? long_names : short_names)[k];
        auto const& store = stores[k];
        auto const nodes = store.labels.size() + 1;
        build[k].report(name, "build", n, nodes, store.bytes,
                        store.workspace.size() * sizeof(std::size_t));
        find[k].report(name, "hit", n, nodes, store.bytes, 0);
        miss[k].report(name, "miss", n, nodes, store.bytes, 0);
        reverse[k].report(name, "reverse", n, nodes, store.bytes, 64);
        enumerate[k].report(name, "walk", n, nodes, store.bytes, 0);
    }
}

int run_benchmark(std::span<char*> arguments) {
    if (arguments.size() == 1) {
        dictionary store;
        std::array<std::string_view, 3> keys{"A", "AB", "CA"};
        std::array<std::size_t, 3> records{1, 2, 3};
        for (bool const tails : {false, true}) {
            store.prepare(keys, tails);
            auto view = trie::build(keys, records, store.storage(), store.workspace);
            check(view && view->find("AB") == &records[1] && (view->find("AC") == nullptr));
        }
        return 0;
    }
    std::puts(
        "layout,operation,extent,units,column_bytes,scratch_bytes,samples,median_ns,p95_ns,"
        "throughput_per_s");
    bit_queries();
    dictionaries(1000, false);
    dictionaries(1000, true);
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_benchmark(std::span<char*>{argv, static_cast<std::size_t>(argc)});
    } catch (...) {
        return EXIT_FAILURE;
    }
#else
    return run_benchmark(std::span<char*>{argv, static_cast<std::size_t>(argc)});
#endif
}
