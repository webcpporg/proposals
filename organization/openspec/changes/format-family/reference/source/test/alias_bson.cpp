// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The data_formats spelling of bson names the same entities and imports no other format.

#include <webcpp/data_formats/bson.hpp>

#ifdef WEBCPP_BENCODE_CONFIG_HPP
#error <webcpp/data_formats/bson.hpp> imported bencode
#endif
#ifdef WEBCPP_CBOR_CONFIG_HPP
#error <webcpp/data_formats/bson.hpp> imported cbor
#endif
#ifdef WEBCPP_MESSAGE_PACK_CONFIG_HPP
#error <webcpp/data_formats/bson.hpp> imported message_pack
#endif
#ifdef WEBCPP_UBJSON_CONFIG_HPP
#error <webcpp/data_formats/bson.hpp> imported ubjson
#endif
#ifdef WEBCPP_CSV_CONFIG_HPP
#error <webcpp/data_formats/bson.hpp> imported csv
#endif

#include <type_traits>

namespace fam = webcpp::data_formats::bson;

static_assert(std::is_same_v<fam::errc, ::webcpp::bson::errc>);

int main() {
    // Argument-dependent lookup finds the owner's make_error_code through the alias.
    auto ec = make_error_code(fam::errc{});
    return ec.category().name() == ::webcpp::bson::make_error_code(::webcpp::bson::errc{}).category().name() ? 0 : 1;
}
