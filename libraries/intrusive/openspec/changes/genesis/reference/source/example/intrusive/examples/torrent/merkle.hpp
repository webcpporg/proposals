// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** BEP 52 per-file roots with explicit block boundaries. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_TORRENT_MERKLE_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_TORRENT_MERKLE_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/support/digest.hpp>
#include <intrusive/examples/support/hash_provider.hpp>
#include <webcpp/hash/byte_pieces.hpp>
#include <webcpp/hash/config.hpp>
#include <webcpp/intrusive/algorithm/append.hpp>
#include <webcpp/intrusive/algorithm/compute_root.hpp>
#include <webcpp/intrusive/algorithm/root.hpp>
#include <webcpp/intrusive/error.hpp>
#include <webcpp/intrusive/frontier.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>

namespace webcpp::intrusive::examples::torrent {
/// Raw digest bytes, in wire order.
using digest = support::digest_type;

/// Ordered SHA-256 reduction of a single nonempty file under BEP 52.
///
/// The caller frames the file into consecutive 16 KiB blocks. Only the final
/// block may be short. Start a fresh prefix for every file. No piece length
/// enters the calculation of a file root.
///
/// @tparam Crypto Const SHA-256 provider accepting WebCPP.Hash byte pieces.
template <class Crypto>
    requires support::detail::provider_for<Crypto, webcpp::hash::digests::sha2_256>
struct basic_bittorrent_v2 {
    /// One complete block or subtree digest.
    using value_type = std::array<std::uint8_t, 32>;
    /// Bytes in each full block.
    static constexpr std::size_t block_size = 16384;
    [[no_unique_address]] Crypto crypto{};  ///< Provider for blocks and all parents.

    /// Hash the actual bytes of one real block.
    /// @param block_bytes Borrowed block containing between one and 16,384 bytes.
    /// @return Its digest, invalid_parameters for an invalid size, or a provider error.
    [[nodiscard]] boost::system::result<value_type> leaf(
        std::span<std::uint8_t const> block_bytes) const {
        if (block_bytes.empty() || block_bytes.size() > block_size) {
            return webcpp::intrusive::error::invalid_parameters;
        }
        return crypto(webcpp::hash::byte_pieces{block_bytes});
    }

    /// Hash two ordered sibling digests.
    /// @param child_height Height of both children, excluded from the preimage.
    /// @param left_child Earlier subtree.
    /// @param right_child Later subtree.
    /// @return SHA-256 of both digests in order or a provider error.
    [[nodiscard]] boost::system::result<value_type> parent(
        [[maybe_unused]] std::size_t const& child_height, value_type const& left_child,
        value_type const& right_child) const {
        return crypto(webcpp::hash::byte_pieces{left_child, right_child});
    }

    // tag::piece-padding[]
    /// Calculate an empty subtree for a given block height.
    ///
    /// Start with a zero digest at height zero. Each higher empty subtree
    /// hashes two copies of the previous digest. This costs child_height
    /// additional hashes and no persistent table.
    ///
    /// @param child_height Height above the block layer, from zero through 63.
    /// @return The empty subtree digest, depth_exceeded or the first provider error.
    [[nodiscard]] boost::system::result<value_type> padding(std::size_t child_height) const {
        if (child_height >= std::numeric_limits<std::uint64_t>::digits) {
            return webcpp::intrusive::error::depth_exceeded;
        }
        value_type empty_hash{};
        for (std::size_t node_height = 0; node_height < child_height; ++node_height) {
            auto next_hash = parent(node_height, empty_hash, empty_hash);
            if (!next_hash) {
                return next_hash.error();
            }
            empty_hash = *next_hash;
        }
        return empty_hash;
    }

    /// Fill the missing right subtree at its actual height.
    [[nodiscard]] boost::system::result<value_type> unpaired(std::size_t const& child_height,
                                                             value_type const& last_child) const {
        auto const right_child = padding(child_height);
        if (!right_child) {
            return right_child.error();
        }
        return parent(child_height, last_child, *right_child);
    }

    // end::piece-padding[]

    /// Empty files omit the pieces root.
    /// @return invalid_parameters because no digest represents an omitted root.
    [[nodiscard]] boost::system::result<value_type> empty_root() const {
        return webcpp::intrusive::error::invalid_parameters;
    }
};

/// BEP 52 block rules using the default SHA-256 backend.
using bittorrent_v2 = basic_bittorrent_v2<support::hash_provider<webcpp::hash::digests::sha2_256>>;
/// Size of a complete BEP 52 leaf in bytes.
inline constexpr std::size_t block_size = bittorrent_v2::block_size;

/// Combine a real pair of blocks or pieces in file order.
[[nodiscard]] inline boost::system::result<digest> parent(std::size_t child_height,
                                                          digest const& left_child,
                                                          digest const& right_child) {
    return bittorrent_v2{}.parent(child_height, left_child, right_child);
}

/// Compute the implicit padding digest at a height above the block layer.
[[nodiscard]] inline boost::system::result<digest> padding(std::size_t node_height) {
    return bittorrent_v2{}.padding(node_height);
}

/// Finish a prefix with padding relative to its base layer.
struct pad_right {
    std::size_t base_height;

    [[nodiscard]] boost::system::result<digest> operator()(std::size_t child_height,
                                                           digest const& left_child) const {
        if (base_height > std::numeric_limits<std::size_t>::max() - child_height) {
            return webcpp::intrusive::error::depth_exceeded;
        }
        return bittorrent_v2{}.unpaired(base_height + child_height, left_child);
    }
};

/// Empty files omit their root.
[[nodiscard]] inline boost::system::result<digest> no_root() {
    return bittorrent_v2{}.empty_root();
}

/// One bounded set of partial roots.
using work_space = std::array<std::optional<digest>, std::numeric_limits<std::size_t>::digits>;

/// Rebuild a root from the published pieces, excluding fully virtual pieces.
[[nodiscard]] inline boost::system::result<digest> rebuild(std::span<digest const> published_layer,
                                                           std::size_t piece_height) {
    if (piece_height >= std::numeric_limits<std::size_t>::digits) {
        return webcpp::intrusive::error::invalid_parameters;
    }
    work_space peak_slots{};
    webcpp::intrusive::frontier<digest> peaks(peak_slots);
    return webcpp::intrusive::compute_root(published_layer, peaks, parent, pad_right{piece_height},
                                           no_root);
}

/// Optional file root and number of published digests.
struct file_result {
    std::optional<digest> root;
    std::size_t published;
};

namespace detail {
/// Complete a nonempty piece, padding any remaining levels up to its fixed height.
[[nodiscard]] inline boost::system::result<digest> finish_piece(
    webcpp::intrusive::frontier<digest> const& piece_roots, std::size_t blocks_per_piece) {
    auto piece_hash = webcpp::intrusive::root(piece_roots, parent, pad_right{0}, no_root);
    if (!piece_hash) {
        return piece_hash.error();
    }
    // A final short piece needs whole empty subtrees above its last real block.
    auto const piece_height = std::bit_width(blocks_per_piece) - 1;
    for (auto tree_height = std::bit_width(piece_roots.leaf_count() - 1);
         tree_height < piece_height; ++tree_height) {
        piece_hash = bittorrent_v2{}.unpaired(tree_height, *piece_hash);
        if (!piece_hash) {
            return piece_hash.error();
        }
    }
    return piece_hash;
}
}  // namespace detail

/// Hash a file using one block buffer and bounded frontier storage.
///
/// The reader fills each requested span completely from the given byte offset.
/// Do not retain that span. Argument and capacity checks precede the first read.
/// On a reader or provider error discard any partial piece layer.
/// A file no larger than one piece publishes no layer.
template <class Read>
    requires requires(Read& read_source, std::size_t file_offset,
                      std::span<std::uint8_t> output_bytes) {
        {
            std::invoke(read_source, file_offset, output_bytes)
        } -> std::same_as<boost::system::result<void>>;
    }
[[nodiscard]] inline boost::system::result<file_result> hash_file(std::size_t file_size,
                                                                  std::size_t piece_size,
                                                                  std::size_t fragment_size,
                                                                  std::span<digest> piece_layer,
                                                                  Read&& read_source) {
    if (!fragment_size || piece_size < block_size || !std::has_single_bit(piece_size)) {
        return webcpp::intrusive::error::invalid_parameters;
    }
    if (!file_size) {
        return file_result{};
    }
    auto const blocks_per_piece = piece_size / block_size;
    auto const published_count = file_size > piece_size ? ((file_size - 1) / piece_size) + 1 : 0;
    if (published_count > piece_layer.size()) {
        return webcpp::intrusive::error::insufficient_capacity;
    }
    work_space piece_slots{};
    webcpp::intrusive::frontier<digest> piece_roots(piece_slots);
    std::size_t next_piece = 0;
    std::array<std::uint8_t, block_size> block_bytes{};
    std::size_t block_used = 0;
    std::size_t file_offset = 0;
    // Pass a mutable span lvalue to readers that accept the output view by reference.
    auto const read_fragment = [&](std::span<std::uint8_t> output_bytes) {
        return std::invoke(read_source, file_offset, output_bytes);
    };
    std::size_t fragment_left = 0;
    while (file_offset < file_size) {
        if (fragment_left == 0) {
            fragment_left = std::min(fragment_size, file_size - file_offset);
        }
        auto const bytes_now = std::min(fragment_left, block_size - block_used);
        if (auto const read_result =
                read_fragment(std::span(block_bytes).subspan(block_used, bytes_now));
            !read_result) {
            return read_result.error();
        }
        file_offset += bytes_now;
        block_used += bytes_now;
        fragment_left -= bytes_now;
        if (block_used != block_size && file_offset != file_size) {
            continue;
        }
        // tag::real-block[]
        auto block_hash = bittorrent_v2{}.leaf(std::span(block_bytes).first(block_used));
        if (!block_hash) {
            return block_hash.error();
        }
        if (auto const added_block = webcpp::intrusive::append(piece_roots, *block_hash, parent);
            !added_block) {
            return added_block.error();
        }
        // end::real-block[]
        block_used = 0;
        auto const piece_ready =
            file_offset == file_size || piece_roots.leaf_count() == blocks_per_piece;
        if (published_count == 0 || !piece_ready) {
            continue;
        }
        auto piece_hash = detail::finish_piece(piece_roots, blocks_per_piece);
        if (!piece_hash) {
            return piece_hash.error();
        }
        piece_layer[next_piece++] = *piece_hash;
        piece_roots.clear();
    }
    auto file_root =
        published_count
            ? rebuild(piece_layer.first(next_piece), std::bit_width(blocks_per_piece) - 1)
            : webcpp::intrusive::root(piece_roots, parent, pad_right{0}, no_root);
    if (!file_root) {
        return file_root.error();
    }
    return file_result{.root = *file_root, .published = next_piece};
}
}  // namespace webcpp::intrusive::examples::torrent
#endif
