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

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace webcpp::bson {

/** Encode one application value as a complete BSON document.

    The pull serializer produces the bytes: one sizing pass validates the
    source, records every length and gives the exact size, and one writing
    pass emits the bytes straight into the result, allocated once. Allocation and application
   exceptions propagate.
    @tparam T A described record or a dynamic map.
    @param value Source kept unchanged during the call.
    @param ec Cleared on success, otherwise the first failure.
    @param options Limits, map order and the plan's resource.
    @return The document, or an empty vector on failure.
*/
template <adapters::document_source T>
[[nodiscard]] std::vector<std::byte> serialize(T const& value, boost::system::error_code& ec,
                                               serialize_options const& options = {}) {
    // The first read runs the sizing plan, which reports the exact size: the
    // rest is read straight into the result, allocated once.
    std::size_t planned = 0;
    auto with_size = options;
    with_size.planned_size = &planned;
    serializer sr;
    sr.reset(std::addressof(value), with_size);
    std::array<std::byte, 64> head{};
    auto const first = sr.read(head, ec);
    if (ec) {
        return {};
    }
    if (options.planned_size) {
        *options.planned_size = planned;
    }
    std::vector<std::byte> out(planned);
    std::ranges::copy(first, out.begin());
    std::size_t used = first.size();
    while (!sr.done()) {
        if (used == out.size()) {
            ec = make_error_code(errc::invalid_state);
            return {};
        }
        used += sr.read(std::span<std::byte>(out).subspan(used), ec).size();
        if (ec) {
            return {};
        }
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
    if (ec) {
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    }
    return out;
}
#endif

}  // namespace webcpp::bson

#endif  // WEBCPP_BSON_ADAPTERS_HPP
