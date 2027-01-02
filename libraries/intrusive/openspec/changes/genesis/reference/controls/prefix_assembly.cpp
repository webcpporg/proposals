// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/radix_tree.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>

namespace wi = webcpp::intrusive;
using link_type = std::uint16_t;
using label = wi::radix_key<32>;
using node = wi::radix_slot<int, 32, link_type>;
using rows = wi::radix_aos<int, 32, link_type>;
using columns = wi::radix_soa<int, 32, link_type>;
using index_type = wi::basic_radix_tree<int, 32, wi::storage<rows>>;
using bytes = std::array<std::uint8_t, 32>;
constexpr link_type no_link = std::numeric_limits<link_type>::max();

struct direct {
    std::span<node> slots;
    link_type root;
};

static unsigned bit_at(bytes const& key_bytes, std::size_t bit_id) {
    return (key_bytes[bit_id / 8] >> (7 - bit_id % 8)) & 1u;
}

[[maybe_unused]] static std::size_t raw_length(bytes const& left_key, bytes const& right_key,
                                               std::size_t start_bit, std::size_t end_bit) {
    while (start_bit % 8 == 0 && end_bit - start_bit >= 8) {
        auto byte_id = start_bit / 8;
        auto difference = static_cast<std::uint8_t>(left_key[byte_id] ^ right_key[byte_id]);
        if (difference != 0)
            return start_bit + std::countl_zero(difference);
        start_bit += 8;
    }
    while (start_bit < end_bit && bit_at(left_key, start_bit) == bit_at(right_key, start_bit))
        ++start_bit;
    return start_bit;
}

#ifdef WEBCPP_TEST_DIRECT
namespace raw_control {
extern "C" {
#else
namespace raw_control {
#endif
link_type child_link(rows const& node_store, link_type parent_id, bool side_id) {
    return node_store.slots[parent_id].links[side_id];
}

link_type read_index(columns const& node_store, link_type parent_id, bool side_id) {
    return node_store.links[parent_id][side_id];
}

std::size_t compare_prefix(bytes const& left_key, bytes const& right_key) {
    return raw_length(left_key, right_key, 0, 256);
}

int const* lookup_radix(direct const& tree_ref, label const& query_key) {
    if (query_key.bits > 256)
        return nullptr;
    std::size_t known_bits = 0;
    for (auto slot_id = tree_ref.root; slot_id != no_link;) {
        auto const& node_slot = tree_ref.slots[slot_id];
        known_bits = raw_length(node_slot.prefix.data, query_key.data, known_bits,
                                (std::min)(query_key.bits, node_slot.prefix.bits));
        if (known_bits != node_slot.prefix.bits)
            return nullptr;
        if (known_bits == query_key.bits)
            return node_slot.record;
        slot_id = node_slot.links[bit_at(query_key.data, known_bits)];
    }
    return nullptr;
}
#ifdef WEBCPP_TEST_DIRECT
}
#endif
}
#if !defined(WEBCPP_TEST_DIRECT)
namespace configured {
#if !defined(WEBCPP_TEST_DRIVER)
extern "C" {
#endif
link_type child_link(rows const& node_store, link_type parent_id, bool side_id) {
    return wi::trees::layout_traits<wi::compressed_layout>::child(
        wi::trees::storage_traits<rows>::at(node_store, parent_id).links, side_id);
}

link_type read_index(columns const& node_store, link_type parent_id, bool side_id) {
    return wi::trees::layout_traits<wi::compressed_layout>::child(
        wi::trees::storage_traits<columns>::at(node_store, parent_id).links, side_id);
}

std::size_t compare_prefix(bytes const& left_key, bytes const& right_key) {
    auto match_count = wi::common_prefix_length(left_key, right_key);
    return match_count ? *match_count : 257u;
}

int const* lookup_radix(index_type const& tree_ref, label const& query_key) {
    return wi::find(tree_ref, query_key);
}
#if !defined(WEBCPP_TEST_DRIVER)
}
#endif
}  // namespace configured
#endif
#ifdef WEBCPP_TEST_DRIVER
static std::size_t bitwise(bytes const& left_key, bytes const& right_key) {
    std::size_t bit_id = 0;
    while (bit_id < 256 && bit_at(left_key, bit_id) == bit_at(right_key, bit_id))
        ++bit_id;
    return bit_id;
}

static std::size_t wordwise(bytes const& left_key, bytes const& right_key) {
    for (std::size_t byte_id = 0; byte_id < 32; byte_id += 8) {
        std::uint64_t left_word, right_word;
        std::memcpy(&left_word, left_key.data() + byte_id, 8);
        std::memcpy(&right_word, right_key.data() + byte_id, 8);
        auto different_bits = left_word ^ right_word;
        if (different_bits != 0) {
            if constexpr (std::endian::native == std::endian::little)
                different_bits = std::byteswap(different_bits);
            return byte_id * 8 + std::countl_zero(different_bits);
        }
    }
    return 256;
}

int main() {
    std::array<node, 517> node_slots{};
    rows node_store{node_slots};
    std::array<label, 257> queries{};
    std::array<int, 257> values{};
    index_type word_index{node_store};
    int default_value = -1;
    if (!word_index.insert({}, default_value))
        return 1;
    direct manual_tree{node_slots, 0};
    bytes test_key{};
    for (std::size_t match_id = 0; match_id <= 256; ++match_id) {
        auto& query_key = queries[match_id];
        query_key.bits = 256;
        if (match_id < 256)
            query_key.data[match_id / 8] = static_cast<std::uint8_t>(128u >> (match_id % 8));
        if (!word_index.insert(query_key, values[match_id]))
            return 1;
        if (configured::compare_prefix(test_key, query_key.data) != match_id ||
            raw_control::compare_prefix(test_key, query_key.data) != match_id ||
            bitwise(test_key, query_key.data) != match_id ||
            wordwise(test_key, query_key.data) != match_id)
            return 1;
    }
    std::array<std::array<link_type, 2>, 517> child_links{};
    std::array<label, 517> key_slots{};
    std::array<int*, 517> record_slots{};
    columns node_columns{key_slots, child_links, record_slots};
    for (link_type slot_id = 0; slot_id < word_index.node_count(); ++slot_id) {
        child_links[slot_id] = node_slots[slot_id].links;
        for (auto side_id : {false, true}) {
            if (raw_control::child_link(node_store, slot_id, side_id) !=
                    configured::child_link(node_store, slot_id, side_id) ||
                raw_control::read_index(node_columns, slot_id, side_id) !=
                    configured::read_index(node_columns, slot_id, side_id))
                return 1;
        }
    }
    for (auto const& query_key : queries) {
        for (auto bit_count : {0u, 7u, 255u, 256u, 257u}) {
            auto input_key = query_key;
            input_key.bits = bit_count;
            if (raw_control::lookup_radix(manual_tree, input_key) !=
                configured::lookup_radix(word_index, input_key))
                return 1;
        }
    }
    std::puts("operation,sample,queries,ns_total,checksum");
    for (unsigned sample_id = 0; sample_id < 12; ++sample_id) {
        auto measure = [&](char const* operation_name, auto operation_fn) {
            std::size_t check_sum = 0;
            auto start_time = std::chrono::steady_clock::now();
            for (unsigned pass_id = 0; pass_id < 100; ++pass_id) {
                test_key[31] = static_cast<std::uint8_t>(pass_id);
                for (auto const& query_key : queries)
                    check_sum += operation_fn(test_key, query_key.data);
            }
            auto elapsed_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                  std::chrono::steady_clock::now() - start_time)
                                  .count();
            if (sample_id)
                std::printf("%s,%u,25700,%lld,%zu\n", operation_name, sample_id,
                            static_cast<long long>(elapsed_ns), check_sum);
        };
        for (unsigned step_id = 0; step_id < 4; ++step_id) {
            switch ((sample_id + step_id) % 4) {
                case 0: measure("bit", bitwise); break;
                case 1: measure("byte", raw_control::compare_prefix); break;
                case 2: measure("word", wordwise); break;
                default: measure("configured", configured::compare_prefix); break;
            }
        }
    }
}
#endif
