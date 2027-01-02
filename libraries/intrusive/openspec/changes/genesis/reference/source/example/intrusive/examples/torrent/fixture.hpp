// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_INTRUSIVE_EXAMPLES_TORRENT_FIXTURE_HPP
#define WEBCPP_INTRUSIVE_EXAMPLES_TORRENT_FIXTURE_HPP
#include <intrusive/examples/torrent/merkle.hpp>
#include <webcpp/intrusive/config.hpp>
#include <webcpp/intrusive/error.hpp>
#include "../support/sequence_fixture.hpp"

#include <boost/system/result.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace example::torrent {
using boost::system::result;
using example::digest;
using example::from_hex;
using webcpp::intrusive::examples::torrent::block_size;
using webcpp::intrusive::examples::torrent::file_result;
using webcpp::intrusive::examples::torrent::no_root;
using webcpp::intrusive::examples::torrent::pad_right;
using webcpp::intrusive::examples::torrent::padding;
using webcpp::intrusive::examples::torrent::parent;
using webcpp::intrusive::examples::torrent::rebuild;
using webcpp::intrusive::examples::torrent::work_space;
namespace wi = webcpp::intrusive;

constexpr digest anchor() {
    return from_hex("27e4ccf8e3d554bfce504235da1292c2c8beb24ba5b3e1cd62f41bd692517fbe");
}

// Byte i of this fixture is i modulo 251, regardless of fragment boundaries.
inline result<file_result> hash_file(std::size_t file_size, std::size_t piece_size,
                                     std::size_t fragment_size, std::span<digest> piece_layer) {
    auto const fill_bytes = [](std::size_t file_offset,
                               std::span<std::uint8_t> output_bytes) -> result<void> {
        for (auto& output_byte : output_bytes) {
            output_byte = static_cast<std::uint8_t>(file_offset++ % 251);
        }
        return {};
    };
    return webcpp::intrusive::examples::torrent::hash_file(file_size, piece_size, fragment_size,
                                                           piece_layer, fill_bytes);
}

// Read an eight-block padded layer for the aligned request example.
struct reader {
    std::array<digest, 8> blocks;

    result<digest> operator()(std::size_t node_height, std::size_t node_index) const {
        if (node_height > 3 || node_index >= (blocks.size() >> node_height)) {
            return wi::error::missing_node;
        }
        auto const count_here = std::size_t{1} << node_height;
        return rebuild(std::span(blocks).subspan(node_index * count_here, count_here), 0);
    }
};
}  // namespace example::torrent
#endif
