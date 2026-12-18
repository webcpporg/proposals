// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <string>
#include <vector>
#include <webcpp/bencode/views.hpp>
namespace be = webcpp::bencode;
using trace = std::vector<std::size_t>;

void DESCRIBE(std::string const& s, unsigned int lim, trace& out) {
    be::parse_options opt;
#ifdef RESERVE_HINT
    opt.initial_index_capacity = 8192;
#endif
    auto& l = opt.limits;
    switch (lim) {
        case 1: l.max_integer_digits = 0; break;
        case 2: l.max_integer_digits = 2; break;
        case 3: l.max_string_size = 0; break;
        case 4: l.max_string_size = 8; break;
        case 5: l.max_length_digits = 1; break;
        case 6: l.max_length_digits = 0; break;
        case 7: l.max_document_size = s.size() / 2; break;
        case 8: l.max_document_size = s.size() ? s.size() - 1 : 0; break;
        case 9: l.max_tokens = 3; break;
        case 10: l.max_depth = 1; break;
        case 11: l.max_dictionary_entries = 1; break;
        case 12: l.max_array_elements = 0; break;
        case 13: l.max_tokens = 17; break;
        case 14: l.max_tokens = 1; break;
    }
    auto bytes = be::as_bytes(s);
    auto result = be::views::parse_view(bytes, opt);
    out.clear();
    if (!result) {
        auto const& e = result.error();
        out = {0, static_cast<size_t>(e.code), e.offset.value, static_cast<size_t>(e.where),
               e.consumed};
        return;
    }
    out = {1, result->token_count()};
    auto visit = [&](be::views::value_view node) {
        auto r = node.source_range();
        out.insert(out.end(), {static_cast<size_t>(node.kind()), r.begin.value, r.end.value});
        if (node.is_integer()) {
            auto v = node.get_integer();
            out.insert(out.end(), {size_t(v.data() - s.data()), v.size()});
        } else if (node.is_byte_string()) {
            auto v = *node.try_as_byte_string();
            out.insert(out.end(), {size_t(v.data() - bytes.data()), v.size()});
        } else if (node.is_array()) {
            auto a = *node.try_as_array();
            out.push_back(a.size());
            for (auto child : a)
                out.push_back(child.source_range().begin.value);
        } else {
            auto o = *node.try_as_object();
            out.push_back(o.size());
            for (auto [k, v] : o)
                out.insert(out.end(), {size_t(k.data() - bytes.data()), k.size(),
                                       v.source_range().begin.value});
        }
    };
    visit(result->root());
    for (auto node : be::views::descendants(result->root()))
        visit(node);
}
