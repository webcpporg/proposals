// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_EXAMPLES_BITCOIN_FIXTURE_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_BITCOIN_FIXTURE_HPP
#include <webcpp/intrusive/config.hpp>

#include <intrusive/examples/bitcoin/merkle.hpp>
#include <webcpp/intrusive/error.hpp>
#include "../support/sequence_fixture.hpp"

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace example::bitcoin {
using boost::system::result;
using example::digest;
using example::from_hex;
using webcpp::intrusive::examples::bitcoin::commitment;
using webcpp::intrusive::examples::bitcoin::duplicate;
using webcpp::intrusive::examples::bitcoin::empty;
using webcpp::intrusive::examples::bitcoin::hash_pair;
using webcpp::intrusive::examples::bitcoin::parent;

constexpr digest anchor() {
    return from_hex("2740649f88688e32e5e55053398a26bdb9900d6c4f82f5015f80c0775d20e9e7");
}

// The example retains its five leaves. A node store can answer the same lookup directly.
struct level_reader {
    std::array<digest, 5> txids;

    result<digest> operator()(std::size_t node_height, std::size_t node_index) const {
        auto node_level = txids;
        auto level_size = node_level.size();
        for (std::size_t child_height = 0; child_height < node_height; ++child_height) {
            if (level_size < 2) {
                return webcpp::intrusive::error::missing_node;
            }
            for (std::size_t left_index = 0; left_index < level_size; left_index += 2) {
                auto const right_index = std::min(level_size - 1, left_index + 1);
                auto next_value =
                    hash_pair(child_height, node_level[left_index], node_level[right_index]);
                if (!next_value) {
                    return next_value.error();
                }
                node_level[left_index / 2] = *next_value;
            }
            level_size = (level_size + 1) / 2;
        }
        if (node_index >= level_size) {
            return webcpp::intrusive::error::missing_node;
        }
        return node_level[node_index];
    }
};
}  // namespace example::bitcoin
#endif
