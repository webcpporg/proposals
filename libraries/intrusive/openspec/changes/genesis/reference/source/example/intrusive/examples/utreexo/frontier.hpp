// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Insertion peaks of a Utreexo forest. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_UTREEXO_FRONTIER_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_UTREEXO_FRONTIER_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/support/hash_provider.hpp>
#include <webcpp/hash/byte_pieces.hpp>
#include <webcpp/hash/config.hpp>
#include <webcpp/intrusive/merkle/frontier.hpp>

#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace webcpp::intrusive::examples::utreexo {
/// Utreexo insertions over precomputed leaf commitments.
///
/// Read the ordered peaks with roots(). Deletions and promoted positions
/// require a forest stump and a witness. There is no single-root rule.
///
/// @tparam Crypto Const SHA-512/256 provider accepting WebCPP.Hash byte pieces.
template <class Crypto>
    requires support::detail::provider_for<Crypto, webcpp::hash::digests::sha2_512_256>
struct basic_utreexo {
    /// One precomputed leaf or subtree digest.
    using value_type = std::array<std::uint8_t, 32>;
    [[no_unique_address]] Crypto crypto{};  ///< Provider for every pair of present children.

    /// Accept a leaf already committed by the application.
    /// @param leaf_digest Complete application digest.
    /// @return The original digest without another hash.
    [[nodiscard]] constexpr boost::system::result<value_type> leaf(
        value_type const& leaf_digest) const {
        return leaf_digest;
    }

    /// Combine two present children of equal height using SHA-512/256.
    /// @param child_height Height of both children, excluded from the preimage.
    /// @param left_child Earlier subtree.
    /// @param right_child Later subtree.
    /// @return The parent digest or a provider error.
    [[nodiscard]] boost::system::result<value_type> parent(
        [[maybe_unused]] std::size_t const& child_height, value_type const& left_child,
        value_type const& right_child) const {
        return crypto(webcpp::hash::byte_pieces{left_child, right_child});
    }
};

/// Utreexo insertion rules using the default SHA-512/256 backend.
using utreexo = basic_utreexo<support::hash_provider<webcpp::hash::digests::sha2_512_256>>;

/// Select the provider once for a forest of insertion peaks.
///
/// @tparam Crypto SHA-512/256 provider.
/// @tparam Options Additional frontier options such as counter width.
template <class Crypto, class... Options>
using basic_utreexo_frontier =
    webcpp::intrusive::merkle::frontier<basic_utreexo<Crypto>, Options...>;

/// Ready-to-bind Utreexo frontier exposing ordered insertion peaks.
using utreexo_frontier = webcpp::intrusive::merkle::frontier<utreexo>;
}  // namespace webcpp::intrusive::examples::utreexo
#endif
