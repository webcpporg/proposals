// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_ADAPTERS_EMIT_HPP
#define WEBCPP_BENCODE_ADAPTERS_EMIT_HPP
#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/adapters/record.hpp>

#include <iterator>
#include <memory>

namespace webcpp::bencode {
namespace adapters::detail {
/** Create a cursor that emits one encoder operation per call. */
template <bool Array, class Iterator, class End>
auto cursor(Iterator first, End last) {
    using S = schema<std::iter_value_t<Iterator>>;
    enum class step { start, open, key, value, close };
    return [it = first, end = last, i = std::size_t{},
            state = Array ? step::start : step::open](auto& writer) mutable -> result<void> {
        switch (state) {
            case step::start: state = step::open; return writer.begin_array();
            case step::open:
                if (it == end)
                    return writer.end_array();
                i = 0;
                state = step::key;
                return writer.begin_object();
            case step::key: state = step::value; return writer.key(S::names[i]);
            case step::value: {
                auto pos = i++;
                state = i == S::count ? step::close : step::key;
                return S::visit(*it, pos, [&](auto const& member) {
                    using M = std::remove_cvref_t<decltype(member)>;
                    if constexpr (number<M>)
                        return writer.integer(member);
                    else
                        return writer.bytes(as_bytes(member));
                });
            }
            case step::close:
                ++it;
                state = step::open;
                return writer.end_object();
        }
        return fail(errc::invalid_state);
    };
}
}  // namespace adapters::detail

/** Bind a flat described record or a forward range of stable records.

    Keep the source and all referenced elements alive and unchanged until the
    traversal finishes or is abandoned. Array order follows iteration. Object
    fields use compile-time byte order. No cursor step builds a document.
    Application overloads of bencode_cursor are found by argument-dependent
    lookup and must perform one encoder operation per successful step.
    @tparam T Described record or stable forward range of records.
    @param source Borrowed root, kept alive and unchanged until completion.
    @return A stateful cursor for one canonical traversal.
*/
template <adapters::detail::source T>
auto bencode_cursor(T const& source) {
    if constexpr (adapters::detail::record<T>) {
        auto first = std::addressof(source);
        return adapters::detail::cursor<false>(first, first + 1);
    } else {
        return adapters::detail::cursor<true>(std::ranges::begin(source), std::ranges::end(source));
    }
}
}  // namespace webcpp::bencode
#endif
