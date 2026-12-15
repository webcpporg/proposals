// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_MERKLE_HPP
#define WEBCPP_BITCOIN_MERKLE_HPP

#include <webcpp/hash/config.hpp>
#include <webcpp/hash/error.hpp>

#include <boost/system/result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace webcpp::bitcoin::merkle {

struct root_result {
    std::array<std::uint8_t, 32> root{};
    bool mutated{};
};

/**
 Fold consecutive 32-byte hashes in wire order using the caller's storage.
 Invalid sizes leave the bytes intact. Empty input produces the zero root.
 A true mutation flag means a pair of real siblings matched at some level.
 A block verifier must check the flag as well as the root.
*/
[[nodiscard]] boost::system::result<root_result> root_in_place(
    std::span<std::uint8_t> hashes) noexcept;

}  // namespace webcpp::bitcoin::merkle
#endif
