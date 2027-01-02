// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Utreexo stumps, positioned witnesses and updates. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_UTREEXO_FOREST_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_UTREEXO_FOREST_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/support/digest.hpp>
#include <intrusive/examples/utreexo/frontier.hpp>
#include <webcpp/intrusive/algorithm/forest.hpp>

#include <boost/system/result.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace webcpp::intrusive::examples::utreexo {
namespace wi = webcpp::intrusive;
/// One application leaf digest or an internal node commitment.
using digest = support::digest_type;
/// Snapshot of the historical leaf count and one slot for each peak.
using stump = wi::forest_stump<digest>;
/// A digest and its current forest position.
using claim = wi::forest_claim<digest>;
/// A borrowed set of claims and ordered proof siblings.
using witness = wi::forest_witness<digest>;
/// A workspace element for verification or proof updates.
using cell = wi::forest_cell<digest>;

// tag::profile[]
/// Hash a one-byte application payload with SHA-256.
///
/// Only this demonstration chooses one-byte payloads. The forest accepts
/// precomputed leaf commitments supplied by the embedding application.
[[nodiscard]] inline boost::system::result<digest> leaf(std::uint8_t input_byte) {
    return support::sha256({std::array{input_byte}});
}

/// Apply the insertion frontier's SHA-512/256 rule to two present children.
/// Their height is omitted from the Utreexo preimage.
struct parent {
    [[nodiscard]] boost::system::result<digest> operator()(digest const& left_child,
                                                           digest const& right_child) const {
        return utreexo{}.parent(0, left_child, right_child);
    }
};

// end::profile[]

/// Format a digest for public display. The returned string can allocate.
[[nodiscard]] inline std::string hex(digest const& hash_value) {
    constexpr std::string_view digit_table = "0123456789abcdef";
    std::string output_text;
    for (auto const input_byte : hash_value) {
        output_text += digit_table[input_byte >> 4u];
        output_text += digit_table[input_byte & 15u];
    }
    return output_text;
}
}  // namespace webcpp::intrusive::examples::utreexo
#endif
