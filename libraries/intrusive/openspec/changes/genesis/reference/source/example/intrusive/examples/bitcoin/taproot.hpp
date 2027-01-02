// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Taproot script tree hashing with BIP 341 domain tags. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_BITCOIN_TAPROOT_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_BITCOIN_TAPROOT_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/support/digest.hpp>
#include <webcpp/intrusive/error.hpp>

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace webcpp::intrusive::examples::bitcoin {
// tag::script-hash[]
/// Compute BIP 340 tagged SHA-256 over two fields without concatenating buffers.
/// The tag is a string literal. Its trailing null is excluded.
template <std::size_t Extent = std::dynamic_extent, class Tag>
    requires std::is_bounded_array_v<Tag> && std::is_same_v<std::remove_extent_t<Tag>, char> &&
             (Extent == std::dynamic_extent || Extent == std::extent_v<Tag>)
[[nodiscard]] boost::system::result<support::digest_type> tagged_hash(
    Tag const& tag_name, std::span<std::uint8_t const> first_field,
    std::span<std::uint8_t const> last_field) {
    std::array<std::uint8_t, std::extent_v<Tag> - 1> tag_bytes{};
    std::copy_n(tag_name, tag_bytes.size(), tag_bytes.begin());
    auto const prefix_hash = support::sha256({tag_bytes});
    if (!prefix_hash) {
        return prefix_hash.error();
    }
    return support::sha256({*prefix_hash, *prefix_hash, first_field, last_field});
}

/// Compute the tweak digest for a BIP 341 script tree and x-only internal key.
/// Point validation and application of the tweak belong to the wallet.
[[nodiscard]] inline boost::system::result<support::digest_type> tweak_hash(
    support::digest_type const& internal_key, support::digest_type const& merkle_root) {
    return tagged_hash("TapTweak", internal_key, merkle_root);
}

// end::script-hash[]

/// Hash a TapBranch pair in lexicographic digest order.
[[nodiscard]] inline boost::system::result<support::digest_type> tapbranch_hash(
    support::digest_type const& first_child, support::digest_type const& second_child) {
    auto const sorted_pair = std::minmax(first_child, second_child);
    return tagged_hash("TapBranch", sorted_pair.first, sorted_pair.second);
}

/// Hash an even leaf version, the CompactSize length and the actual script bytes.
[[nodiscard]] inline boost::system::result<support::digest_type> tapleaf_hash(
    std::uint8_t leaf_version, std::span<std::uint8_t const> script_bytes) {
    if ((leaf_version & 1u) != 0) {
        return error::invalid_parameters;
    }
    std::array<std::uint8_t, 10> version_and_size{leaf_version};
    std::size_t header_size = 2;
    std::uint64_t script_size = script_bytes.size();
    if (script_size < 253) {
        version_and_size[1] = static_cast<std::uint8_t>(script_size);
    } else {
        unsigned length_width = 2;
        version_and_size[1] = 253;
        if (script_size > 0xffffffffu) {
            length_width = 8;
            version_and_size[1] = 255;
        } else if (script_size > 0xffffu) {
            length_width = 4;
            version_and_size[1] = 254;
        }
        for (unsigned byte_index = 0; byte_index < length_width; ++byte_index) {
            version_and_size[header_size++] = static_cast<std::uint8_t>(script_size & 0xffu);
            script_size >>= 8u;
        }
    }
    return tagged_hash("TapLeaf", std::span(version_and_size).first(header_size), script_bytes);
}
}  // namespace webcpp::intrusive::examples::bitcoin
#endif
