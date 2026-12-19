// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_WIRE_BRIDGE_HPP
#define WEBCPP_WIRE_BRIDGE_HPP

#include <webcpp/wire/config.hpp>

#include <webcpp/wire/error.hpp>
#include <webcpp/wire/event.hpp>
#include <webcpp/wire/visitor.hpp>

#include <boost/system/error_code.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

namespace webcpp::wire {

/** Forward one generic event to a format's event writer, checking for loss.

    An event writer is a thin adapter over a push encoder. It declares only
    the operations its format can represent exactly:
    `begin_array(count)`, `end_array()`, `begin_map(count)`, `end_map()`,
    `null()`, `undefined()`, `boolean(b)`, `integer(negative, argument)` (or
    `integer(negative, argument, subtype)` to receive the producer's width code),
    `decimal(text)`, `floating(width, bits)`, `text(s)`, `bytes(b)`, `tag(n)`,
    `extension(type, payload)` and `native(type, encoding)`, each returning a
    result contextually convertible to bool, plus `error_of(result)`. A count
    is std::optional: a writer that needs a count refuses nullopt. An event
    the writer lacks, a fragment (`partial`), or a value outside the target's
    domain is reported as unsupported_value and nothing is written for it.
    @param e Event to forward.
    @param w Event writer.
    @param ec Set on refusal or encoder failure.
    @return flow::next.
*/
template <class W>
flow forward(event const& e, W& w, boost::system::error_code& ec) {
    auto finish = [&](auto const& r) {
        if (!r)
            ec = w.error_of(r);
        return flow::next;
    };
    auto refuse = [&] {
        ec = make_error_code(errc::unsupported_value);
        return flow::next;
    };
    if (e.partial)
        return refuse();
    switch (e.kind) {
        case event_kind::begin_array:
            if constexpr (requires { w.begin_array(e.count); })
                return finish(w.begin_array(e.count));
            break;
        case event_kind::end_array:
            if constexpr (requires { w.end_array(); })
                return finish(w.end_array());
            break;
        case event_kind::begin_map:
            if constexpr (requires { w.begin_map(e.count); })
                return finish(w.begin_map(e.count));
            break;
        case event_kind::end_map:
            if constexpr (requires { w.end_map(); })
                return finish(w.end_map());
            break;
        case event_kind::null:
            if constexpr (requires { w.null(); })
                return finish(w.null());
            break;
        case event_kind::undefined:
            if constexpr (requires { w.undefined(); })
                return finish(w.undefined());
            break;
        case event_kind::boolean:
            if constexpr (requires { w.boolean(true); })
                return finish(w.boolean(e.argument != 0));
            break;
        case event_kind::integer:
            // A writer that distinguishes integer widths (BSON int32 and int64) receives
            // the producer's subtype; others receive the value alone.
            if constexpr (requires { w.integer(e.negative, e.argument, e.subtype); }) {
                return finish(w.integer(e.negative, e.argument, e.subtype));
            } else if constexpr (requires { w.integer(e.negative, e.argument); }) {
                return finish(w.integer(e.negative, e.argument));
            }
            break;
        case event_kind::decimal:
            if constexpr (requires { w.decimal(std::string_view{}); })
                return finish(w.decimal(as_text(e.data)));
            break;
        case event_kind::floating:
            if constexpr (requires { w.floating(e.width, e.argument); })
                return finish(w.floating(e.width, e.argument));
            break;
        case event_kind::text:
            if constexpr (requires { w.text(std::string_view{}); })
                return finish(w.text(as_text(e.data)));
            break;
        case event_kind::bytes:
            if constexpr (requires { w.bytes(e.data); })
                return finish(w.bytes(e.data));
            break;
        case event_kind::tag:
            if constexpr (requires { w.tag(e.argument); })
                return finish(w.tag(e.argument));
            break;
        case event_kind::extension:
            if constexpr (requires { w.extension(e.subtype, e.data); })
                return finish(w.extension(e.subtype, e.data));
            break;
        case event_kind::native:
            if constexpr (requires { w.native(e.subtype, e.data); })
                return finish(w.native(e.subtype, e.data));
            break;
    }
    return refuse();
}

/** Present an event writer as a visitor, so a cursor pump writes into an encoder.
    @tparam W Event writer.
*/
template <class W>
struct encoder_visitor {
    /** The borrowed event writer. */
    W& writer;

    /** Forward one event with loss checking. */
    flow operator()(event const& e, boost::system::error_code& ec) {
        return wire::forward(e, writer, ec);
    }
};

}  // namespace webcpp::wire

#endif  // WEBCPP_WIRE_BRIDGE_HPP
