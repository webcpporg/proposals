// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Bitcoin transaction and witness Merkle trees over precomputed identifiers. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_BITCOIN_MERKLE_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_BITCOIN_MERKLE_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/support/digest.hpp>
#include <intrusive/examples/support/hash_provider.hpp>
#include <webcpp/hash/byte_pieces.hpp>
#include <webcpp/hash/config.hpp>
#include <webcpp/hash/kdf.hpp>

#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace webcpp::intrusive::examples::bitcoin {
/// Raw digest bytes, in wire order.
using digest = support::digest_type;

/// Bind the same SHA-256 implementation to both rounds of every parent.
///
/// @tparam Backend Streaming SHA-256 backend.
template <class Backend>
using basic_bitcoin_crypto = support::hash_provider<webcpp::hash::digests::sha2_256, Backend>;

/// SHA-256 with the default WebCPP.Hash backend.
using bitcoin_crypto =
    basic_bitcoin_crypto<webcpp::hash::default_backend<webcpp::hash::digests::sha2_256>>;

/// A full Bitcoin subtree hash and its accumulated mutation flag.
struct bitcoin_commitment {
    std::array<std::uint8_t, 32> hash_value{};  ///< Raw bytes in header order.
    bool mutated = false;                       ///< A real pair of siblings had identical hashes.

    /// Compare the hash and the flag.
    /// @return True if both fields agree.
    constexpr bool operator==(bitcoin_commitment const&) const = default;
};

/// Ordered Bitcoin reduction with explicit separation of real and duplicated siblings.
///
/// Supply precomputed TXIDs in block order. A witness tree takes WTXIDs with
/// a zero first leaf. The final coinbase commitment is a separate operation.
///
/// @tparam Crypto Const SHA-256 provider accepting WebCPP.Hash byte pieces.
template <class Crypto>
    requires support::detail::provider_for<Crypto, webcpp::hash::digests::sha2_256>
struct basic_bitcoin {
    /// Raw transaction identifier.
    using digest_type = std::array<std::uint8_t, 32>;
    /// Raw identifier accepted before checking for real duplicate siblings.
    using leaf_type = digest_type;
    /// Stored subtree commitment, including mutation information.
    using value_type = bitcoin_commitment;

    [[no_unique_address]] Crypto crypto{};  ///< Provider for both rounds.

    /// Lift a transaction identifier without hashing it again.
    /// @param transaction_id Raw digest bytes, in internal order.
    /// @return A single leaf with a clear mutation flag.
    [[nodiscard]] constexpr boost::system::result<value_type> leaf(
        digest_type const& transaction_id) const {
        return value_type{.hash_value = transaction_id, .mutated = false};
    }

    // tag::bitcoin-parent[]
    /// Combine two real children in order and detect equal sibling hashes.
    /// @param child_height Height of the two children, excluded from the preimage.
    /// @param left_child Earlier subtree.
    /// @param right_child Later subtree.
    /// @return The double digest and accumulated flag, or the first provider error.
    [[nodiscard]] boost::system::result<value_type> parent(
        [[maybe_unused]] std::size_t const& child_height, value_type const& left_child,
        value_type const& right_child) const {
        bool const mutated_pair = left_child.mutated || right_child.mutated ||
                                  left_child.hash_value == right_child.hash_value;
        return combine(left_child.hash_value, right_child.hash_value, mutated_pair);
    }

    /// Duplicate the last subtree without reporting an artificial mutation.
    /// @param child_height Height of the lone child, excluded from the preimage.
    /// @param last_child Final complete subtree on the right.
    /// @return The doubled child hash and its original flag, or the first provider error.
    [[nodiscard]] boost::system::result<value_type> unpaired(
        [[maybe_unused]] std::size_t const& child_height, value_type const& last_child) const {
        return combine(last_child.hash_value, last_child.hash_value, last_child.mutated);
    }

    // end::bitcoin-parent[]

    /// Supply Bitcoin Core's empty-tree convention.
    /// @return A zero hash and a clear mutation flag.
    [[nodiscard]] constexpr boost::system::result<value_type> empty_root() const {
        return value_type{};
    }

    /// Apply both complete SHA-256 rounds to a pair of raw identifiers.
    [[nodiscard]] boost::system::result<digest_type> hash_pair(
        digest_type const& left_hash, digest_type const& right_hash) const {
        auto first_digest = crypto(webcpp::hash::byte_pieces{left_hash, right_hash});
        if (!first_digest) {
            return first_digest.error();
        }
        return crypto(webcpp::hash::byte_pieces{*first_digest});
    }

private:
    /// Carry mutation information separately from the digest preimage.
    [[nodiscard]] boost::system::result<value_type> combine(digest_type const& left_hash,
                                                            digest_type const& right_hash,
                                                            bool mutation_flag) const {
        auto final_digest = hash_pair(left_hash, right_hash);
        if (!final_digest) {
            return final_digest.error();
        }
        return value_type{.hash_value = *final_digest, .mutated = mutation_flag};
    }
};

/// Bitcoin reduction rules using the default SHA-256 backend.
using bitcoin = basic_bitcoin<bitcoin_crypto>;

/// Subtree state carried by a generic frontier.
using commitment = bitcoin_commitment;

/// Combine raw siblings for inclusion proofs without tracking mutations.
[[nodiscard]] inline boost::system::result<digest> hash_pair(std::size_t /*child_height*/,
                                                             digest const& left_child,
                                                             digest const& right_child) {
    return bitcoin{}.hash_pair(left_child, right_child);
}

/// Combine two real siblings for an ordered reduction.
[[nodiscard]] inline boost::system::result<commitment> parent(std::size_t child_height,
                                                              commitment const& left_child,
                                                              commitment const& right_child) {
    return bitcoin{}.parent(child_height, left_child, right_child);
}

/// Fill a missing sibling without setting the mutation flag.
[[nodiscard]] inline boost::system::result<commitment> duplicate(std::size_t child_height,
                                                                 commitment const& last_child) {
    return bitcoin{}.unpaired(child_height, last_child);
}

/// Complete the reduction of an empty transaction sequence.
[[nodiscard]] constexpr boost::system::result<commitment> empty() {
    return bitcoin{}.empty_root();
}
}  // namespace webcpp::intrusive::examples::bitcoin
#endif
