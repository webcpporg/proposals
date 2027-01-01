// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Optional WebCPP.Hash integration for Merkle commitments. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_SUPPORT_HASH_PROVIDER_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_SUPPORT_HASH_PROVIDER_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/hash/byte_pieces.hpp>
#include <webcpp/hash/config.hpp>
#include <webcpp/hash/digest.hpp>
#include <webcpp/hash/kdf.hpp>

#include <boost/system/result.hpp>

#include <array>
#include <concepts>
#include <cstdint>

namespace webcpp::intrusive::examples::support {
namespace detail {
/// Require the protocol's exact algorithm even when several tags have equal digest sizes.
template <class Crypto, class Algorithm>
concept provider_for = std::same_as<typename Crypto::algorithm_type, Algorithm> &&
                       requires(Crypto const& provider_ref) {
                           {
                               provider_ref(webcpp::hash::byte_pieces{})
                           } -> std::same_as<boost::system::result<std::array<std::uint8_t, 32>>>;
                       };
}  // namespace detail

/// Hash an ordered sequence of borrowed byte spans with the selected backend.
///
/// The examples use SHA-256 or SHA-512/256. Select one backend for
/// every call in the construction. The linked backend must support streaming.
/// Its hasher retains responsibility for state cleanup on every return path.
///
/// @tparam Algorithm WebCPP.Hash tag for SHA-256 or SHA-512/256.
/// @tparam Backend WebCPP.Hash implementation of the specified digest.
template <class Algorithm, class Backend = webcpp::hash::default_backend<Algorithm>>
    requires(std::same_as<Algorithm, webcpp::hash::digests::sha2_256> ||
             std::same_as<Algorithm, webcpp::hash::digests::sha2_512_256>) &&
            webcpp::hash::backend_has_v<Backend, Algorithm, void>
struct hash_provider {
    /// Protocol identity used by the example's compile-time check.
    using algorithm_type = Algorithm;
    /// Implementation chosen for every streamed digest.
    using backend_type = Backend;
    /// Complete digest in its original byte order.
    using value_type = std::array<std::uint8_t, 32>;

    /// Feed the nonempty pieces in order into one independent hash computation.
    ///
    /// @param input_fields Spans and bytes valid through this call.
    /// @return All 32 output bytes or the first initialization, update or finish error.
    [[nodiscard]] boost::system::result<value_type> operator()(
        webcpp::hash::byte_pieces input_fields) const {
        auto hash_state = webcpp::hash::hasher<Algorithm, Backend>::make();
        if (!hash_state) {
            return hash_state.error();
        }
        for (auto const field_bytes : input_fields) {
            if (field_bytes.empty()) {
                continue;
            }
            if (auto const update_result = hash_state->update(field_bytes); !update_result) {
                return update_result.error();
            }
        }
        value_type output_bytes{};
        if (auto const final_result = hash_state->finish(output_bytes); !final_result) {
            return final_result.error();
        }
        return output_bytes;
    }
};
}  // namespace webcpp::intrusive::examples::support
#endif
