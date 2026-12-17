// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_PARSE_HPP
#define WEBCPP_BENCODE_PARSE_HPP

#include <webcpp/bencode/config.hpp>

#include <array>
#include <webcpp/bencode/stream_parser.hpp>
#include <webcpp/bencode/validate.hpp>

namespace webcpp::bencode {

/** A single owned value and the byte count through its final octet.
 @tparam A Allocator type of the parsed value.
*/
template <class A = default_allocator>
struct prefix_result {
    /** The validated first value. */
    basic_value<A> value;
    /** Position immediately after the first complete value. */
    std::size_t consumed{};
};

namespace detail {
/** Drives the owning builder from the shared stable-buffer reader. */
template <class A>
result<prefix_result<A>> build(bytes_view input, parse_options options, A const& alloc) {
    dom_builder<A, true> builder(alloc, input);
    auto parsed = read_all(builder, input, options);
    if (!parsed)
        return parsed.error();
    auto root = builder.take();
    if (!root)
        return root.error();
    return prefix_result<A>{std::move(*root), parsed->consumed};
}
}  // namespace detail

/** Consume one canonical document.
 @tparam A Allocator type for the returned tree.
 @param input Complete encoded source, borrowed only for the call.
 @param options Logical limits with strict document framing.
 @param alloc Storage provider for the tree and builder.
 @return The independent root or a located diagnostic.
 @note Use inspect_view to retain the original spelling of a legacy length.
*/
template <class A = default_allocator>
result<basic_value<A>> parse(bytes_view input, parse_options options = {}, A const& alloc = {}) {
    if (options.policy != parsing_mode::strict || options.mode != framing::document)
        return fail(errc::invalid_argument);
    auto r = detail::build(input, options, alloc);
    if (!r)
        return r.error();
    return std::move(r->value);
}

/** Read a complete document from a single-pass range of octets.
 @tparam R Range supplying bytes in wire order.
 @tparam A Allocator type for the returned tree.
 @param source Input consumed synchronously using streaming workspace when noncontiguous.
 @param options Logical limits with strict document framing.
 @param alloc Storage provider for the tree and builder.
 @return The independent root or a located diagnostic.
*/
template <byte_input_range R, class A = default_allocator>
    requires(!std::same_as<std::remove_cvref_t<R>, bytes_view>)
result<basic_value<A>> parse(R&& source, parse_options options = {}, A const& alloc = {}) {
    if constexpr (std::ranges::contiguous_range<R> && std::ranges::sized_range<R>) {
        return parse(bytes_view(source), options, alloc);
    } else {
        if (options.mode != framing::document || options.policy != parsing_mode::strict)
            return fail(errc::invalid_argument);
        basic_stream_parser<A> reader(options, alloc);
        for (std::byte octet : source) {
            auto r = reader.write({&octet, 1});
            if (!r)
                return r.error();
        }
        auto r = reader.finish();
        if (!r)
            return r.error();
        return reader.release();
    }
}

/** Stop at the first complete value, even when another value follows.
 @tparam A Allocator type for the returned tree.
 @param input Encoded value and optional suffix.
 @param opts Logical limits with strict validation.
 @param alloc Storage provider for the tree and builder.
 @return The root and the exact byte count consumed, or a diagnostic.
*/
template <class A = default_allocator>
result<prefix_result<A>> parse_prefix(bytes_view input, parse_options opts = {},
                                      A const& alloc = {}) {
    if (opts.policy != parsing_mode::strict)
        return fail(errc::invalid_argument);
    opts.mode = framing::prefix;
    return detail::build(input, opts, alloc);
}

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_PARSE_HPP
