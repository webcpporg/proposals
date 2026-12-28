// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_JSON_SCHEMA_DETAIL_JSON_READS_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_JSON_READS_HPP

#include <webcpp/json_schema/config.hpp>

#include <boost/json/value.hpp>

#include <cstddef>
#include <string_view>

namespace webcpp::json_schema::detail {

/**
 What @ref equal and @ref hash tell of what they read, as they read it, to one who counts it: here,
 nobody. A walk may end at the first difference, so that only the walk knows what it has read.
*/
struct uncounted_reads {
    /** The value `v` was read, and its text when it is a string. */
    void value(const boost::json::value& /*v*/) const noexcept {}

    /** A member's name was looked for in another object, or hashed. */
    void name(std::string_view /*name*/) const noexcept {}

    /** `n` items of an array were kept to be read. */
    void items(std::size_t /*n*/) const noexcept {}
};

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_JSON_READS_HPP
