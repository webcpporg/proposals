// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_OPTIONS_HPP
#define WEBCPP_BENCODE_OPTIONS_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/diagnostic.hpp>

namespace webcpp::bencode {

/** Logical budgets per root, independent of caller-provided physical storage. */
struct limits {
    std::size_t max_depth = 64;
    std::size_t max_document_size = 64 * 1024 * 1024;
    std::size_t max_string_size = 64 * 1024 * 1024;
    std::size_t max_output_size = 64 * 1024 * 1024;
    std::size_t max_integer_digits = 4096;
    std::size_t max_length_digits = 20;
    std::size_t max_tokens = 1048576;
    std::size_t max_list_elements = 262144;
    std::size_t max_dictionary_entries = 262144;
    std::size_t max_key_bytes = 1024 * 1024;
};

/** A whole document or the first value in a larger frame. */
enum class framing { document, prefix };
/** Only inspection may retain a redundant length spelling. */
enum class parsing_mode { strict, inspect };

struct parse_options {
    bencode::limits limits{};
    framing mode = framing::document;
    parsing_mode policy = parsing_mode::strict;
};

struct serialize_options {
    bencode::limits limits{};
};

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_OPTIONS_HPP
