// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_EXAMPLES_SUPPORT_DIGEST_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_SUPPORT_DIGEST_HPP

#include <array>
#include <boost/system/result.hpp>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <webcpp/hash/digest.hpp>
#include <webcpp/hash/kdf.hpp>
#include <webcpp/intrusive/config.hpp>

namespace webcpp::intrusive::examples::support {
/// A complete 32-byte digest in its original byte order.
using digest_type = std::array<std::uint8_t, 32>;

/// Ordered input fields borrowed until the digest call returns.
using digest_pieces = std::initializer_list<std::span<std::uint8_t const>>;

/// Preserve one update per field, including empty fields with a valid address.
template <class Hasher>
[[nodiscard]] boost::system::result<void> feed_digest(Hasher& state_ref,
                                                      digest_pieces input_pieces) {
    constexpr std::uint8_t empty_byte = 0;
    for (auto piece_view : input_pieces) {
        if (piece_view.empty()) {
            piece_view = {&empty_byte, std::size_t{0}};
        }
        auto const update_result = state_ref.update(piece_view);
        if (!update_result) {
            return update_result.error();
        }
    }
    return {};
}

/// Stream public protocol fields in order.
template <class Algorithm, std::size_t Size, class Backend = hash::default_backend<Algorithm>>
[[nodiscard]] boost::system::result<std::array<std::uint8_t, Size>> digest(
    digest_pieces input_pieces) {
    auto hash_state = hash::hasher<Algorithm, Backend>::make();
    if (!hash_state) {
        return hash_state.error();
    }
    if (auto const feed_result = feed_digest(*hash_state, input_pieces); !feed_result) {
        return feed_result.error();
    }
    std::array<std::uint8_t, Size> output_bytes{};
    if (auto const final_result = hash_state->finish(output_bytes); !final_result) {
        return final_result.error();
    }
    return output_bytes;
}

/// Hash ordered public fields with the default backend.
[[nodiscard]] inline auto sha256(digest_pieces input_pieces) {
    return digest<hash::digests::sha2_256, 32>(input_pieces);
}

/// Hash ordered public fields with the default backend.
[[nodiscard]] inline auto sha384(digest_pieces input_pieces) {
    return digest<hash::digests::sha2_384, 48>(input_pieces);
}

/// Hash ordered public fields with the default backend.
[[nodiscard]] inline auto sha512(digest_pieces input_pieces) {
    return digest<hash::digests::sha2_512, 64>(input_pieces);
}

/// Hash ordered public fields with the default backend.
[[nodiscard]] inline auto sha512_256(digest_pieces input_pieces) {
    return digest<hash::digests::sha2_512_256, 32>(input_pieces);
}
}  // namespace webcpp::intrusive::examples::support
#endif
