// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_SINK_HPP
#define WEBCPP_MESSAGE_PACK_SINK_HPP

#include <webcpp/message_pack/config.hpp>

#include <webcpp/wire/sink.hpp>

namespace webcpp::message_pack {

/** A synchronous destination that accepts a whole span or reports an error.

    The same contract as webcpp::wire::byte_sink: `write(byte_view, ec)`
    commits all of the span or none of it. A sink that also models
    webcpp::wire::borrowing_sink, such as wire::packet_sink, receives str,
    bin and ext payloads through `write_borrowed`, so the caller keeps those
    bytes alive until the sink has delivered them.
    @tparam S Sink type.
*/
template <class S>
concept byte_sink = wire::byte_sink<S>;

/** Fill caller storage; a span that does not fit reports wire::errc::insufficient_buffer. */
using span_sink = wire::span_sink;

/** Count bytes without storing them, to size an output before writing it. */
using count_sink = wire::count_sink;

/** Append to a growable container such as std::string or std::vector<std::byte>.
    @tparam Container The destination type.
*/
template <class Container>
using append_sink = wire::append_sink<Container>;

}  // namespace webcpp::message_pack

#endif  // WEBCPP_MESSAGE_PACK_SINK_HPP
