// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_HASH_ACCUMULATORS_MUHASH3072_HPP
#define WEBCPP_HASH_ACCUMULATORS_MUHASH3072_HPP

#include <webcpp/hash/config.hpp>
#include <webcpp/hash/error.hpp>

#ifndef WEBCPP_HASH_HAS_BITCOIN_CRYPTO
#error "Add /webcpp/hash//bitcoin_crypto to the program's Jamfile"
#endif

#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace webcpp::hash::accumulators {

/**
 MuHash over a multiset of byte strings. Repeated elements contribute repeatedly.
 Removing an absent element records a negative contribution. Membership is unknown.
*/
class muhash3072 {
    // Two 3072-bit factors. The implementation checks size, alignment and lifetime.
    alignas(8) std::byte state_[2 * (3072 / 8)];

    muhash3072() noexcept;

public:
    using digest_type = std::array<std::uint8_t, 32>;

    /** Start at the identity or report a backend initialization failure. */
    [[nodiscard]] static boost::system::result<muhash3072> make() noexcept;

    muhash3072(muhash3072 const&) noexcept;
    muhash3072& operator=(muhash3072 const&) noexcept;

    /** Each span is a single element, including an empty span. */
    muhash3072& insert(std::span<std::uint8_t const> item) noexcept;
    muhash3072& remove(std::span<std::uint8_t const> item) noexcept;

    /** Add or subtract an independently accumulated partition. */
    muhash3072& operator+=(muhash3072 const& other) noexcept;
    muhash3072& operator-=(muhash3072 const& other) noexcept;

    friend muhash3072 operator+(muhash3072 a, muhash3072 const& b) noexcept {
        a += b;
        return a;
    }

    friend muhash3072 operator-(muhash3072 a, muhash3072 const& b) noexcept {
        a -= b;
        return a;
    }

    /** Return the raw digest in wire order, keeping the accumulator usable. */
    [[nodiscard]] digest_type digest() const noexcept;
};

}  // namespace webcpp::hash::accumulators

#endif
