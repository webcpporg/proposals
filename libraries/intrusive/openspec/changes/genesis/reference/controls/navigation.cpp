// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Native standalone measurement of external state and bounded traversal.
#include <intrusive/examples/support/digest.hpp>
#include <webcpp/intrusive/config.hpp>
#include <webcpp/intrusive/cursor.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/fold.hpp>
#include <webcpp/intrusive/geometry.hpp>
#include <webcpp/intrusive/radix.hpp>

#include <boost/config.hpp>
#include <boost/endian/conversion.hpp>
#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <vector>

namespace digest_api = webcpp::intrusive::examples::support;

namespace {
std::size_t allocation_count = 0;
}

// The caller allocates all arrays before entering the measurement window.
BOOST_NOINLINE void* operator new(std::size_t size) {
    if (auto* address = std::malloc(size ? size : 1)) {
        ++allocation_count;
        return address;
    }
    std::abort();
}

BOOST_NOINLINE void operator delete(void* ptr) noexcept {
    std::free(ptr);
}

void operator delete(void* ptr, std::size_t) noexcept {
    ::operator delete(ptr);
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete[](void* ptr) noexcept {
    ::operator delete(ptr);
}

void operator delete[](void* ptr, std::size_t) noexcept {
    ::operator delete(ptr);
}

namespace {
namespace wi = webcpp::intrusive;
using boost::system::result;
using id = std::size_t;
using word = std::uint64_t;

void check(bool ok, std::string_view operation) {
    if (!ok) {
        std::cerr << "Failed check in " << operation << '\n';
        std::exit(1);
    }
}

word mix(word running, word next) {
    return std::rotl(running, 13) * 65537 + next + 1;
}

struct batch {
    std::string_view name;
    id count, operations, vertices, edges, table_bytes, scratch_bytes, depth;
    id waits = 0;
    id hashes = 0;
};

// A sample is one complete batch. Setup runs before the clock starts.
template <class Setup, class Run>
void measure(bool timed, batch row, Setup setup, Run run) {
    using timer = std::chrono::steady_clock;
    std::array<std::int64_t, 21> samples{};
    std::array<word, 2> checksums{};
    for (id i = 0; i < (timed ? samples.size() + 2 : 2); ++i) {
        setup(i % 2);
        auto before = allocation_count;
        auto start = timer::now();
        auto value = run(i % 2);
        auto end = timer::now();
        check(before == allocation_count, row.name);
        if (i < 2)
            checksums[i] = value;
        else {
            check(value == checksums[i % 2], row.name);
            samples[i - 2] =
                std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
        }
    }
    if (!timed)
        return;
    auto sorted = samples;
    std::ranges::sort(sorted);
    auto ns = sorted[10];
    check(ns > 0, row.name);
    auto rate = [ns](id work) { return 1e9 * static_cast<double>(work) / ns; };
    std::cout << row.name << ',' << row.count << ',' << row.operations << ',' << row.vertices << ','
              << row.edges << ',' << row.table_bytes << ',' << row.scratch_bytes << ',' << row.depth
              << ',' << row.waits << ',' << row.hashes << ',' << checksums[0] << ',' << checksums[1]
              << ',' << sorted.front() << ',' << ns << ',' << sorted[19] << ',' << sorted.back()
              << ',';
    if (row.operations)
        std::cout << static_cast<double>(ns) / row.operations;
    std::cout << ',' << rate(row.vertices) << ',' << rate(row.edges) << ',' << rate(row.hashes * 64)
              << ",0,0,";
    for (id j = 0; j < samples.size(); ++j)
        std::cout << (j ? " " : "") << samples[j];
    std::cout << '\n';
}

void prepared(id) {}

using links = std::array<id, 2>;

void walk(bool timed, batch row, id root, word expected, auto child) {
    std::vector<wi::walk_frame<id>> stack(row.depth);
    row.scratch_bytes = sizeof(stack.front()) * stack.size();
    measure(timed, row, prepared, [&](id) {
        wi::depth_first_cursor<id> cursor(root, 1, stack, row.vertices);
        word actual = 0;
        id waits = 0;
        bool ready = false;
        auto read = [&](id parent, id ordinal) -> result<std::optional<id>> {
            auto next = child(parent, ordinal);
            if (next && row.waits && !ready)
                return wi::error::missing_node;
            ready = false;
            return next;
        };
        auto visit = [&](id node, bool entering) -> result<wi::walk_control> {
            actual = mix(actual, 2 * node + entering);
            return wi::walk_control::next;
        };
        for (;;) {
            auto state = cursor.step(1, 4096, read, visit);
            if (state == wi::walk_state::complete)
                break;
            if (state == wi::walk_state::paused)
                continue;
            check(state == wi::walk_state::waiting && cursor.pending_parent() && waits < row.waits,
                  row.name);
            ++waits;
            ready = true;
            check(cursor.resume(1, *cursor.pending_parent(), cursor.pending_ordinal()).has_value(),
                  row.name);
        }
        check(waits == row.waits && actual == expected, row.name);
        return actual;
    });
}

// Construct an independent index by bisecting the in-order interval.
void traversal(bool timed, id n) {
    id width = std::bit_ceil(n), depth = std::bit_width(width);
    wi::perfect_tree shape(width);
    auto total = shape.size();
    std::vector<links> child_table(total, {total, total});
    std::vector<wi::path_step> upward(total);
    word events = 0;
    auto build = [&](auto&& self, id lo, id hi) -> id {
        auto middle = (hi + lo) / 2;
        events = mix(events, 2 * middle + 1);
        if (hi - lo > 1) {
            auto left = self(self, lo, middle);
            auto right = self(self, middle + 1, hi);
            child_table[middle] = {left, right};
            upward[left] = {middle, right};
            upward[right] = {middle, left};
        }
        events = mix(events, 2 * middle);
        return middle;
    };
    auto root = build(build, 0, total);
    auto implicit = [&](id at, id i) -> std::optional<id> {
        if (i > 1)
            return {};
        return i ? shape.right(at) : shape.left(at);
    };
    auto materialized = [&](id at, id i) -> std::optional<id> {
        if (i > 1 || child_table[at][i] == total)
            return {};
        return child_table[at][i];
    };
    batch row{"walk_implicit", n, 1, total, total - 1, 0, 0, depth};
    walk(timed, row, root, events, implicit);
    row.name = "walk_adjacency";
    row.table_bytes = total * sizeof(links);
    walk(timed, row, root, events, materialized);
    row.name = "walk_pending";
    row.waits = total - 1;
    walk(timed, row, root, events, materialized);
    if (n <= 1024) {
        word expected = 0;
        for (id node = 0; node < n; ++node)
            expected = mix(expected, 2 * node + 1);
        for (id node = n; node > 0; --node)
            expected = mix(expected, 2 * (node - 1));
        walk(timed, {"walk_chain", n, 1, n, n - 1, 0, 0, n}, 0, expected,
             [n](id at, id i) -> std::optional<id> {
                 if (i || at + 1 == n)
                     return {};
                 return at + 1;
             });
    }

    word path = 0;
    for (id i = 0; i < n; ++i)
        for (auto at = 2 * i; at != root; at = upward[at].parent)
            path = mix(mix(path, upward[at].parent), upward[at].sibling);
    std::vector<wi::path_step> temporary(depth - 1);
    for (bool copy : {false, true}) {
        auto steps = n * (depth - 1);
        batch paths{copy ? "path_copy" : "path_view",
                    n,
                    n,
                    2 * steps,
                    steps,
                    0,
                    copy ? temporary.size() * sizeof(wi::path_step) : 0,
                    0};
        measure(timed, paths, prepared, [&](id) {
            word actual = 0;
            auto consume = [&](auto&& values) {
                for (auto pair : values)
                    actual = mix(mix(actual, pair.parent), pair.sibling);
            };
            for (id i = 0; i < n; ++i) {
                auto pairs = shape.path_steps(2 * i);
                if (copy) {
                    check(std::ranges::copy(pairs, temporary.begin()).out == temporary.end(),
                          paths.name);
                    consume(temporary);
                } else
                    consume(pairs);
            }
            check(actual == path, paths.name);
            return actual;
        });
    }
}

void radix(bool timed, id n) {
    using slot = wi::radix_slot<id, 32>;
    std::vector<wi::radix_key<32>> keys(n);
    std::vector<id> records(n);
    std::vector<slot> slots(n ? 2 * n - 1 : 0);
    wi::radix_index<id, 32> index(slots);
    word expected = 0;
    for (id i = 0; i < n; ++i) {
        keys[i].bits = 256;
        boost::endian::store_big_u32(keys[i].data.data() + 28,
                                     static_cast<std::uint32_t>(i) * 2654435761u);
        records[i] = i + 1;
        expected = mix(expected, records[i]);
    }
    auto link = [&](id) {
        for (id i = 0; i < n; ++i)
            check(index.insert(keys[i], records[i]).has_value(), "radix insert");
        check(index.size() == n && index.node_count() == slots.size(), "radix size");
        return index.node_count();
    };
    auto find = [&](id) {
        word actual = 0;
        for (id i = 0; i < n; ++i) {
            auto entry = index.find(keys[i]);
            check(entry == &records[i], "radix identity");
            actual = mix(actual, *entry);
        }
        check(actual == expected, "radix values");
        return actual;
    };
    batch row{"radix_insert", n, n, 0, 0, slots.size() * sizeof(slot), 0, 0};
    measure(timed, row, [&](id) { index.clear(); }, link);
    row.name = "radix_find";
    measure(timed, row, prepared, find);
    row.name = "radix_erase";
    index.clear();
    measure(timed, row, link, [&](id) {
        for (auto const& key : keys)
            check(index.erase(key), row.name);
        check(index.empty() && index.node_count() == 0, row.name);
        return index.size();
    });
}

using digest = std::array<std::uint8_t, 32>;
using table = wi::dense_tree<digest>;

digest oracle(std::vector<digest> row) {
    for (auto size = row.size(); size > 1; size /= 2) {
        for (id i = 0; i < size / 2; ++i) {
            auto next = digest_api::sha256({row[2 * i], row[2 * i + 1]});
            check(next.has_value(), "row digest");
            row[i] = *next;
        }
    }
    return row.front();
}

struct pair_state {
    std::array<digest, 2> children{};
    id count = 0;
};

void commitments(bool timed, id n) {
    id width = std::bit_ceil(n), depth = std::bit_width(width);
    wi::perfect_tree shape(width);
    auto target = n / 2;
    std::vector<digest> inputs(width);
    for (id i = 0; i < n; ++i)
        boost::endian::store_little_u64(inputs[i].data(), i + 1);
    std::array<digest, 2> expected{};
    for (id phase = 0; phase < 2; ++phase) {
        inputs[target].back() = static_cast<std::uint8_t>(phase);
        expected[phase] = oracle(inputs);
    }
    auto prepare = [&](id phase) { inputs[target].back() = static_cast<std::uint8_t>(phase); };
    std::vector<wi::dense_slot<digest>> slots(shape.size());
    auto tree = table::bind(n, slots);
    check(tree.has_value(), "bind");
    auto storage = slots.size() * sizeof(slots.front());
    id calls = 0;
    auto parent = [&](id, digest const& left, digest const& right) {
        ++calls;
        return digest_api::sha256({left, right});
    };
    for (bool point : {false, true}) {
        auto hashes = point ? depth - 1 : width - 1;
        batch row{point ? "dense_point" : "dense_rebuild",
                  n,
                  1,
                  2 * hashes + 1,
                  2 * hashes,
                  storage,
                  0,
                  depth,
                  0,
                  hashes};
        measure(timed, row, prepare, [&](id phase) {
            calls = 0;
            if (point) {
                check(tree->update_leaf(target, inputs[target]).has_value(), row.name);
            } else {
                for (id i = 0; i < n; ++i)
                    check(tree->update_leaf(i, inputs[i]).has_value(), row.name);
                for (id i = n; i < width; ++i)
                    check(tree->set_padding(i, inputs[i]).has_value(), row.name);
            }
            check(tree->recompute_dirty(parent).has_value() && calls == hashes && tree->root() &&
                      *tree->root() == expected[phase],
                  row.name);
            return boost::endian::load_little_u64(tree->root()->data());
        });
    }
    auto cache = tree->view();
    std::vector<wi::fold_frame<id, pair_state>> stack(depth);
    for (bool prune : {false, true}) {
        auto hashes = prune ? depth - 1 : width - 1;
        batch row{prune ? "fold_pruned" : "fold_complete",
                  n,
                  1,
                  2 * hashes + 1,
                  2 * hashes,
                  prune ? storage : 0,
                  depth * sizeof(stack.front()),
                  depth,
                  0,
                  hashes};
        measure(timed, row, prepare, [&](id phase) {
            calls = 0;
            id emitted = 0;
            auto children = [&](id at, id ordinal) -> result<std::optional<id>> {
                if (ordinal > 1 || !(at % 2))
                    return std::nullopt;
                if (prune) {
                    // The changed in-order position lies inside this node's interval.
                    auto radius = id{1} << std::countr_one(at);
                    if ((2 * target > at ? 2 * target - at : at - 2 * target) >= radius)
                        return std::nullopt;
                }
                return ordinal ? shape.right(at) : shape.left(at);
            };
            auto start = [](id) -> result<pair_state> { return pair_state{}; };
            auto add = [](pair_state& state, digest&& value) -> result<void> {
                if (state.count == 2)
                    return wi::error::overflow;
                state.children[state.count++] = value;
                return {};
            };
            auto finish = [&](id at, pair_state&& state) -> result<digest> {
                if (state.count == 2)
                    return parent(at, state.children[0], state.children[1]);
                if (!state.count && !(at % 2))
                    return inputs[at / 2];
                if (!state.count && prune && cache.find(at))
                    return *cache.find(at);
                return wi::error::missing_node;
            };
            auto emit = [&](id, digest const&) -> result<void> {
                ++emitted;
                return {};
            };
            auto actual =
                wi::fold_hashes(shape.root(), children, start, add, finish, emit, std::span(stack));
            check(actual == expected[phase] && calls == hashes && emitted == row.vertices,
                  row.name);
            return boost::endian::load_little_u64(actual->data());
        });
    }
}
}  // namespace

int main(int argc, char** argv) {
    bool timed = argc == 2 && std::string_view(argv[1]) == "--measure";
    if (!timed && argc != 1)
        return 2;
    void* (*volatile allocate)(std::size_t) = &::operator new;
    auto baseline = allocation_count;
    ::operator delete(allocate(128));
    check(allocation_count == baseline + 1, "allocation probe");
    check(!wi::perfect_tree(0).valid() && !wi::dense_storage_size(0), "empty geometry");
    if (timed)
        std::cout << "method,n,operations,vertices,edges,table_bytes,scratch_bytes,depth,resumes,"
                     "hashes,checksum0,checksum1,min_ns,median_ns,p95_ns,max_ns,ns_per_operation,"
                     "vertices_per_second,edges_per_second,hash_bytes_per_second,new_calls,"
                     "peak_new_bytes,samples_ns\n";
    for (id n : {0,   1,   2,    3,    7,    8,    9,    31,   32,   33,    255,
                 256, 257, 1000, 1023, 1024, 1025, 4095, 4096, 4097, 10000, 100000}) {
        radix(timed, n);
        if (n) {
            traversal(timed, n);
            commitments(timed, n);
        }
    }
    if (!timed)
        std::cout << "Verified 22 radix sizes and 21 non-empty navigation and commitment sizes.\n";
}
