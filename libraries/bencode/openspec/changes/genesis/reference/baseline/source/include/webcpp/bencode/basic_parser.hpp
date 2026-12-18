// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_BASIC_PARSER_HPP
#define WEBCPP_BENCODE_BASIC_PARSER_HPP

#include <webcpp/bencode/config.hpp>

#include <array>
#include <webcpp/bencode/detail/reader.hpp>

namespace webcpp::bencode {

/** Incremental reader of disposable byte fragments.

    The receiver and any external workspace must outlive the parser. Every
    call is synchronous. Callback data expires when the receiver returns.
    Pausing acknowledges one event. Re-submit the unconsumed suffix to resume.
    Failure, including a handler stop, persists until reset. Neither the parser
    nor the validation machinery allocates. The receiver controls its own costs.
    @tparam H The borrowed event receiver.
*/
template <event_handler_for H>
class basic_parser {
    std::array<parser_frame, 64> frames_;
    std::array<std::byte, 4096> keys_;
    detail::reader<H> reader_;

public:
    /** Use 64 internal frames and 4096 bytes for simultaneously live keys.
     @param handler Event receiver retained by reference.
     @param opts Logical limits, validation policy and framing.
    */
    explicit basic_parser(H& handler, parse_options opts = {}) noexcept
        : reader_(handler, opts, {frames_, keys_}) {}

    /** Replace both buffers with caller storage.
     @param handler Event receiver retained by reference.
     @param opts Logical limits, validation policy and framing.
     @param work Exclusive buffers with no fallback on exhaustion.
    */
    basic_parser(H& handler, parse_options opts, parser_workspace work) noexcept
        : reader_(handler, opts, work) {}

    /** A reader cannot copy its active workspace. */
    basic_parser(basic_parser const&) = delete;
    /** A reader cannot rebind its workspace. */
    basic_parser& operator=(basic_parser const&) = delete;

    /** Consume a fragment.

        Empty input permits pending events and does not mark EOF.
        @param input Read-only bytes, disjoint from the parser workspace.
        @return Per-call consumption and status, or the first diagnostic.
    */
    [[nodiscard]] result<progress> write(bytes_view input) { return reader_.consume(input, false); }

    /** Signal EOF.

        Repeat after a pause to drain accepted zero-byte transitions.
        @return Completion, a pause, or a diagnostic identifying any truncation.
    */
    [[nodiscard]] result<progress> finish() { return reader_.consume({}, true); }

    /** Start another root with the same handler, options and workspace.

        No callback is made. The caller resets any state held by the receiver.
    */
    void reset() noexcept { reader_.reset(); }
};

}  // namespace webcpp::bencode

#endif
