// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_EVENTS_HPP
#define WEBCPP_BENCODE_EVENTS_HPP

#include <webcpp/bencode/config.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <webcpp/bencode/options.hpp>

namespace webcpp::bencode {

/** Reader events for documents, scalar fragments, whole keys and containers. */
enum class event_kind {
    document_begin,
    document_end,
    integer_begin,
    integer_part,
    integer_end,
    bytes_begin,
    bytes_part,
    bytes_end,
    key,
    list_begin,
    list_end,
    dictionary_begin,
    dictionary_end
};

/** A provisional observation that cannot establish document validity on its own. */
struct event {
    /** Which callback the parser is delivering. */
    event_kind type{};
    /** Key bytes or a scalar fragment, valid only through the callback.

        Integer parts together preserve the sign and every digit. */
    bytes_view data{};
    /** Absolute byte offset of the opening marker or first length digit. */
    std::size_t begin{};
    /** Exclusive physical input position reached by this event. */
    std::size_t end{};
    /** Original start of the scalar payload, including a possible minus sign. */
    std::size_t payload{};
    /** Elements or pairs at container end, declared byte count for keys and strings. */
    std::size_t count{};
    /** Redundant leading zero in the length of this key or byte string. */
    bool nonminimal{};
};

/** Handler action after accepting an event, permitting continuation, pause or termination. */
enum class flow { next, pause, stop };

/** The next action available to a caller supplying input. */
enum class parse_status { need_input, paused, item_complete };

/** Progress on one call, with end of input confirmed by finish() in document mode. */
struct progress {
    /** Bytes accepted from this argument, leaving any suffix to the caller. */
    std::size_t consumed{};
    /** Paused means that the event was accepted exactly once. */
    parse_status status{};
};

/** A synchronous receiver for provisional Bencode events.

    A receiver may copy the data, or process it before returning. It must
    preserve the input and workspace and must not reenter the reader.
    @tparam H A callable with a result for each read-only event.
*/
template <class H>
concept event_handler_for = requires(H& h, event const& e) {
    { h(e) } -> std::same_as<result<flow>>;
};

/** Parser states recorded in diagnostic::state, including the two workspace failures. */
enum class parser_state : std::uint8_t {
    document_begin,
    value,
    integer,
    length,
    payload,
    bytes_end,
    document_end,
    complete,
    frame_storage,
    key_storage
};

/** One slot of caller-supplied storage per simultaneously open container.

    The parser initializes every slot before use. Its contents are private. */
struct parser_frame {
    /** List or dictionary. */
    kind type;
    /** Opening delimiter position. */
    std::size_t begin;
    /** Completed elements or pairs. */
    std::size_t count;
    /** Base of the active key in streaming scratch. */
    std::size_t base;
    /** Previous key's payload offset in the stable source, if any. */
    std::size_t previous_offset;
    /** Previous key length in the corresponding storage. */
    std::size_t previous_size;
    /** A dictionary key has arrived and still needs its value. */
    bool pending;
};

/** Exclusive storage for one reader.

    Buffers must be disjoint from each
    other and the input and remain available until reset or destruction. */
struct parser_workspace {
    /** One slot per open list or dictionary. */
    std::span<parser_frame> frames{};
    /** Active outer keys plus the current dictionary's previous and next key.

        Reading a single stable buffer borrows its keys and skips this buffer. */
    buffer keys{};
};

}  // namespace webcpp::bencode

#endif
