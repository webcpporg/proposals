// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/succinct.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
using keys = std::span<std::string_view const>;
constexpr std::size_t count = 1024;
constexpr std::size_t padding = 256;

void check(bool ok, char const* subject) {
    if (!ok) {
        static_cast<void>(std::fprintf(stderr, "Sizing check failed for %s\n", subject));
        std::exit(EXIT_FAILURE);
    }
}

// Build explicit links in insertion order. Zero is the root and the absent child.
struct prefix {
    std::size_t parent{};
    std::size_t child{};
    std::size_t sibling{};
    std::size_t visits{};
    char label{};
};

std::vector<prefix> prefixes(keys input) {
    std::vector<prefix> nodes(1);
    for (auto const key : input) {
        ++nodes.front().visits;
        std::size_t current = 0;
        for (char const label : key) {
            auto found = nodes[current].child;
            while (found != 0 && nodes[found].label != label) {
                found = nodes[found].sibling;
            }
            if (found == 0) {
                found = nodes.size();
                nodes.push_back({
                    .parent = current,
                    .sibling = nodes[current].child,
                    .label = label,
                });
                nodes[current].child = found;
            }
            ++nodes[found].visits;
            current = found;
        }
    }
    return nodes;
}

wi::succinct_sizes expected(std::span<prefix const> nodes, bool compact) {
    wi::succinct_sizes result{};
    result.records = nodes.front().visits;
    result.tail_offsets = compact ? result.records + 1 : 0;
    for (auto const& edge : nodes.subspan(1)) {
        if (compact && nodes[edge.parent].visits == 1) {
            ++result.tails;
        } else {
            ++result.labels;
        }
    }
    // One delimiter per node, plus one bit for each child.
    result.topology_words = ((2 * result.labels) + 64) / 64;
    result.terminal_words = (result.labels + 64) / 64;
    return result;
}

bool matches(wi::succinct_sizes const& value, wi::succinct_sizes const& want) {
    return value.records == want.records && value.labels == want.labels &&
           value.tails == want.tails && value.tail_offsets == want.tail_offsets &&
           value.topology_words == want.topology_words &&
           value.terminal_words == want.terminal_words;
}

// Both modes keep all edges when one key ends immediately before the other.
void boundaries() {
    constexpr auto limit = std::numeric_limits<std::size_t>::max();
    auto const last = wi::succinct_workspace_size(limit / 4);
    auto const excess = wi::succinct_workspace_size((limit / 4) + 1);
    check(last && *last == limit - 3, "last workspace");
    check(!excess && excess.error() == wi::error::overflow, "workspace overflow");
    std::string const path(129, 'x');
    std::array<std::size_t, 8> work{};
    for (auto const length : {1u, 31u, 32u, 33u, 63u, 64u, 65u, 127u, 128u, 129u}) {
        std::array input{
            std::string_view(path.data(), length - 1),
            std::string_view(path.data(), length),
        };
        auto const nodes = prefixes(input);
        for (bool const compact : {false, true}) {
            auto const plan = wi::succinct_requirements(input, work, compact);
            check(plan && plan->labels == length && matches(*plan, expected(nodes, compact)),
                  "packed words");
        }
    }
}

struct corpus {
    char const* name;
    std::size_t shared;
    std::size_t suffix;
};

std::vector<std::string> make_keys(corpus data) {
    std::vector<std::string> strings(count);
    for (std::size_t id = 0; id < count; ++id) {
        auto& key = strings[id];
        key.assign(data.shared, 'x');
        key += static_cast<char>(id >> 8u);
        key += static_cast<char>(id & 255u);
        for (std::size_t byte = 0; byte < data.suffix; ++byte) {
            auto const part = (byte % 2 == 0) ? id : (id >> 8u);
            key += static_cast<char>((part + byte) & 255u);
        }
    }
    return strings;
}

void measure(corpus data, keys input, bool permuted, bool compact, wi::succinct_sizes want,
             bool timed) {
    auto const size = wi::succinct_workspace_size(input.size());
    check(size && *size == 4 * input.size(), "scratch size");
    std::vector<std::size_t> scratch(*size + 2);
    scratch.front() = 17;
    scratch.back() = 29;
    auto const work = std::span(scratch).subspan(1, *size);
    auto const short_plan = wi::succinct_requirements(input, work.first(*size - 1), compact);
    check(!short_plan && short_plan.error() == wi::error::insufficient_capacity, "short scratch");
    auto* volatile query = &wi::succinct_requirements;
    auto const warm = query(input, work, compact);
    check(warm && matches(*warm, want), "warm plan");
    // Use the same batch sizes on both builds. Keep slow plain suffix walks bounded.
    auto const batch = data.suffix != 0 && !compact ? 2u : 32u;
    std::array<wi::succinct_sizes, 32> plans{};
    for (unsigned sample = 0; timed && sample < 7; ++sample) {
        auto const start = std::chrono::steady_clock::now();
        for (unsigned i = 0; i < batch; ++i) {
            auto const plan = query(input, work, compact);
            check(plan.has_value(), "timed plan");
            plans[i] = *plan;
        }
        auto const elapsed = std::chrono::steady_clock::now() - start;
        auto const nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
        for (auto const& plan : std::span(plans).first(batch)) {
            check(matches(plan, want), "measured columns");
        }
        auto const written =
            std::printf("%s,%s,%s,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%u,%u,%lld\n", data.name,
                        permuted ? "permuted" : "sorted", compact ? "compact" : "plain",
                        want.records, input.size() * input.front().size(), *size, want.labels,
                        want.topology_words, want.terminal_words, want.tail_offsets, want.tails,
                        batch, sample, static_cast<long long>(nanos));
        check(written > 0, "sample output");
    }
    check(scratch.front() == 17 && scratch.back() == 29, "scratch guards");
}
}  // namespace

int main(int argc, char* const argv[]) {
    bool const timed = argc == 2 && std::string_view(argv[1]) == "--measure";
    check(argc == 1 || timed, "arguments");
    boundaries();
    constexpr std::array cases{
        corpus{.name = "short", .shared = 0, .suffix = 0},
        corpus{.name = "unique_suffix", .shared = 0, .suffix = padding},
        corpus{.name = "shared_prefix", .shared = padding, .suffix = 0},
    };
    for (auto const data : cases) {
        auto const strings = make_keys(data);
        std::vector<std::string_view> input(strings.begin(), strings.end());
        auto const nodes = prefixes(input);
        for (bool const permuted : {false, true}) {
            if (permuted) {
                for (std::size_t i = 0; i < count; ++i) {
                    input[i] = strings[(733 * i) % count];
                }
            }
            check(std::ranges::is_sorted(input) != permuted, "key order");
            for (bool const compact : {false, true}) {
                measure(data, input, permuted, compact, expected(nodes, compact), timed);
            }
        }
    }
}
