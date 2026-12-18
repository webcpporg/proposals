// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_MATERIALIZE_HPP
#define WEBCPP_BENCODE_MATERIALIZE_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/views.hpp>

namespace webcpp::bencode::views {

/** Explicitly copy a validated subtree.

    The new tree discards redundant lengths. The source retains its original spelling.
    This reference traverses the slice again using the same grammar.
    @tparam A Allocator type for the new tree.
    @param input Indexed subtree whose source and records remain live during the call.
    @param alloc Destination allocator.
    @param budget Limits applied to this subtree independently of its former parent.
    @return The independent value or a diagnostic relative to the selected slice.
*/
template <class A = default_allocator>
result<basic_value<A>> materialize(value_view input, A const& alloc = {}, limits budget = {}) {
    parse_options opts{budget, framing::document, parsing_mode::inspect};
    auto r = bencode::detail::build(input.encoded_bytes(), opts, alloc);
    if (!r)
        return r.error();
    return std::move(r->value);
}

}  // namespace webcpp::bencode::views

#endif  // WEBCPP_BENCODE_MATERIALIZE_HPP
