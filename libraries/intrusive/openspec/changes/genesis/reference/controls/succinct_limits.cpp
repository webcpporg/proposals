// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/succinct.hpp>

#include <webcpp/intrusive/error.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <new>
#include <span>
#include <string_view>

namespace {
namespace wi = webcpp::intrusive;
using dictionary = wi::basic_succinct_trie_view<std::uint8_t>;
constexpr auto size_limit = std::numeric_limits<std::size_t>::max();
static_assert(size_limit == 4294967295ULL);
constexpr std::size_t key_count = 65536;
constexpr std::size_t key_length = 65536;
constexpr std::size_t scratch_count = 4 * key_count;

bool check_workspace() {
    auto const last_size = wi::succinct_workspace_size(size_limit / 4);
    auto const too_many = wi::succinct_workspace_size((size_limit / 4) + 1);
    return last_size && *last_size == size_limit - 3 && !too_many &&
           too_many.error() == wi::error::overflow;
}

bool check_lengths(bool plain_walk) {
    // Each key owns a different two-byte prefix and borrows the rest of its window.
    // Use static storage for these test arrays to avoid a large wasm stack.
    static std::array<char, (2 * (key_count - 1)) + key_length> key_bytes{};
    static std::array<std::string_view, key_count> input_keys{};
    static std::array<std::uint8_t, key_count> input_records{};
    static std::array<std::size_t, scratch_count + 2> scratch_words{};
    for (std::size_t key_index = 0; key_index < key_count; ++key_index) {
        auto const byte_offset = 2 * key_index;
        key_bytes[byte_offset] = static_cast<char>(key_index >> 8);
        key_bytes[byte_offset + 1] = static_cast<char>(key_index & 255u);
        input_keys[key_index] = std::string_view(key_bytes.data() + byte_offset, key_length);
    }
    auto const required_words = wi::succinct_workspace_size(input_keys.size());
    if (!required_words || *required_words != scratch_count) {
        return false;
    }
    auto const work_space = std::span(scratch_words).subspan(1, scratch_count);
    scratch_words.front() = 17;
    scratch_words.back() = 29;
    std::array<std::size_t, 1> tiny_offsets{41};
    wi::succinct_storage const tiny_output{.tail_offsets = tiny_offsets};
    auto const guards_intact = [&] {
        return scratch_words.front() == 17 && scratch_words.back() == 29 && tiny_offsets[0] == 41;
    };
    if (plain_walk) {
        input_keys.back().remove_suffix(1);
        auto const plain_size = wi::succinct_requirements(input_keys, work_space);
        if (plain_size || plain_size.error() != wi::error::overflow || !guards_intact()) {
            return false;
        }
        std::puts("SUC-005-L3 plain bytes=4294967295 topology=overflow guards=intact");
        return true;
    }

    auto const over_size = wi::succinct_requirements(input_keys, work_space, true);
    auto const over_build = dictionary::build(input_keys, input_records, tiny_output, work_space);
    if (over_size || over_size.error() != wi::error::overflow || over_build ||
        over_build.error() != wi::error::overflow || !guards_intact()) {
        return false;
    }
    std::puts("SUC-005-L1 compact bytes=4294967296 plan=overflow build=overflow guards=intact");

    input_keys.back().remove_suffix(1);
    auto const exact_size = wi::succinct_requirements(input_keys, work_space, true);
    if (!exact_size || exact_size->labels != 65792 || exact_size->records != key_count ||
        exact_size->tails != 4294836223ULL || exact_size->tail_offsets != key_count + 1 ||
        exact_size->topology_words != 2057 || exact_size->terminal_words != 1029) {
        return false;
    }
    auto const short_build = dictionary::build(input_keys, input_records, tiny_output, work_space);
    if (short_build || short_build.error() != wi::error::insufficient_capacity ||
        !guards_intact()) {
        return false;
    }
    std::printf(
        "SUC-005-L2 compact bytes=4294967295 labels=%zu tails=%zu "
        "build=insufficient_capacity guards=intact\n",
        exact_size->labels, exact_size->tails);
    return true;
}

bool check_labels() {
    // Reserve real byte objects, without value-initializing a two-GiB table.
    // Both bind calls reject the table on extents before any label is read.
    constexpr std::size_t label_count = size_limit / 2;
    std::unique_ptr<std::uint8_t[]> label_data(new (std::nothrow) std::uint8_t[label_count]);
    if (!label_data) {
        std::fputs("Unable to allocate the optional label array.\n", stderr);
        return false;
    }
    std::span<std::uint8_t> const labels(label_data.get(), label_count);
    labels.front() = 7;
    labels.back() = 19;
    auto const too_large = dictionary::bind({}, {.labels = labels}, {});
    auto const no_topology = dictionary::bind({}, {.labels = labels.first(label_count - 1)}, {});
    if (too_large || too_large.error() != wi::error::overflow || no_topology ||
        no_topology.error() != wi::error::invalid_state || labels.front() != 7 ||
        labels.back() != 19) {
        return false;
    }
    std::printf("SUC-005-L4 labels=%zu bind=overflow shorter=invalid_state guards=intact\n",
                labels.size());
    return true;
}
}  // namespace

int main(int arg_count, char** arg_values) {
    if (arg_count == 2 && std::string_view(arg_values[1]) == "--plain") {
        return check_lengths(true) ? 0 : 1;
    }
    if (arg_count == 2 && std::string_view(arg_values[1]) == "--labels") {
        return check_labels() ? 0 : 1;
    }
    if (arg_count != 1 || !check_lengths(false) || !check_workspace()) {
        return 1;
    }
    std::puts("SUC-005-L5 scratch(1073741823)=4294967292 scratch(1073741824)=overflow");
    return 0;
}
