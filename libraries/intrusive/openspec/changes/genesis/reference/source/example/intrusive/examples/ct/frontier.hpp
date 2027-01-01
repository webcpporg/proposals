// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Domain-separated Certificate Transparency log roots. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_CT_FRONTIER_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_CT_FRONTIER_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/support/hash_provider.hpp>
#include <webcpp/hash/byte_pieces.hpp>
#include <webcpp/hash/config.hpp>
#include <webcpp/intrusive/merkle/frontier.hpp>

#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace webcpp::intrusive::examples::ct {
/// RFC 9162 section 2.1 Merkle tree hash with SHA-256.
///
/// Supply one serialized log entry per leaf. Promotion at an incomplete
/// level yields the split at the largest power of two below the log size.
///
/// @tparam Crypto Const SHA-256 provider accepting WebCPP.Hash byte pieces.
template <class Crypto>
    requires support::detail::provider_for<Crypto, webcpp::hash::digests::sha2_256>
struct basic_rfc9162 {
    /// A domain-separated leaf or parent digest.
    using value_type = std::array<std::uint8_t, 32>;
    [[no_unique_address]] Crypto crypto{};  ///< Provider for every log operation.

    /// Prefix the entry with one zero byte.
    /// @param entry_bytes Serialized log entry, possibly empty.
    /// @return The tagged leaf digest or a provider error.
    [[nodiscard]] boost::system::result<value_type> leaf(
        std::span<std::uint8_t const> entry_bytes) const {
        constexpr std::array<std::uint8_t, 1> leaf_tag{0};
        return crypto(webcpp::hash::byte_pieces{leaf_tag, entry_bytes});
    }

    /// Prefix the ordered child digests with one byte of value one.
    /// @param child_height Reduction level, excluded from the preimage.
    /// @param left_child Earlier subtree.
    /// @param right_child Later subtree.
    /// @return The tagged parent digest or a provider error.
    [[nodiscard]] boost::system::result<value_type> parent(
        [[maybe_unused]] std::size_t const& child_height, value_type const& left_child,
        value_type const& right_child) const {
        constexpr std::array<std::uint8_t, 1> parent_tag{1};
        return crypto(webcpp::hash::byte_pieces{parent_tag, left_child, right_child});
    }

    /// Promote an unmatched subtree without hashing it.
    /// @param child_height Reduction level, excluded from the preimage.
    /// @param last_child Unmatched subtree.
    /// @return The original subtree digest.
    [[nodiscard]] constexpr boost::system::result<value_type> unpaired(
        [[maybe_unused]] std::size_t const& child_height, value_type const& last_child) const {
        return last_child;
    }

    /// Commit an empty log.
    /// @return SHA-256 of the empty input without a leaf tag, or a provider error.
    [[nodiscard]] boost::system::result<value_type> empty_root() const {
        return crypto(webcpp::hash::byte_pieces{});
    }
};

/// RFC 9162 rules using the default SHA-256 backend.
using rfc9162 = basic_rfc9162<support::hash_provider<webcpp::hash::digests::sha2_256>>;

/// Select the provider once for an entire Certificate Transparency log.
///
/// @tparam Crypto SHA-256 provider.
/// @tparam Options Additional frontier options such as counter width.
template <class Crypto, class... Options>
using basic_rfc9162_frontier =
    webcpp::intrusive::merkle::frontier<basic_rfc9162<Crypto>, Options...>;

/// Ready-to-bind RFC 9162 log frontier.
using rfc9162_frontier = webcpp::intrusive::merkle::frontier<rfc9162>;
}  // namespace webcpp::intrusive::examples::ct
#endif
