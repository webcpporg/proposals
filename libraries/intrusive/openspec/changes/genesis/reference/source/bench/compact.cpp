// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <intrusive/examples/mssmt/tree.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/compressed_sparse_tree.hpp>
#include <webcpp/intrusive/sparse.hpp>
#include <webcpp/intrusive/trees/traits.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
using namespace webcpp::intrusive::examples::mssmt;

void check(bool ok) {
    if (!ok) {
        std::abort();
    }
}

struct counted_branch {
    branch callback;
    std::size_t* calls;

    boost::system::result<sum> operator()(std::size_t height, sum const& lhs,
                                          sum const& rhs) const {
        ++*calls;
        return callback(height, lhs, rhs);
    }
};

counted_branch count_parents(empty_chain const& table, std::size_t& calls) {
    return {
        .callback = {.values = &table, .version_one = false},
        .calls = &calls,
    };
}

struct request {
    key address{};
    proof siblings{};
    std::size_t omitted{};
};

struct fixture {
    std::vector<key> keys;
    std::vector<sum> values;
    std::vector<request> members;
    std::vector<request> tail;
    std::vector<request> vacant;
    sum trusted{};
};

void parse(std::string const& text, std::span<std::uint8_t> bytes) {
    check(text.size() == 2 * bytes.size());
    const auto* ptr = text.data();
    for (auto& byte : bytes) {
        auto [stop, error_value] = std::from_chars(ptr, ptr + 2, byte, 16);
        check(error_value == std::errc{} && stop == ptr + 2);
        ptr += 2;
    }
}

fixture load(bool timed, zero_table zeros) {
    fixture data;
    if (!timed) {
        data.keys = {key{}, key{1}};
        data.values = {*leaf("left", 3), *leaf("right", 5)};
        data.trusted.total = 8;
        parse("0b37c4a105f9d928c87dfbe9f1329b4e7d41746fe956dfdb33cedce26348dd42",
              data.trusted.digest);
        return data;
    }
    std::size_t n{};
    std::string address;
    std::string payload;
    check(static_cast<bool>(std::cin >> n >> address >> data.trusted.total) && n == 10000);
    parse(address, data.trusted.digest);
    data.keys.resize(n);
    for (auto& key_value : data.keys) {
        std::uint64_t amount{};
        check(static_cast<bool>(std::cin >> address >> payload >> amount));
        parse(address, key_value);
        if (payload == "-") {
            payload.clear();
        }
        std::vector<std::uint8_t> raw(payload.size() / 2);
        parse(payload, raw);
        auto entry = leaf_bytes(raw, amount);
        check(entry.has_value());
        data.values.push_back(*entry);
    }
    for (std::size_t i = 0; i < 1010; ++i) {
        request current;
        check(static_cast<bool>(std::cin >> address >> payload));
        parse(address, current.address);
        std::vector<std::uint8_t> wire(payload.size() / 2);
        parse(payload, wire);
        check(decode(wire, current.siblings, zeros).has_value());
        if (i < 1000) {
            data.members.push_back(current);
        } else {
            check(static_cast<bool>(std::cin >> current.omitted));
            ((current.omitted != 0u) ? data.tail : data.vacant).push_back(current);
        }
    }
    check(data.tail.size() == 7 && data.vacant.size() == 3 && !(std::cin >> payload));
    return data;
}

using clock_type = std::chrono::steady_clock;

double elapsed(clock_type::time_point start) {
    return std::chrono::duration<double, std::nano>(clock_type::now() - start).count();
}

struct report {
    char const* layout;
    std::size_t width;
    std::size_t stride;
    std::size_t alignment;
    std::size_t checkpoint_bytes{};
    std::size_t reserved{};
    std::size_t interval{};
};

template <class Model>
void check_queries(sum const& trusted, empty_chain const& table, std::span<request const> queries,
                   bool hit, Model& model, proof& output, std::size_t interval,
                   std::size_t& calls) {
    for (auto const& query : queries) {
        calls = 0;
        check(model.prove(query.address, output) == hit && output == query.siblings);
        if constexpr (requires { model.checkpoint_count(); }) {
            if (interval != 0) {
                check(calls < interval);
            }
            if (query.omitted != 0) {
                check(calls == (interval != 0 ? query.omitted % interval : query.omitted));
            }
        }
        auto const stored = model.at(query.address);
        check(stored.has_value());
        wi::lsb_path<256> const order;
        branch const parent{.values = &table, .version_one = false};
        zero_table const zeros{&table};
        auto const valid = hit ? wi::verify_sparse_inclusion<256>(trusted, query.address, *stored,
                                                                  output, order, zeros, parent)
                               : wi::verify_sparse_absence<256>(trusted, query.address, output,
                                                                order, zeros, parent);
        check(valid.has_value() && *valid);
    }
}

std::uint64_t verify_absences(fixture const& data, empty_chain const& table, std::size_t& calls) {
    for (auto const& query : data.tail) {
        auto const valid = wi::verify_sparse_absence<256>(
            data.trusted, query.address, query.siblings, wi::lsb_path<256>{}, zero_table{&table},
            count_parents(table, calls));
        check(valid.has_value() && *valid);
    }
    return data.trusted.total;
}

// Keep every timed output observable and check the result outside the timed loop.
template <class Model>
void exercise(fixture const& data, empty_chain const& table, report spec, Model& model,
              std::size_t& calls, typename Model::storage_type* shadow = nullptr) {
    std::vector<typename Model::frame_type> work(Model::workspace_size);
    check(model.status().has_value());
    auto const build = [&] {
        for (std::size_t i = 0; i < data.keys.size(); ++i) {
            check(model.insert_or_assign(data.keys[i], data.values[i], work).has_value());
        }
        return model.root()->total;
    };
    check(build() == data.trusted.total && model.root() == data.trusted);
    if (data.keys.size() == 2) {
        return;
    }
    auto const live = model.size();
    std::size_t checkpoints = 0;
    if constexpr (requires { model.checkpoint_count(); }) {
        checkpoints = model.checkpoint_count();
    }
    std::size_t const live_bytes = (live * spec.stride) + (checkpoints * spec.checkpoint_bytes);
    std::size_t const workspace_bytes = work.size() * sizeof(typename Model::frame_type);
    std::size_t cursor = 0;
    auto const emit = [&](char const* operation, std::size_t count, std::size_t samples,
                          auto action, auto reset) {
        std::vector<double> times(samples);
        std::size_t parents = 0;
        std::uint64_t checksum = 0;
        for (std::size_t i = 0; i <= samples; ++i) {
            reset();
            calls = 0;
            auto const start = clock_type::now();
            auto const observed = action();
            double const duration = elapsed(start);
            if (i != 0) {
                times[i - 1] = duration / static_cast<double>(count);
                parents += calls;
                checksum += observed;
            }
            cursor += 37;
        }
        std::ranges::sort(times);
        std::printf(
            "%s,%s,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%.3f,%.3f,%.3f,%llu\n",
            spec.layout, operation, spec.width, spec.interval, live, checkpoints, spec.stride,
            spec.alignment, live_bytes, spec.reserved, workspace_bytes, sizeof(model), samples,
            count, parents, times[samples / 2], samples >= 20 ? times[19] : 0.,
            1.e9 / times[samples / 2], static_cast<unsigned long long>(checksum));
    };
    auto const noop = [] {};
    for (std::size_t i = 0; i < data.keys.size(); ++i) {
        check(model.at(data.keys[i]) == data.values[i]);
    }
    auto const group = [&](std::vector<request> const& queries, bool hit, char const* lookup,
                           char const* generation) {
        proof output{};
        check_queries(data.trusted, table, queries, hit, model, output, spec.interval, calls);
        auto const count = hit ? queries.size() : queries.size() * 8;
        emit(
            lookup, count, 21,
            [&] {
                std::uint64_t checksum = 0;
                for (std::size_t i = 0; i < count; ++i) {
                    auto stored = model.at(queries[(cursor + i) % queries.size()].address);
                    check(stored.has_value());
                    checksum += stored->total + stored->digest[0];
                }
                return checksum;
            },
            noop);
        emit(
            generation, count, 21,
            [&] {
                std::uint64_t checksum = 0;
                for (std::size_t i = 0; i < count; ++i) {
                    auto const& query = queries[(cursor + i) % queries.size()];
                    check(model.prove(query.address, output) == hit);
                    auto const& observed = output[(cursor + i) % 256];
                    checksum += observed.total + observed.digest[0];
                }
                return checksum;
            },
            noop);
        check(output == queries[(cursor - 37 + count - 1) % queries.size()].siblings);
    };
    group(data.members, true, "at_present", "prove_present");
    group(data.tail, false, "at_tail", "prove_tail");
    group(data.vacant, false, "at_vacant", "prove_vacant");
    emit(
        "verify_absence", data.tail.size(), 21, [&] { return verify_absences(data, table, calls); },
        noop);
    emit(
        "replace", 1, 21,
        [&] {
            check(model.insert_or_assign(data.keys[0], data.values[1], work).has_value());
            return model.root()->total;
        },
        [&] { check(model.insert_or_assign(data.keys[0], data.values[0], work).has_value()); });
    emit(
        "remove", 1, 21,
        [&] {
            check(model.erase(data.keys[0], work).has_value());
            return model.root()->total;
        },
        [&] { check(model.insert_or_assign(data.keys[0], data.values[0], work).has_value()); });
    emit(
        "reuse", 1, 21,
        [&] {
            check(model.insert_or_assign(data.keys[0], data.values[0], work).has_value());
            return model.root()->total;
        },
        [&] { check(model.erase(data.keys[0], work).has_value()); });
    check(model.root() == data.trusted);
    if constexpr (requires { typename Model::edit_type; }) {
        std::array<typename Model::edit_type, 2> edits{
            {{data.keys[0], std::nullopt}, {data.keys[0], data.values[0]}},
        };
        emit(
            "batch_two", 1, 21,
            [&] {
                check(model.apply_batch(edits, *shadow, work).has_value());
                return model.root()->total;
            },
            noop);
        check(model.root() == data.trusted);
    }
    emit("construct_per_key", data.keys.size(), 3, build, [&] { model.clear(); });
    check(model.root() == data.trusted && model.size() == live);
    check(std::fflush(stdout) == 0);
}

template <class Index, bool split>
void complete(char const* name, fixture const& data, empty_chain const& table) {
    auto n = *wi::sparse_storage_size<256, Index>(data.keys.size());
    using storage =
        std::conditional_t<split, wi::sparse_soa<sum, Index>, wi::sparse_aos<sum, Index>>;
    using model = wi::sparse_tree<sum, wi::sparse_storage<storage>, wi::sparse_empty<zero_table>,
                                  wi::sparse_parent<counted_branch>>;
    auto const run = [&](storage& store, std::size_t stride, std::size_t alignment) {
        std::size_t calls = 0;
        model tree_state{store, zero_table{&table}, count_parents(table, calls)};
        exercise(data, table, {name, sizeof(Index), stride, alignment, 0, n * stride}, tree_state,
                 calls);
    };
    if constexpr (split) {
        std::vector<std::optional<sum>> values(n);
        std::vector<std::array<Index, 2>> links(n);
        storage store{values, links};
        run(store, sizeof(values[0]) + sizeof(links[0]), alignof(std::optional<sum>));
    } else {
        using slot = wi::sparse_slot<sum, Index>;
        std::vector<slot> records(n);
        storage store{records};
        run(store, sizeof(slot), alignof(slot));
    }
}

template <class Index, class Mode, bool Split, class Cache = wi::no_checkpoints>
void compressed(char const* name, fixture const& data, empty_chain const& table) {
    using storage = std::conditional_t<Split, wi::compressed_sparse_soa<sum, 256, Index>,
                                       wi::compressed_sparse_aos<sum, 256, Index>>;
    using model = wi::basic_compressed_sparse_tree<
        sum, wi::storage<storage>, wi::sparse_empty<zero_table>, wi::sparse_parent<counted_branch>,
        wi::materialization<wi::compressed_commitments<Mode, Cache>>>;
    using checkpoint = wi::compressed_checkpoint<sum>;
    // The known MS-SMT corpus has 14,547 multi-key prefixes plus 10,000 terminals.
    constexpr std::size_t corpus_slots = std::same_as<Mode, wi::terminal_paths> ? 24547u : 19999u;
    std::size_t const count = data.keys.size() == 2 ? 3u : corpus_slots;
    auto needed = wi::compressed_checkpoint_size<256, Cache>(data.keys.size());
    check(needed.has_value());
    std::vector<checkpoint> cache(*needed);
    std::vector<checkpoint> shadow_cache(*needed);
    auto const run = [&](storage& store, storage& shadow, std::size_t stride,
                         std::size_t alignment) {
        std::size_t calls = 0;
        model tree_state{store, zero_table{&table}, count_parents(table, calls)};
        constexpr auto interval = wi::tree_traits<model>::materialization_operations::interval;
        report const spec{
            name,      sizeof(Index),      stride,
            alignment, sizeof(checkpoint), (count * stride) + (*needed * sizeof(checkpoint)),
            interval,
        };
        exercise(data, table, spec, tree_state, calls, &shadow);
        check(tree_state.size() == count);
    };
    if constexpr (Split) {
        using descriptor = storage::descriptor_type;
        std::vector<std::optional<sum>> values(count);
        std::vector<std::optional<sum>> tops(count);
        std::vector<std::optional<sum>> other_values(count);
        std::vector<std::optional<sum>> other_tops(count);
        std::vector<descriptor> links(count);
        std::vector<descriptor> other_links(count);
        storage store{values, tops, links, cache};
        storage shadow{other_values, other_tops, other_links, shadow_cache};
        run(store, shadow, (2 * sizeof(values[0])) + sizeof(descriptor),
            alignof(std::optional<sum>));
    } else {
        using slot = storage::slot_type;
        std::vector<slot> records(count);
        std::vector<slot> backup(count);
        storage store{records, cache};
        storage shadow{backup, shadow_cache};
        run(store, shadow, sizeof(slot), alignof(slot));
    }
}

template <std::size_t K>
void interval(char const* name, fixture const& data, empty_chain const& table) {
    compressed<std::uint16_t, wi::patricia_paths, false, wi::checkpoint_interval<K>>(name, data,
                                                                                     table);
}

int run_benchmark(std::span<char*> arguments) {
    bool const timed = arguments.size() > 1 && std::string_view(arguments[1]) == "--measure";
    empty_chain table{};
    check(fill(table).has_value());
    auto const data = load(timed, {&table});
    if (timed) {
        std::puts(
            "layout,operation,index_bytes,interval,nodes,checkpoints,stride,alignment,live_bytes,"
            "reserved_bytes,workspace_bytes,binding_bytes,samples,requests_per_sample,parent_calls,"
            "median_ns,p95_ns,throughput_per_s,checksum");
    }
    using terminal = wi::terminal_paths;
    using patricia = wi::patricia_paths;
    using i16 = std::uint16_t;
    using i32 = std::uint32_t;
    using run = void (*)(char const*, fixture const&, empty_chain const&);

    struct experiment {
        char const* label;
        run execute;
    };

    std::array trials{
        experiment{.label = "aos_native", .execute = complete<std::size_t, false>},
        experiment{.label = "terminal16", .execute = compressed<i16, terminal, false>},
        experiment{.label = "patricia16", .execute = compressed<i16, patricia, false>},
        experiment{.label = "aos32", .execute = complete<i32, false>},
        experiment{.label = "terminal_soa32", .execute = compressed<i32, terminal, true>},
        experiment{.label = "patricia_soa32", .execute = compressed<i32, patricia, true>},
        experiment{.label = "soa32", .execute = complete<i32, true>},
        experiment{
            .label = "terminal16_k16",
            .execute = compressed<i16, terminal, false, wi::checkpoint_interval<16>>,
        },
        experiment{.label = "patricia16_k16", .execute = interval<16>},
        experiment{.label = "patricia16_k4", .execute = interval<4>},
        experiment{.label = "patricia16_k64", .execute = interval<64>},
        experiment{.label = "patricia16_k8", .execute = interval<8>},
        experiment{.label = "patricia16_k32", .execute = interval<32>},
    };
    if (arguments.size() > 2 && std::string_view(arguments[2]) == "--reverse") {
        std::ranges::reverse(trials);
    }
    for (auto const& trial : trials) {
        trial.execute(trial.label, data, table);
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
