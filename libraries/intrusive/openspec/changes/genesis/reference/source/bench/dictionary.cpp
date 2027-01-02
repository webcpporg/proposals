// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>
#include <array>
#include <boost/container/flat_map.hpp>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>
#include <webcpp/intrusive/bucket_tree.hpp>
#include <webcpp/intrusive/radix.hpp>
#ifdef WEBCPP_TEST_DICTIONARY_SUCCINCT
#include <webcpp/intrusive/succinct.hpp>
#endif
#include <webcpp/intrusive/radix_tree.hpp>

#ifdef WEBCPP_TEST_DICTIONARY_EXTERNAL
#include <marisa.h>
#include <tsl/htrie_map.h>
#include <ext/pb_ds/assoc_container.hpp>
#include <ext/pb_ds/trie_policy.hpp>
#endif

#ifdef WEBCPP_TEST_DICTIONARY_ALLOCATIONS
void dictionary_reset();
std::array<std::size_t, 4> dictionary_memory();
#endif

namespace {
namespace wi = webcpp::intrusive;

void require(bool condition) {
    if (!condition) {
        if (std::fputs("Dictionary verification failed.\n", stderr) == EOF) {
            std::exit(EXIT_FAILURE);
        }
        std::exit(1);
    }
}

struct corpus {
    std::vector<std::string> keys, misses;
    std::vector<std::size_t> ids;
    std::size_t width = 0, node_budget = 16;

    explicit corpus(std::vector<std::string> words) : keys(std::move(words)), ids(keys.size()) {
        require(!keys.empty() && keys.size() <= 1'000'000);
        for (std::size_t i = 0; i < ids.size(); ++i) {
            ids[i] = i + 1;
        }
        for (auto const& key : keys) {
            misses.push_back(key + '\0');
            width = (std::max)(width, key.size() + 1);
        }
    }
};

using timer = std::chrono::steady_clock;
using stamp = timer::time_point;

long long elapsed(stamp start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(timer::now() - start).count();
}

// Return each record's one-based identifier. Zero means absent.
// Timed queries consume their sums. Full equality is checked before recording samples.
struct trial {
    corpus& data;
    std::string_view method;
    bool report;
    std::size_t nodes = 0;
    std::array<std::size_t, 4> memory{};
    stamp start = timer::now();

    trial(corpus& words, std::string_view name, bool timed)
        : data(words), method(name), report(timed) {}

    void begin() {
#ifdef WEBCPP_TEST_DICTIONARY_ALLOCATIONS
        dictionary_reset();
#endif
        start = timer::now();
    }

    void emit(char const* operation, std::size_t count, long long ns) const {
        if (report) {
            std::printf("%.*s,%s,%zu,%lld,%zu,%zu,%zu,%zu,%zu\n", static_cast<int>(method.size()),
                        method.data(), operation, count, ns, nodes, memory[0], memory[1], memory[2],
                        memory[3]);
        }
    }

    template <class Find>
    void query(char const* operation, Find find, bool positive) const {
        auto const n = data.keys.size();
        auto const rounds = 1 + (4095 / n);
        std::uint64_t sum = 0;
        auto const from = timer::now();
        for (std::size_t round = 0; round < rounds; ++round) {
            for (std::size_t i = 0; i < n; ++i) {
                sum += find(i);
            }
        }
        auto const ns = elapsed(from);
        auto const expected = static_cast<std::uint64_t>(n) * (n + 1) / 2 * rounds;
        require(sum == (positive ? expected : 0));
        emit(operation, n * rounds, ns);
    }

    template <class Find>
    void check(Find lookup, std::size_t node_count = 0) {
        auto const ns = elapsed(start);
        nodes = node_count;
#ifdef WEBCPP_TEST_DICTIONARY_ALLOCATIONS
        memory = dictionary_memory();
#endif
        for (std::size_t i = 0; i < data.keys.size(); ++i) {
            require(lookup(i, true) == data.ids[i]);
            require(lookup(i, false) == 0);
        }
        emit("build", data.keys.size(), ns);
        query("hit", [&](auto i) { return lookup(i, true); }, true);
        query("miss", [&](auto i) { return lookup(i, false); }, false);
    }

    template <class Index, class Query>
    void scan(Index const& tree, Query key_of) const {
        auto const n = data.ids.size();
        auto const rounds = 1 + (1023 / n);
        std::uint64_t sum = 0;
        auto from = timer::now();
        for (std::size_t i = 0; i < rounds; ++i) {
            for (auto const value : tree) {
                sum += value;
            }
        }
        auto ns = elapsed(from);
        require(sum == static_cast<std::uint64_t>(n) * (n + 1) / 2 * rounds);
        emit("iterate", n * rounds, ns);
        // Independent linear oracle. Do not charge validation scans to prefix queries.
        auto const count = (std::min)(n, std::size_t{8});
        std::uint64_t expected_common = 0;
        std::uint64_t expected_descendants = 0;
        for (std::size_t i = 0; i < count; ++i) {
            auto const query = std::string_view(data.keys[i]);
            for (std::size_t j = 0; j < n; ++j) {
                auto const key = std::string_view(data.keys[j]);
                if (query.starts_with(key)) {
                    expected_common += j + 1;
                }
                if (key.starts_with(query.substr(0, 2))) {
                    expected_descendants += j + 1;
                }
            }
        }
        sum = 0;
        from = timer::now();
        for (std::size_t i = 0; i < count; ++i) {
            auto const query = key_of(std::string_view(data.keys[i]));
            for (auto const value : tree.common_prefixes(query)) {
                sum += value;
            }
        }
        ns = elapsed(from);
        require(sum == expected_common);
        emit("common_prefixes", count, ns);
        sum = 0;
        from = timer::now();
        for (std::size_t i = 0; i < count; ++i) {
            auto const query = key_of(std::string_view(data.keys[i]).substr(0, 2));
            for (auto const value : tree.prefix_range(query)) {
                sum += value;
            }
        }
        ns = elapsed(from);
        require(sum == expected_descendants);
        emit("prefix_range", count, ns);
    }

    template <class Replace>
    void churn(Replace replace) const {
        auto const count = (std::min)(std::size_t{1024}, data.keys.size());
        auto const from = timer::now();
        for (std::size_t i = 0; i < count; ++i) {
            require(replace(i));
        }
        emit("erase_reinsert", count, elapsed(from));
    }
};

std::size_t id(std::size_t const* record) {
    return (record != nullptr) ? *record : 0;
}

template <class Dictionary>
void associative(trial& test) {
    auto& words = test.data;
    test.begin();
    Dictionary dict;
    for (auto const i : words.ids) {
        require(dict.insert({words.keys[i - 1], i}).second);
    }
    test.check([&](auto i, bool hit) {
        auto const it = dict.find((hit ? words.keys : words.misses)[i]);
        return it == dict.end() ? 0 : it->second;
    });
    test.churn([&](auto i) {
        return dict.erase(words.keys[i]) && dict.insert({words.keys[i], words.ids[i]}).second;
    });
}

void ordered(trial& test) {
    auto& words = test.data;
    test.begin();
    std::vector<std::pair<std::string_view, std::size_t>> entries;
    entries.reserve(words.keys.size());
    for (auto const i : words.ids) {
        entries.emplace_back(words.keys[i - 1], i);
    }
    std::ranges::sort(entries);
    test.check([&](auto i, bool hit) {
        std::string_view const query = (hit ? words.keys : words.misses)[i];
        auto const it = std::lower_bound(entries.begin(), entries.end(), query,
                                         [](auto pair, auto key) { return pair.first < key; });
        return it == entries.end() || it->first != query ? 0 : it->second;
    });
}

template <std::size_t Width>
void radix(trial& test) {
    auto& words = test.data;
    using key_type = wi::radix_key<Width>;
    auto const encode = [](auto const& input) {
        std::vector<key_type> result(input.size());
        for (std::size_t i = 0; i < input.size(); ++i) {
            result[i].bits = input[i].size() * 8;
            std::copy(input[i].begin(), input[i].end(), result[i].data.begin());
        }
        return result;
    };
    auto hits = encode(words.keys);
    auto misses = encode(words.misses);
    auto const run = [&](auto& index) {
        for (auto const i : words.ids) {
            require(index.insert(hits[i - 1], words.ids[i - 1]).has_value());
        }
        test.check([&](auto i, bool hit) { return id(index.find((hit ? hits : misses)[i])); },
                   index.node_count());
        test.query("longest", [&](auto i) { return id(index.longest_prefix(misses[i])); }, true);
        if constexpr (requires { index.begin(); }) {
            test.scan(index, [](std::string_view input) {
                key_type key;
                key.bits = input.size() * 8;
                std::copy(input.begin(), input.end(), key.data.begin());
                return key;
            });
        }
        test.churn([&](auto i) {
            return index.erase(hits[i]) && index.insert(hits[i], words.ids[i]).has_value();
        });
    };
    auto const slots = (2 * hits.size()) - 1;
    test.begin();
    using id_type = std::size_t;
    using link = std::uint32_t;
    if (test.method == "radix_aos") {
        using rows = wi::radix_aos<id_type, Width, link>;
        std::vector<wi::radix_slot<id_type, Width, link>> table(slots);
        wi::basic_radix_tree<id_type, Width, wi::storage<rows>> index(rows{table});
        run(index);
        return;
    }
    if (test.method == "radix_soa") {
        using columns = wi::radix_soa<id_type, Width, link>;
        std::vector<key_type> labels(slots);
        std::vector<std::array<link, 2>> links(slots);
        std::vector<id_type*> records(slots);
        wi::basic_radix_tree<id_type, Width, wi::storage<columns>> index(
            columns{labels, links, records});
        run(index);
        return;
    }
    std::vector<wi::radix_slot<std::size_t, Width>> table(slots);
    wi::radix_index<std::size_t, Width> index(table);
    run(index);
}

#ifdef WEBCPP_TEST_DICTIONARY_EXTERNAL
void tessil(trial& test) {
    auto& words = test.data;
    test.begin();
    tsl::htrie_map<char, std::size_t> dict;
    for (auto const i : words.ids) {
        auto const& key = words.keys[i - 1];
        require(dict.insert_ks(key.data(), key.size(), i).second);
    }
    test.check([&](auto i, bool hit) {
        auto const& key = (hit ? words.keys : words.misses)[i];
        auto const it = dict.find_ks(key.data(), key.size());
        return it == dict.end() ? 0 : it.value();
    });
    test.query(
        "longest",
        [&](auto i) {
            auto const& key = words.misses[i];
            auto const it = dict.longest_prefix_ks(key.data(), key.size());
            return it == dict.end() ? 0 : it.value();
        },
        true);
    test.churn([&](auto i) {
        auto const& key = words.keys[i];
        return dict.erase_ks(key.data(), key.size()) &&
               dict.insert_ks(key.data(), key.size(), words.ids[i]).second;
    });
}

void marisa_control(trial& test) {
    auto& words = test.data;
    test.begin();
    marisa::Trie dict;
    std::vector<std::size_t> ids(words.ids.size());
    {
        marisa::Keyset labels;
        for (auto const& key : words.keys) {
            labels.push_back(key.data(), key.size());
        }
        dict.build(labels);
        require(dict.num_keys() == words.keys.size());
        for (auto const i : words.ids) {
            ids[labels[i - 1].id()] = i;
        }
    }
    marisa::Agent agent;
    test.check(
        [&](auto i, bool hit) {
            auto const& key = (hit ? words.keys : words.misses)[i];
            agent.set_query(key.data(), key.size());
            return dict.lookup(agent) ? ids[agent.key().id()] : 0;
        },
        dict.num_nodes());
    test.query(
        "longest",
        [&](auto i) {
            auto const& key = words.misses[i];
            agent.set_query(key.data(), key.size());
            std::size_t result = 0;
            while (dict.common_prefix_search(agent)) {
                result = ids[agent.key().id()];
            }
            return result;
        },
        true);
}
#endif

template <std::size_t Limit, class Order, class Layout = wi::bitmap_layout>
void buckets(trial& test) {
    auto& words = test.data;
    using store = wi::bucket_arena<std::size_t, std::uint32_t, Order>;
    using tree =
        wi::basic_burst_trie<std::size_t, Limit, wi::node_layout<Layout>, wi::storage<store>>;
    auto q = tree::requirements(words.node_budget);
    require(q.has_value());
    test.begin();
    std::vector<wi::bucket_node<std::uint32_t>> nodes(q->nodes);
    std::vector<wi::bucket_entry<std::size_t>> entries(q->entries);
    std::vector<wi::bucket_entry<std::size_t>> scratch(q->scratch);
    std::vector<std::uint32_t> links(q->links);
    tree index(store{nodes, entries, links, scratch});
    for (auto const i : words.ids) {
        require(index.insert(words.keys[i - 1], words.ids[i - 1]).has_value());
    }
    test.check(
        [&](auto i, bool hit) { return id(index.find((hit ? words.keys : words.misses)[i])); },
        index.node_count());
    test.query("longest", [&](auto i) { return id(index.longest_prefix(words.misses[i])); }, true);
    test.scan(index, [](auto query) { return query; });
    test.churn([&](auto i) {
        return index.erase(words.keys[i]) && index.insert(words.keys[i], words.ids[i]).has_value();
    });
}

template <std::size_t Limit>
void choose_bucket(trial& test) {
    if (test.method.starts_with("burst")) {
        buckets<Limit, wi::linear_bucket>(test);
        return;
    }
    if (test.method.starts_with("ordered")) {
        buckets<Limit, wi::ordered_bucket>(test);
        return;
    }
    if (test.method.starts_with("hat")) {
        buckets<Limit, wi::hash_bucket>(test);
        return;
    }
    if constexpr (Limit == 128) {
        if (test.method.starts_with("dense")) {
            buckets<Limit, wi::hash_bucket, wi::dense_byte_layout>(test);
            return;
        }
    }
    require(false);
}

std::size_t positive_size(std::string_view input) {
    std::size_t value = 0;
    require(!input.empty());
    auto const* first = input.data();
    auto const* end = first + input.size();
    auto const status = std::from_chars(first, end, value);
    require(status.ec == std::errc{} && status.ptr == end && value > 0);
    return value;
}

#ifdef WEBCPP_TEST_DICTIONARY_SUCCINCT
void louds(trial& test) {
    auto& words = test.data;
    auto const tails = test.method == "louds_tail";
    std::vector<std::string_view> keys(words.keys.begin(), words.keys.end());
    test.begin();
    auto const required = wi::succinct_workspace_size(keys.size());
    require(required.has_value());
    std::vector<std::size_t> workspace(*required);
    auto const q = wi::succinct_requirements(keys, workspace, tails);
    require(q.has_value());
    std::vector<std::uint64_t> topology(q->topology_words);
    std::vector<std::uint64_t> terminals(q->terminal_words);
    std::vector<std::uint8_t> labels(q->labels);
    std::vector<std::uint8_t> suffixes(q->tails);
    std::vector<std::size_t> ids(q->records);
    std::vector<std::size_t> top_rank(q->topology_words);
    std::vector<std::size_t> term_rank(q->terminal_words);
    std::vector<std::size_t> offsets(q->tail_offsets);
    wi::succinct_storage const tables{
        .topology = topology,
        .labels = labels,
        .terminals = terminals,
        .ids = ids,
        .topology_rank = top_rank,
        .terminal_rank = term_rank,
        .tail_offsets = offsets,
        .tails = suffixes,
    };
    auto index =
        wi::basic_succinct_trie_view<std::size_t>::build(keys, words.ids, tables, workspace);
    require(index.has_value());
    test.check(
        [&](auto i, bool hit) { return id(index->find((hit ? words.keys : words.misses)[i])); },
        index->node_count());
    test.query("longest", [&](auto i) { return id(index->longest_prefix(words.misses[i])); }, true);
    test.scan(*index, [](auto query) { return query; });
}
#endif

void select_bucket(trial& test, std::size_t limit) {
    if (limit == 128) {
        choose_bucket<128>(test);
        return;
    }
#ifdef WEBCPP_TEST_DICTIONARY_SWEEP
    switch (limit) {
        case 8: choose_bucket<8>(test); break;
        case 16: choose_bucket<16>(test); break;
        case 32: choose_bucket<32>(test); break;
        case 64: choose_bucket<64>(test); break;
        case 256: choose_bucket<256>(test); break;
        case 512: choose_bucket<512>(test); break;
        case 1024: choose_bucket<1024>(test); break;
        case 4096: choose_bucket<4096>(test); break;
        case 16384: choose_bucket<16384>(test); break;
        default: require(false);
    }
#else
    require(false);
#endif
}

void run(trial& test) {
    auto const name = test.method;
    auto const first_digit = name.find_first_of("0123456789");
    if (first_digit != std::string_view::npos) {
        select_bucket(test, positive_size(name.substr(first_digit)));
    } else if (name == "map") {
        associative<std::map<std::string_view, std::size_t>>(test);
    } else if (name == "unordered") {
        associative<std::unordered_map<std::string_view, std::size_t>>(test);
    } else if (name == "flat_map") {
        associative<boost::container::flat_map<std::string_view, std::size_t>>(test);
    } else if (name == "vector") {
        ordered(test);
    } else if (name == "radix_index" || name == "radix_aos" || name == "radix_soa") {
        if (test.data.width <= 17) {
            radix<17>(test);
        } else {
            require(test.data.width <= 128);
            radix<128>(test);
        }
#ifdef WEBCPP_TEST_DICTIONARY_SUCCINCT
    } else if (name == "louds" || name == "louds_tail") {
        louds(test);
#endif
#ifdef WEBCPP_TEST_DICTIONARY_EXTERNAL
    } else if (name == "pbds") {
        associative<__gnu_pbds::trie<std::string_view, std::size_t,
                                     __gnu_pbds::trie_string_access_traits<std::string_view>>>(
            test);
    } else if (name == "tessil") {
        tessil(test);
    } else if (name == "marisa") {
        marisa_control(test);
#endif
    } else {
        require(false);
    }
}

std::vector<std::string> load(char const* path) {
    std::ifstream input(path, std::ios::binary);
    std::vector<std::string> result;
    char length = 0;
    while (input.get(length)) {
        auto const size = static_cast<unsigned char>(length);
        require(size <= 127 && result.size() < 1'000'000);
        result.emplace_back(size, '\0');
        require(static_cast<bool>(input.read(result.back().data(), size)));
    }
    require(input.eof());
    return result;
}

int run_benchmark(std::span<char*> arguments) {
    if (arguments.size() == 1) {
        corpus input({
            "car",
            "carro",
            "carroceria",
            "carta",
            "casa",
            "casamento",
            std::string("a\0b", 3),
            std::string("\xff", 1),
        });
        for (const auto* name : {
                 "map",
                 "unordered",
                 "flat_map",
                 "vector",
                 "radix_index",
                 "radix_aos",
                 "radix_soa",
                 "burst128",
                 "ordered128",
                 "hat128",
                 "dense128",
             }) {
            trial check(input, name, false);
            run(check);
        }
        return 0;
    }
    require(arguments.size() == 3 || arguments.size() == 4);
    corpus input(load(arguments[1]));
    if (arguments.size() == 4) {
        input.node_budget = positive_size(arguments[3]);
    }
    for (auto const timed : {false, true}) {
        trial sample(input, arguments[2], timed);
        run(sample);
    }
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
