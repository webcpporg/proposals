// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_STREAM_PARSER_HPP
#define WEBCPP_BENCODE_STREAM_PARSER_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/basic_parser.hpp>
#include <webcpp/bencode/detail/build_value.hpp>

namespace webcpp::bencode {

/** Incremental, strict DOM consumer.

    The builder copies every borrowed part.
    Release requires a successful finish. Call reset before a second document.
    Any supplied workspace must survive this parser.
    @tparam A Allocator type for the result and construction buffers.
*/
template <class A = default_allocator>
class basic_stream_parser {
    detail::dom_builder<A> builder_;
    basic_parser<detail::dom_builder<A>> parser_;
    bool strict_;
    bool ready_ = false;
    bool released_ = false;

public:
    /** Creates a builder using local parsing workspace.
     @param opts Strict parsing options.
     @param a Allocator for construction and the resulting tree.
    */
    explicit basic_stream_parser(parse_options opts = {}, A const& a = {})
        : builder_(a), parser_(builder_, opts), strict_(opts.policy == parsing_mode::strict) {}

    /** Creates a builder using caller-supplied parsing workspace.
     @param opts Strict parsing options.
     @param a Allocator for construction and the resulting tree.
     @param workspace Exclusive frame and key storage retained by the reader.
    */
    basic_stream_parser(parse_options opts, A const& a, parser_workspace workspace)
        : builder_(a),
          parser_(builder_, opts, workspace),
          strict_(opts.policy == parsing_mode::strict) {}

    /** A partial builder cannot be copied. */
    basic_stream_parser(basic_stream_parser const&) = delete;
    /** A builder cannot rebind its active reader. */
    basic_stream_parser& operator=(basic_stream_parser const&) = delete;

    /** Consume a borrowed fragment, leaving any suffix to the caller.
     @param part Bytes available in this call.
     @return Consumption and status, or the first diagnostic.
    */
    result<progress> write(bytes_view part) {
        if (!strict_)
            return fail(errc::invalid_argument);
        if (ready_ || released_)
            return fail(errc::invalid_state);
        return parser_.write(part);
    }

    /** Signal physical end of input.
     @return Completion status or a diagnostic, including a possible truncation.
     @note An empty write alone never signals the end of input.
    */
    result<progress> finish() {
        if (!strict_)
            return fail(errc::invalid_argument);
        if (released_)
            return fail(errc::invalid_state);
        auto r = parser_.finish();
        ready_ = r && r->status == parse_status::item_complete;
        return r;
    }

    /** Transfer the validated root at most once.
     @return The completed tree or invalid_state when no finished root is available.
    */
    result<basic_value<A>> release() {
        if (!ready_)
            return fail(errc::invalid_state);
        ready_ = false;
        released_ = true;
        return builder_.take();
    }

    /** Discard a completed or partial document. */
    void reset() {
        parser_.reset();
        builder_.clear();
        ready_ = released_ = false;
    }
};

/** Incremental DOM consumer with the default allocator. */
using stream_parser = basic_stream_parser<>;

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_STREAM_PARSER_HPP
