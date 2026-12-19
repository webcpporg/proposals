// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The data_formats spelling of bencode names the same entities and imports no other format.

#include <webcpp/data_formats/bencode.hpp>

#ifdef WEBCPP_CBOR_CONFIG_HPP
#error <webcpp/data_formats/bencode.hpp> imported cbor
#endif
#ifdef WEBCPP_MESSAGE_PACK_CONFIG_HPP
#error <webcpp/data_formats/bencode.hpp> imported message_pack
#endif
#ifdef WEBCPP_BSON_CONFIG_HPP
#error <webcpp/data_formats/bencode.hpp> imported bson
#endif
#ifdef WEBCPP_UBJSON_CONFIG_HPP
#error <webcpp/data_formats/bencode.hpp> imported ubjson
#endif
#ifdef WEBCPP_CSV_CONFIG_HPP
#error <webcpp/data_formats/bencode.hpp> imported csv
#endif

#include <type_traits>

namespace fam = webcpp::data_formats::bencode;

static_assert(std::is_same_v<fam::errc, ::webcpp::bencode::errc>);

int main() {
    // Argument-dependent lookup finds the owner's make_error_code through the alias.
    auto ec = make_error_code(fam::errc{});
    return ec.category().name() == ::webcpp::bencode::make_error_code(::webcpp::bencode::errc{}).category().name() ? 0 : 1;
}
