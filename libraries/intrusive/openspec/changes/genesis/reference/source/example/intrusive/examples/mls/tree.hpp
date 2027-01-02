// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** RFC 9420 public tree hashes, resolutions and candidate updates. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_MLS_TREE_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_MLS_TREE_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/support/digest.hpp>
#include <webcpp/intrusive/algorithm/fold_hashes.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/geometry.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

namespace webcpp::intrusive::examples::mls {
/// An application-owned public field or cached digest.
///
/// This example uses vectors for variable-length fields, digests, resolution
/// lists and proposed updates. Their storage can grow dynamically. The Intrusive
/// geometry and fold algorithms borrow their inputs and scratch space.
using bytes = std::vector<std::uint8_t>;
using boost::system::result;
using webcpp::intrusive::error;

/// Encode an MLS variable-length field size. An empty result denotes an invalid size.
[[nodiscard]] inline bytes length(std::size_t field_size) {
    if (field_size >= (1u << 30u)) {
        return {};
    }
    if (field_size < 64) {
        return {static_cast<std::uint8_t>(field_size)};
    }
    bytes encoded_size(field_size < 16384 ? 2 : 4);
    for (auto& byte_value : std::views::reverse(encoded_size)) {
        byte_value = static_cast<std::uint8_t>(field_size & 255u);
        field_size >>= 8u;
    }
    encoded_size.front() |= (encoded_size.size() == 2 ? 64u : 128u);
    return encoded_size;
}

/// Decode exactly one minimal, non-reserved length prefix.
[[nodiscard]] constexpr std::optional<std::size_t> read_length(
    std::span<std::uint8_t const> byte_field) {
    if (byte_field.empty() || byte_field.front() >= 192) {
        return {};
    }
    auto const byte_size = std::size_t{1} << (static_cast<unsigned>(byte_field.front()) >> 6u);
    if (byte_size != byte_field.size()) {
        return {};
    }
    std::size_t field_size = byte_field.front() & 63u;
    for (auto const byte_value : byte_field.subspan(1)) {
        field_size = (field_size * 256) + byte_value;
    }
    if ((byte_size == 2 && field_size < 64) || (byte_size == 4 && field_size < 16384)) {
        return {};
    }
    return field_size;
}

/// Number of digest bytes for suites 1 through 7, or zero for an unsupported suite.
[[nodiscard]] constexpr std::size_t digest_size(unsigned suite_id) noexcept {
    if (suite_id >= 1 && suite_id <= 3) {
        return 32;
    }
    if (suite_id >= 4 && suite_id <= 6) {
        return 64;
    }
    return suite_id == 7 ? 48 : 0;
}

/// Hash the ordered public fields with the digest specified by the selected suite.
[[nodiscard]] inline result<bytes> suite_digest(unsigned suite_id,
                                                support::digest_pieces input_fields) {
    auto const convert_hash = [](auto hash_result) -> result<bytes> {
        if (!hash_result) {
            return hash_result.error();
        }
        return bytes(hash_result->begin(), hash_result->end());
    };
    switch (digest_size(suite_id)) {
        case 32: return convert_hash(support::sha256(input_fields));
        case 48: return convert_hash(support::sha384(input_fields));
        case 64: return convert_hash(support::sha512(input_fields));
        default: return error::invalid_parameters;
    }
}

/// Hash ParentHashInput as specified by RFC 9420 section 7.9.
///
/// Supply the original sibling tree hash after excluding unmerged leaves.
[[nodiscard]] inline result<bytes> parent_hash(unsigned suite_id, bytes const& node_key,
                                               bytes const& upper_hash,
                                               bytes const& original_sibling) {
    if (original_sibling.size() != digest_size(suite_id) || node_key.size() >= (1u << 30u) ||
        upper_hash.size() >= (1u << 30u)) {
        return error::invalid_parameters;
    }
    return suite_digest(suite_id, {
                                      length(node_key.size()),
                                      node_key,
                                      length(upper_hash.size()),
                                      upper_hash,
                                      length(original_sibling.size()),
                                      original_sibling,
                                  });
}

/// Append the four octets of an unsigned integer in network byte order.
inline void append_u32(bytes& byte_stream, std::uint32_t input_value) {
    for (auto const bit_offset : {24u, 16u, 8u, 0u}) {
        byte_stream.push_back(static_cast<std::uint8_t>((input_value >> bit_offset) & 255u));
    }
}

/// Compute TreeHashInput in postorder and populate a public digest cache.
///
/// Supply separate, equally sized tables in in-order numbering. Each body is an
/// encoded LeafNode or ParentNode without the optional tag. Empty bodies are blank.
/// When reusing a cache, the application must keep the same suite and snapshot
/// and clear each changed node and ancestor. A failed fold can leave a completed
/// prefix in the cache. Use a separate candidate table for atomic publication.
///
/// The fold uses a fixed stack of frames with two child slots each. Returned
/// digests, length fields and cached byte vectors can allocate.
///
// tag::tree-hash[]
[[nodiscard]] inline result<bytes> tree_hash(unsigned suite_id, std::span<bytes const> node_table,
                                             std::span<bytes> hash_table,
                                             bool reuse_cache = false) {
    perfect_tree shape_value((node_table.size() / 2) + 1);
    if ((digest_size(suite_id) == 0u) || shape_value.size() != node_table.size() ||
        node_table.size() > std::numeric_limits<std::uint32_t>::max() ||
        hash_table.size() != node_table.size()) {
        return error::invalid_parameters;
    }
    auto const hash_length = length(digest_size(suite_id));
    using child_values = std::array<bytes, 2>;
    std::array<fold_frame<std::size_t, child_values>, 33> frame_table;
    auto known_hash = [&](std::size_t node_id) {
        return reuse_cache && hash_table[node_id].size() == digest_size(suite_id);
    };
    auto child_at = [&](std::size_t node_id,
                        std::size_t child_id) -> result<std::optional<std::size_t>> {
        if (known_hash(node_id) || child_id >= 2) {
            return std::nullopt;
        }
        return child_id ? shape_value.right(node_id) : shape_value.left(node_id);
    };
    auto start_node = [](std::size_t) -> result<child_values> { return child_values{}; };
    auto add_child = [](child_values& child_hashes, bytes&& child_hash) -> result<void> {
        // The geometry yields at most two children. A digest is never empty.
        child_hashes[child_hashes[0].empty() ? 0 : 1] = std::move(child_hash);
        return {};
    };
    auto const finish_node = [&](std::size_t node_id,
                                 child_values&& child_hashes) -> result<bytes> {
        if (known_hash(node_id)) {
            return hash_table[node_id];
        }
        auto const& public_body = node_table[node_id];
        bool const is_leaf = node_id % 2 == 0;
        std::array<std::uint8_t, 6> prefix{};
        prefix[0] = is_leaf ? 1 : 2;
        if (is_leaf) {
            auto const leaf_index = static_cast<std::uint32_t>(node_id / 2);
            for (std::size_t byte_index = 0; byte_index < 4; ++byte_index) {
                prefix[4 - byte_index] = static_cast<std::uint8_t>(leaf_index >> (8 * byte_index));
            }
        }
        auto const type_field = std::span(prefix).first(is_leaf ? 6 : 2);
        type_field.back() = public_body.empty() ? 0 : 1;
        if (is_leaf) {
            return suite_digest(suite_id, {type_field, public_body});
        }
        return suite_digest(suite_id, {
                                          type_field,
                                          public_body,
                                          hash_length,
                                          child_hashes[0],
                                          hash_length,
                                          child_hashes[1],
                                      });
    };
    auto const store_hash = [&](std::size_t node_id, bytes const& node_hash) -> result<void> {
        hash_table[node_id] = node_hash;
        return {};
    };
    return fold_hashes(shape_value.root(), child_at, start_node, add_child, finish_node, store_hash,
                       std::span(frame_table));
}

// end::tree-hash[]

/// Return the encoded prefix size and append the unmerged ordinals to the output.
/// Discard partial output on malformed input.
[[nodiscard]] inline bool parent_fields(bytes const& parent_body, std::size_t& prefix_size,
                                        std::vector<std::size_t>& unmerged_ids) {
    std::span<std::uint8_t const> remainder(parent_body);
    for (int field_id = 0; field_id < 3; ++field_id) {
        if (remainder.empty()) {
            return false;
        }
        auto const field_width = std::size_t{1} << (static_cast<unsigned>(remainder.front()) >> 6u);
        if (field_width > remainder.size()) {
            return false;
        }
        auto field_length = read_length(remainder.first(field_width));
        remainder = remainder.subspan(field_width);
        if (!field_length || *field_length > remainder.size()) {
            return false;
        }
        if (field_id == 2) {
            prefix_size = parent_body.size() - remainder.size() - field_width;
            if ((*field_length % 4) != 0u) {
                return false;
            }
            for (std::size_t byte_id = 0; byte_id < *field_length; byte_id += 4) {
                std::size_t leaf_id = 0;
                for (auto const byte_value : remainder.subspan(byte_id, 4)) {
                    leaf_id = (leaf_id * 256) + byte_value;
                }
                unmerged_ids.push_back(leaf_id);
            }
        }
        remainder = remainder.subspan(*field_length);
    }
    return remainder.empty();
}

namespace detail {
/// Extend a populated parent's resolution with its unmerged leaves.
[[nodiscard]] inline bool append_unmerged(perfect_tree const& tree_shape, bytes const& parent_body,
                                          std::vector<std::size_t>& node_list) {
    std::vector<std::size_t> unmerged_ids;
    std::size_t prefix_size = 0;
    if (!parent_fields(parent_body, prefix_size, unmerged_ids)) {
        return false;
    }
    for (auto const leaf_id : unmerged_ids) {
        if (!tree_shape.leaf(leaf_id)) {
            return false;
        }
        node_list.push_back(2 * leaf_id);
    }
    return true;
}

/// Insert a new ordinal into the ordered unmerged leaf list of a populated parent.
[[nodiscard]] inline bool insert_unmerged(bytes& parent_body, std::size_t leaf_id) {
    std::size_t prefix_size = 0;
    std::vector<std::size_t> unmerged_ids;
    if (!parent_fields(parent_body, prefix_size, unmerged_ids)) {
        return false;
    }
    if (unmerged_ids.size() >= ((1u << 30u) - 1) / 4) {
        return false;
    }
    unmerged_ids.insert(std::ranges::lower_bound(unmerged_ids, leaf_id), leaf_id);
    parent_body.resize(prefix_size);
    auto encoded_size = length(4 * unmerged_ids.size());
    parent_body.insert(parent_body.end(), encoded_size.begin(), encoded_size.end());
    for (auto const unmerged_id : unmerged_ids) {
        append_u32(parent_body, static_cast<std::uint32_t>(unmerged_id));
    }
    return true;
}

/// Drop completely blank right subtrees after a removal, preserving the left cache.
inline void trim_blank_subtrees(std::vector<bytes>& node_table, std::vector<bytes>& hash_table) {
    while (node_table.size() > 1) {
        auto const right_start = (node_table.size() / 2) + 1;
        if (std::ranges::any_of(std::span(node_table).subspan(right_start),
                                [](auto const& public_node) { return !public_node.empty(); })) {
            break;
        }
        node_table.resize(right_start - 1);
        hash_table.resize(node_table.size());
    }
}
}  // namespace detail

/// Compute the resolution of each public node in child order.
///
/// The application provides well-formed public nodes. This operation can grow
/// the output vectors. Discard their contents on failure.
[[nodiscard]] inline bool resolve(std::span<bytes const> node_table,
                                  std::vector<std::vector<std::size_t>>& resolutions) {
    perfect_tree const tree_shape((node_table.size() / 2) + 1);
    if (tree_shape.size() != node_table.size()) {
        return false;
    }
    resolutions.assign(node_table.size(), {});
    for (std::size_t node_scale = 1;; node_scale *= 2) {
        for (std::size_t node_id = node_scale - 1; node_id < tree_shape.size();
             node_id += node_scale * 2) {
            auto& node_list = resolutions[node_id];
            if (!node_table[node_id].empty()) {
                node_list.push_back(node_id);
                if ((node_id % 2) != 0u &&
                    !detail::append_unmerged(tree_shape, node_table[node_id], node_list)) {
                    return false;
                }
            } else if ((node_id % 2) != 0u) {
                for (auto const& child_id : {tree_shape.left(node_id), tree_shape.right(node_id)}) {
                    if (!child_id) {
                        return false;
                    }
                    auto const& child_list = resolutions[*child_id];
                    node_list.insert(node_list.end(), child_list.begin(), child_list.end());
                }
            }
        }
        if (node_scale == tree_shape.leaf_count()) {
            break;
        }
    }
    return true;
}

/// Apply a public Add (1), Update (2) or Remove (3) to a candidate snapshot.
///
/// The application owns both vectors. Pass separate leaf storage and discard
/// the candidate on error. The model invalidates the changed path and may
/// resize its vectors. It does not authenticate proposals or manage secrets.
[[nodiscard]] inline bool apply_proposal(std::vector<bytes>& node_table,
                                         std::vector<bytes>& hash_table, unsigned proposal_kind,
                                         std::size_t leaf_id, bytes const& leaf_body) {
    if (proposal_kind < 1 || proposal_kind > 3 || node_table.empty() ||
        node_table.size() > std::numeric_limits<std::uint32_t>::max() ||
        perfect_tree((node_table.size() / 2) + 1).size() != node_table.size() ||
        hash_table.size() != node_table.size() || (proposal_kind == 3) != leaf_body.empty()) {
        return false;
    }
    if (proposal_kind == 1) {
        leaf_id = 0;
        while (2 * leaf_id < node_table.size() && !node_table[2 * leaf_id].empty()) {
            ++leaf_id;
        }
        if (2 * leaf_id >= node_table.size()) {
            if (node_table.size() > (std::numeric_limits<std::uint32_t>::max() - 1) / 2) {
                return false;
            }
            node_table.resize((node_table.size() * 2) + 1);
            hash_table.resize(node_table.size());
        }
    }
    perfect_tree const tree_shape((node_table.size() / 2) + 1);
    if (tree_shape.size() != node_table.size() || !tree_shape.leaf(leaf_id)) {
        return false;
    }
    if (proposal_kind != 1 && node_table[2 * leaf_id].empty()) {
        return false;
    }
    node_table[2 * leaf_id] = leaf_body;
    hash_table[2 * leaf_id].clear();
    for (auto const step_value : tree_shape.path_steps(2 * leaf_id)) {
        auto& parent_body = node_table[step_value.parent];
        hash_table[step_value.parent].clear();
        if (proposal_kind != 1) {
            parent_body.clear();
            continue;
        }
        if (parent_body.empty()) {
            continue;
        }
        if (!detail::insert_unmerged(parent_body, leaf_id)) {
            return false;
        }
    }
    if (proposal_kind == 3) {
        detail::trim_blank_subtrees(node_table, hash_table);
    }
    return true;
}
}  // namespace webcpp::intrusive::examples::mls
#endif
