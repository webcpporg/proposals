// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_OPTIONS_HPP
#define WEBCPP_MESSAGE_PACK_OPTIONS_HPP

#include <webcpp/message_pack/config.hpp>

#include <cstddef>
#include <cstdint>

namespace webcpp::message_pack {

/** How the recognizer treats extensions of type -1. */
enum class timestamp_policy : std::uint8_t {
    /** A type -1 extension must be a valid 32, 64 or 96-bit timestamp. */
    validate,
    /** Type -1 extensions are opaque bytes like every other extension. */
    opaque,
};

/** How many roots a cursor reads from its input. */
enum class framing : std::uint8_t {
    /** Exactly one root and the end of input; trailing bytes are an error. */
    single,
    /** Zero or more complete roots back to back, as in a MessagePack stream. */
    sequence,
};

/** Budgets and policies of every reader: parser, cursor and views.

    Every budget applies to one root. A value that exceeds one fails with
    the matching error before anything is allocated or delivered for it.
*/
struct parse_options {
    /** Maximum number of simultaneously open arrays and maps. */
    std::size_t max_depth = 64;
    /** Maximum bytes of one root, from its marker to its last byte. */
    std::size_t max_input_bytes = 64 * 1024 * 1024;
    /** Maximum data bytes of one str, bin or ext value. */
    std::size_t max_payload_bytes = 64 * 1024 * 1024;
    /** Maximum number of values in one root, map keys and containers included. */
    std::size_t max_items = 1048576;
    /** Maximum declared element count of one array. */
    std::size_t max_array_elements = 262144;
    /** Maximum declared pair count of one map. */
    std::size_t max_map_pairs = 262144;
    /** Whether type -1 extensions must be valid timestamps. */
    timestamp_policy timestamps = timestamp_policy::validate;
    /** Initial record estimate of a growable view index; zero selects automatic growth. */
    std::size_t initial_index_capacity = 0;
};

/** The wire encoding the encoder produces. */
enum class encoding_profile : std::uint8_t {
    /** Minimal widths unless a width is requested; map keys in call order. */
    general,
    /** Library policy, not part of the specification: minimal widths only,
        and the keys of every map strictly increasing by their encoded bytes
        (unsigned bytewise, a prefix first), which also makes keys unique. */
    deterministic,
};

/** Budgets and policies of the encoder. */
struct encode_options {
    /** The encoding rules to enforce. */
    encoding_profile profile = encoding_profile::general;
    /** Compatibility mode of the specification: no str8 and no bin formats. */
    bool compatibility = false;
    /** Require well-formed UTF-8 in str values. */
    bool validate_utf8 = false;
    /** Whether type -1 extensions must hold valid timestamps. */
    timestamp_policy timestamps = timestamp_policy::validate;
    /** Maximum number of simultaneously open arrays and maps. */
    std::size_t max_depth = 64;
    /** Maximum bytes of one root. */
    std::size_t max_output_bytes = 64 * 1024 * 1024;
    /** Maximum bytes retained to compare keys under the deterministic profile;
        a larger key is output_limit_exceeded. */
    std::size_t max_key_bytes = 1024 * 1024;
};

}  // namespace webcpp::message_pack

#endif  // WEBCPP_MESSAGE_PACK_OPTIONS_HPP
