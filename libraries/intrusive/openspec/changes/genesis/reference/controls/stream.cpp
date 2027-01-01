// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/frontier.hpp>

#include <intrusive/examples/torrent/fixture.hpp>

#include <array>
#include <boost/endian/conversion.hpp>
#include <boost/system/result.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace wi = webcpp::intrusive;
namespace bt = example::torrent;
using boost::system::result;
using example::digest;

// Prepopulate all consumers from the same input, outside every measured interval.
struct block_rules {
    using value_type = digest;

    static result<digest> parent(std::size_t h, digest const& l, digest const& r) {
        return bt::parent(h, l, r);
    }

    static result<digest> unpaired(std::size_t h, digest const& child) {
        return bt::pad_right{0}(h, child);
    }

    static result<digest> empty_root() { return bt::no_root(); }
};

struct streams {
    std::span<digest const> inputs;
    std::array<std::optional<digest>, 21> external{};
    wi::frontier<digest> peaks{external};

    std::array<std::optional<digest>, 21> bound_slots{};
    wi::basic_frontier<digest, block_rules, std::size_t> bound{bound_slots};

    result<digest> separate() {
        peaks.clear();
        if (auto update = wi::append_range(peaks, inputs, bt::parent); !update)
            return update.error();
        return wi::root(peaks, bt::parent, bt::pad_right{0}, bt::no_root);
    }

    result<digest> members() {
        bound.clear();
        if (auto update = bound.append_range(inputs); !update)
            return update.error();
        return bound.root();
    }

    result<digest> current() {
        return wi::compute_root(inputs, peaks, bt::parent, bt::pad_right{0}, bt::no_root);
    }
};

std::string hex_bytes(digest const& bytes) {
    constexpr std::string_view alphabet = "0123456789abcdef";
    std::string text;
    for (auto byte : bytes) {
        text.push_back(alphabet[byte >> 4]);
        text.push_back(alphabet[byte & 15]);
    }
    return text;
}

bool exercise(std::size_t count, std::string const& anchor, bool timed) {
    using clock = std::chrono::steady_clock;
    std::vector<digest> data(count);
    for (std::size_t index = 0; index < count; ++index)
        boost::endian::store_little_u64(data[index].data(), static_cast<std::uint64_t>(index) + 1);
    streams client{data};
    constexpr std::array runs{&streams::separate, &streams::members, &streams::current};
    constexpr std::array names{"free", "members", "compute_root"};
    // Check every digest against the row oracle before timing and after each trial.
    for (auto operation : runs) {
        auto answer = (client.*operation)();
        if (!answer || hex_bytes(*answer) != anchor)
            return false;
    }
    if (!timed || count < 65537)
        return true;
    // Every consumer runs equally often in each of the three positions.
    int const trials = count == 1000000 ? 9 : 21;
    for (int trial = 0; trial < trials; ++trial) {
        for (std::size_t offset = 0; offset < runs.size(); ++offset) {
            std::size_t which = (static_cast<std::size_t>(trial) + offset) % runs.size();
            auto begin = clock::now();
            auto answer = (client.*runs[which])();
            auto end = clock::now();
            if (!answer || hex_bytes(*answer) != anchor)
                return false;
            std::cout << count << ',' << trial << ',' << offset << ',' << names[which] << ','
                      << std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count()
                      << ',' << anchor << '\n';
        }
    }
    return true;
}
}  // namespace

int main(int argc, char** argv) {
    bool const timed = argc == 2 && std::string_view(argv[1]) == "--measure";
    if (argc != 1 && !timed)
        return 2;
    if (timed)
        std::cout << "count,trial,order,consumer,elapsed_ns,root\n";
    for (std::size_t expected : {1u, 3u, 17u, 65537u, 1000000u}) {
        std::size_t count{};
        std::string anchor;
        if (!(std::cin >> count >> anchor) || count != expected || !exercise(count, anchor, timed))
            return 1;
    }
    std::string extra;
    return std::cin >> extra || !std::cin.eof() ? 1 : 0;
}
