// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Bind the BEP 52 example to a Merkle frontier. */
#ifndef WEBCPP_INTRUSIVE_EXAMPLES_TORRENT_FRONTIER_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_TORRENT_FRONTIER_HPP

#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/torrent/merkle.hpp>
#include <webcpp/intrusive/merkle/frontier.hpp>

namespace webcpp::intrusive::examples::torrent {
/// Select the provider once for all blocks and parents of one file.
///
/// @tparam Crypto SHA-256 provider.
/// @tparam Options Additional frontier options such as counter width.
template <class Crypto, class... Options>
using basic_bittorrent_v2_frontier =
    webcpp::intrusive::merkle::frontier<basic_bittorrent_v2<Crypto>, Options...>;

/// Ready-to-bind BEP 52 frontier for a single file.
using bittorrent_v2_frontier = webcpp::intrusive::merkle::frontier<bittorrent_v2>;
}  // namespace webcpp::intrusive::examples::torrent
#endif
