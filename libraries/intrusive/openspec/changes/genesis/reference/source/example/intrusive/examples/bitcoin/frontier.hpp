// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Bind the Bitcoin example to a Merkle frontier. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_BITCOIN_FRONTIER_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_BITCOIN_FRONTIER_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/bitcoin/merkle.hpp>
#include <webcpp/intrusive/incremental_tree.hpp>
#include <webcpp/intrusive/trees/options.hpp>

namespace webcpp::intrusive::examples::bitcoin {
/// Configure a Bitcoin frontier with one SHA-256 provider.
///
/// @tparam Crypto Provider for both Bitcoin hash rounds.
/// @tparam Options Additional frontier options such as counter width.
template <class Crypto, class... Options>
using basic_bitcoin_frontier =
    webcpp::intrusive::basic_incremental_tree<commitment, Options...,
                                              reduction<basic_bitcoin<Crypto>>>;

/// Ready-to-bind Bitcoin frontier using the default SHA-256 backend.
using bitcoin_frontier = webcpp::intrusive::basic_incremental_tree<commitment, reduction<bitcoin>>;
}  // namespace webcpp::intrusive::examples::bitcoin
#endif
