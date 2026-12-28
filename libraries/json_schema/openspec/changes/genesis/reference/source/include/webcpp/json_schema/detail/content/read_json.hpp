// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** The JSON of `contentMediaType`: read into the validation's own storage, and freed at once. */
#ifndef WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_READ_JSON_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_READ_JSON_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/json/json_resource.hpp>
#include <webcpp/json_schema/detail/json/value_arena.hpp>
#include <webcpp/json_schema/json/parse.hpp>

#include <boost/json/parse_options.hpp>
#include <boost/json/parser.hpp>
#include <boost/json/storage_ptr.hpp>
#include <boost/json/value.hpp>
#include <boost/system/error_code.hpp>

#include <cstddef>
#include <memory_resource>
#include <string_view>

namespace webcpp::json_schema::detail {

/**
 Reads `text`, one whole JSON document, into `into`, as @ref parse does, with precise numbers and
 at most `max_depth` levels, since the parser recurses.

 Tip: `boost::json::parse` would take its scratch from the default resource; a parser takes it
 from the storage it is made with, and the value's from another.

 @param text The text.
 @param max_depth The levels of arrays and objects it reads.
 @param scratch The resource of the parser's stack, given back before the return.
 @param into The value to replace, in the storage the document is made in.
 @return Nothing, or Boost.JSON's error, `boost::json::error::too_deep` among them, and `into` as
 it was.
 @throws std::bad_alloc When a resource throws it; without exceptions, the program ends.
*/
inline boost::system::error_code read_json(std::string_view text, std::size_t max_depth,
                                           std::pmr::memory_resource& scratch,
                                           boost::json::value& into) {
    boost::json::parse_options options = default_parse_options();
    options.numbers = boost::json::number_precision::precise;
    options.max_depth = max_depth;
    json_resource stack(scratch);
    boost::json::parser parser(boost::json::storage_ptr(&stack), options);
    parser.reset(into.storage());
    boost::system::error_code failed;
    parser.write(text, failed);
    if (!failed) {
        into = parser.release();
    }
    return failed;
}

/**
 A document read from a string of the instance, in an arena of its own, which frees it at once,
 however deep: no value of it is destroyed one by one.
*/
struct decoded_document {
    /** A null value, whose arena takes its blocks from `resource`. */
    explicit decoded_document(std::pmr::memory_resource& resource)
        : arena(resource), value(boost::json::storage_ptr(&arena)) {}

    /** The storage of the value, declared first so that it dies last. */
    arena_resource arena;

    /** The document. */
    boost::json::value value;
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_CONTENT_READ_JSON_HPP
