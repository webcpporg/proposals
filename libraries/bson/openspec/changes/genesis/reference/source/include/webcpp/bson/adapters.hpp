// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BSON_ADAPTERS_HPP
#define WEBCPP_BSON_ADAPTERS_HPP

#include <webcpp/bson/config.hpp>

#include <webcpp/bson/adapters/binding.hpp>
#include <webcpp/bson/adapters/event_writer.hpp>
#include <webcpp/bson/adapters/parse_into.hpp>
#include <webcpp/bson/adapters/project.hpp>
#include <webcpp/bson/adapters/writer.hpp>
#include <webcpp/bson/error.hpp>
#include <webcpp/bson/options.hpp>
#include <webcpp/bson/serializer.hpp>

#include <boost/assert/source_location.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/system_error.hpp>

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace webcpp::bson {

/** Encode one application value as a complete BSON document.

    The pull serializer produces the bytes: one sizing pass validates the
    source and records every length, one writing pass emits the bytes
    straight into the result, which owns them. Allocation and application exceptions propagate.
    @tparam T A described record or a dynamic map.
    @param value Source kept unchanged during the call.
    @param ec Cleared on success, otherwise the first failure.
    @param options Limits, map order and the plan's resource.
    @return The document, or an empty vector on failure.
*/
template <adapters::document_source T>
[[nodiscard]] std::vector<std::byte> serialize(T const& value, boost::system::error_code& ec,
                                               serialize_options const& options = {}) {
    serializer sr;
    sr.reset(std::addressof(value), options);
    // Read straight into the result, doubling its size when it is full.
    std::vector<std::byte> out(256);
    std::size_t used = 0;
    while (!sr.done()) {
        if (used == out.size())
            out.resize(out.size() * 2);
        used += sr.read(std::span<std::byte>(out).subspan(used), ec).size();
        if (ec)
            return {};
    }
    out.resize(used);
    ec.clear();
    return out;
}

#ifndef WEBCPP_BSON_NO_EXCEPTIONS
/** Encode one application value, throwing boost::system::system_error on failure.
    @tparam T A described record or a dynamic map.
    @param value Source kept unchanged during the call.
    @param options Limits, map order and the plan's resource.
    @return The document.
*/
template <adapters::document_source T>
[[nodiscard]] std::vector<std::byte> serialize(T const& value,
                                               serialize_options const& options = {}) {
    boost::system::error_code ec;
    auto out = bson::serialize(value, ec, options);
    if (ec)
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    return out;
}
#endif

}  // namespace webcpp::bson

#endif  // WEBCPP_BSON_ADAPTERS_HPP
