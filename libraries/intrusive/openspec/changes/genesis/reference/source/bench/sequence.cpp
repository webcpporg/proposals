// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Native comparison on an ordered stream of BEP 52 commitments.
// The caller allocates before timing. Both paths generate the input inside the timed section.
#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/frontier.hpp>

#include <boost/endian/conversion.hpp>
#include <boost/system/result.hpp>
#include "../example/intrusive/examples/torrent/fixture.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
namespace bt = example::torrent;
using boost::system::result;
using example::digest;

digest input_at(std::size_t index) {
    digest value{};
    boost::endian::store_little_u64(value.data(), static_cast<std::uint64_t>(index) + 1);
    return value;
}

result<digest> reduce_rows(std::span<digest> row) {
    for (std::size_t i = 0; i < row.size(); ++i) {
        row[i] = input_at(i);
    }
    std::size_t width = row.size();
    std::size_t level = 0;
    while (width > 1) {
        for (std::size_t pair = 0; pair < width / 2; ++pair) {
            auto value = bt::parent(level, row[2 * pair], row[(2 * pair) + 1]);
            if (!value) {
                return value.error();
            }
            row[pair] = *value;
        }
        if ((width % 2) != 0u) {
            auto last = bt::pad_right{0}(level, row[width - 1]);
            if (!last) {
                return last.error();
            }
            row[width / 2] = *last;
        }
        width = (width / 2) + (width % 2);
        ++level;
    }
    return row.front();
}

template <class Runner>
bool measure(std::string_view method, std::size_t n, std::size_t workspace, digest const& expected,
             Runner run) {
    using clock = std::chrono::steady_clock;
    auto warmup = run();
    if (!warmup || *warmup != expected) {
        return false;
    }
    std::array<std::int64_t, 21> times{};
    auto const count = n <= 10000 ? times.size() : std::size_t{5};
    for (std::size_t i = 0; i < count; ++i) {
        auto const start = clock::now();
        auto actual = run();
        auto const stop = clock::now();
        if (!actual || *actual != expected) {
            return false;
        }
        times[i] = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
    }
    auto sorted = times;
    std::ranges::sort(std::span(sorted).first(count));
    auto const median = sorted[count / 2];
    if (median <= 0) {
        return false;
    }
    double const rate = 1e9 * static_cast<double>(n) / static_cast<double>(median);
    std::cout << "BEP52," << method << ",Hash2,native," << n << ',' << workspace << ',' << count
              << ',' << sorted[0] << ',' << median << ',' << sorted[((95 * count) - 1) / 100] << ','
              << sorted[count - 1] << ',' << rate << ',' << rate * 32 / 1048576 << ',';
    for (std::size_t i = 0; i < count; ++i) {
        std::cout << (i ? " " : "") << times[i];
    }
    std::cout << '\n';
    return true;
}

bool compare(std::size_t count, bool timed) {
    std::vector<digest> temporary(count);
    std::array<std::optional<digest>, 21> slots{};
    wi::frontier<digest> peaks(slots);
    auto const rows = [&] { return reduce_rows(temporary); };
    auto const stream = [&] {
        auto leaves = std::views::iota(std::size_t{}, count) | std::views::transform(input_at);
        return wi::compute_root(leaves, peaks, bt::parent, bt::pad_right{0}, bt::no_root);
    };
    auto oracle = rows();
    auto actual = stream();
    if (!oracle || !actual || *actual != *oracle || peaks.leaf_count() != count) {
        return false;
    }
    if (!timed) {
        return true;
    }
    return measure("row", count, temporary.size() * sizeof(digest), *oracle, rows) &&
           measure("frontier", count, sizeof(slots) + sizeof(peaks), *oracle, stream);
}

int run_benchmark(std::span<char*> arguments) {
    bool const timed = arguments.size() == 2 && std::string_view(arguments[1]) == "--measure";
    if (!timed && arguments.size() != 1) {
        return 2;
    }
    if (timed) {
        std::cout << "profile,algorithm,backend,target,leaves,workspace_bytes,iterations,min_ns,"
                     "median_ns,p95_ns,max_ns,leaves_per_second,MiB_per_second,samples_ns\n";
    }
    for (std::size_t const n : {1u, 10u, 100u, 1000u, 5000u, 10000u, 50000u, 100000u, 1000000u}) {
        if (!timed && n > 1000) {
            break;
        }
        if (!compare(n, timed)) {
            return 1;
        }
    }
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_benchmark(std::span<char*>{argv, static_cast<std::size_t>(argc)});
    } catch (...) {
        return std::fputs("Unexpected exception in sequence benchmark\n", stderr) == EOF ? 3 : 1;
    }
#else
    return run_benchmark(std::span<char*>{argv, static_cast<std::size_t>(argc)});
#endif
}
