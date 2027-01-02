// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Taproot Assets sparse commitments, branch rules and compressed proofs. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_MSSMT_TREE_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_MSSMT_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/support/digest.hpp>
#include <webcpp/intrusive/algorithm/sparse.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>

namespace webcpp::intrusive::examples::mssmt {
namespace wi = webcpp::intrusive;
using boost::system::result;
/// A 256-bit key. Descend from the root using each byte's low bit first.
using key = std::array<std::uint8_t, 32>;

// tag::sum[]
/// A complete node commitment. Both fields participate in equality.
struct sum {
    support::digest_type digest{};  ///< SHA-256 digest in byte order.
    std::uint64_t total{};          ///< Checked sum of leaf amounts in this subtree.
    bool operator==(sum const&) const = default;
};

/// Canonical empty commitments indexed from an empty leaf to the root.
using empty_chain = std::array<sum, 257>;

/// Read the caller's immutable empty chain for the lifetime of the binding.
struct zero_table {
    empty_chain const* values{};  ///< Populate the referenced table with fill first.

    [[nodiscard]] result<sum> operator()(std::size_t node_height) const {
        if (values == nullptr || node_height >= values->size()) {
            return wi::error::invalid_parameters;
        }
        return (*values)[node_height];
    }
};

// end::sum[]
/// A complete authentication path, leaf sibling first.
using proof = std::array<sum, 256>;

/// Encode the amount in network byte order.
[[nodiscard]] constexpr auto big_endian(std::uint64_t node_sum) noexcept {
    std::array<std::uint8_t, 8> output_bytes{};
    for (auto byte_index = output_bytes.size(); byte_index > 0;) {
        output_bytes[--byte_index] = static_cast<std::uint8_t>(node_sum);
        node_sum >>= 8u;
    }
    return output_bytes;
}

/// Commit to the exact payload bytes followed by the eight-byte sum.
// tag::leaf[]
[[nodiscard]] inline result<sum> leaf_bytes(std::span<std::uint8_t const> leaf_payload,
                                            std::uint64_t leaf_sum) {
    auto hash_result = support::sha256({leaf_payload, big_endian(leaf_sum)});
    if (!hash_result) {
        return hash_result.error();
    }
    return sum{.digest = *hash_result, .total = leaf_sum};
}

// end::leaf[]

/// Commit to the bytes of a text field without a terminating null.
[[nodiscard]] inline result<sum> leaf(std::string_view leaf_text, std::uint64_t leaf_sum) {
    return leaf_bytes({reinterpret_cast<std::uint8_t const*>(leaf_text.data()), leaf_text.size()},
                      leaf_sum);
}

// tag::branch[]
/// Combine two child commitments, checking the sum before hashing.
///
/// V0 hashes the two digests and aggregate sum. V1 hashes each child's
/// digest and sum in order, retaining V0 empties at every height.
struct branch {
    empty_chain const* values{};  ///< Borrowed canonical values required by V1.
    bool version_one{};           ///< Use V1 child fields when true.

    [[nodiscard]] result<sum> operator()(std::size_t parent_height, sum const& left_child,
                                         sum const& right_child) const {
        if (parent_height == 0 || parent_height > 256) {
            return wi::error::invalid_parameters;
        }
        if (right_child.total > std::numeric_limits<std::uint64_t>::max() - left_child.total) {
            return wi::error::overflow;
        }
        auto const node_sum = left_child.total + right_child.total;
        if (version_one) {
            if (values == nullptr) {
                return wi::error::invalid_parameters;
            }
            auto const& empty_child = (*values)[parent_height - 1];
            if (node_sum == 0 && left_child == empty_child && right_child == empty_child) {
                return (*values)[parent_height];
            }
        }
        auto hash_result =
            version_one
                ? support::sha256({
                      left_child.digest,
                      big_endian(left_child.total),
                      right_child.digest,
                      big_endian(right_child.total),
                  })
                : support::sha256({left_child.digest, right_child.digest, big_endian(node_sum)});
        if (!hash_result) {
            return hash_result.error();
        }
        return sum{.digest = *hash_result, .total = node_sum};
    }
};

// end::branch[]

/// Build the 257 empty commitments shared by V0 and V1.
/// Discard the table on failure and keep it unchanged while in use.
[[nodiscard]] inline result<void> fill(empty_chain& empty_values) {
    auto empty_leaf = leaf_bytes({}, 0);
    if (!empty_leaf) {
        return empty_leaf.error();
    }
    empty_values[0] = *empty_leaf;
    branch const version_zero{.values = nullptr, .version_one = false};
    for (std::size_t node_height = 1; node_height < empty_values.size(); ++node_height) {
        auto const& child_value = empty_values[node_height - 1];
        auto next_value = version_zero(node_height, child_value, child_value);
        if (!next_value) {
            return next_value.error();
        }
        empty_values[node_height] = *next_value;
    }
    return {};
}

/// A binary trie borrowing an arena of materialized positions.
// tag::tree[]
using tree = wi::sparse_tree<sum, wi::sparse_empty<zero_table>, wi::sparse_parent<branch>>;
// end::tree[]

/// Format the public digest for display. The returned string can allocate.
[[nodiscard]] inline std::string hex(sum const& node_value) {
    constexpr std::string_view hex_digits = "0123456789abcdef";
    std::string output_text;
    for (auto const input_byte : node_value.digest) {
        output_text += hex_digits[input_byte >> 4u];
        output_text += hex_digits[input_byte & 15u];
    }
    return output_text;
}

/// Fixed-capacity wire representation of a compressed proof.
struct packet {
    std::array<std::uint8_t, 2 + (256 * 40) + 32> data{};  ///< Count, explicit nodes, bitmap.
    std::size_t length{};                                  ///< Number of initialized wire bytes.

    /// Borrow the written prefix while this packet is live and unchanged.
    /// Keep length within the capacity of data.

    [[nodiscard]] std::span<std::uint8_t const> bytes() const& {
        return std::span(data).first(length);
    }

    [[nodiscard]] auto bytes() const&& = delete;
};

/// Encode explicit siblings and one low-bit-first omission flag per height.
[[nodiscard]] inline result<packet> encode(proof const& path_nodes, zero_table empty_at) {
    proof explicit_nodes{};
    key empty_bits{};
    auto node_count =
        wi::compress_sparse_proof<256, sum>(path_nodes, explicit_nodes, empty_bits, empty_at);
    if (!node_count) {
        return node_count.error();
    }
    packet output_bytes{};
    output_bytes.data[0] = static_cast<std::uint8_t>(*node_count >> 8u);
    output_bytes.data[1] = static_cast<std::uint8_t>(*node_count);
    auto* output_it = output_bytes.data.data() + 2;
    for (auto const& node_value : std::span(explicit_nodes).first(*node_count)) {
        output_it = std::ranges::copy(node_value.digest, output_it).out;
        output_it = std::ranges::copy(big_endian(node_value.total), output_it).out;
    }
    std::ranges::copy(empty_bits, output_it);
    output_bytes.length = 2 + (*node_count * 40) + 32;
    return output_bytes;
}

/// Expand an exact compressed packet. Discard the output on error.
/// Verify the reconstructed proof against a trusted anchor separately.
[[nodiscard]] inline result<void> decode(std::span<std::uint8_t const> input_bytes,
                                         proof& path_nodes, zero_table empty_at) {
    if (input_bytes.size() < 34) {
        return wi::error::invalid_parameters;
    }
    std::size_t const node_count = (256u * input_bytes[0]) + input_bytes[1];
    if (node_count > 256 || input_bytes.size() != 34 + (40 * node_count)) {
        return wi::error::invalid_parameters;
    }
    proof explicit_nodes{};
    auto explicit_values = std::span(explicit_nodes).first(node_count);
    auto input_cursor = input_bytes.subspan(2);
    for (auto& node_value : explicit_values) {
        std::ranges::copy(input_cursor.first(32), node_value.digest.begin());
        for (auto const input_byte : input_cursor.subspan(32, 8)) {
            node_value.total = (node_value.total << 8u) | input_byte;
        }
        input_cursor = input_cursor.subspan(40);
    }
    return wi::expand_sparse_proof<256, sum>(explicit_values, input_cursor, path_nodes, empty_at);
}
}  // namespace webcpp::intrusive::examples::mssmt
#endif
