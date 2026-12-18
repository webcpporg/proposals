// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/views.hpp>
#include "api.hpp"
namespace be = webcpp::bencode;

namespace study {
namespace {
struct web {
    using doc = be::views::document_view;

    static auto parse(char const* p, size n) {
        be::parse_options opt;
#ifdef RESERVE_HINT
        opt.initial_index_capacity = 8192;
#endif
        opt.limits.max_document_size = wire_limit;
        opt.limits.max_depth = max_depth;
        opt.limits.max_integer_digits = digits;
        if (n > wire_limit)
            n = 0;
        auto d = be::views::parse_view(be::as_bytes(std::string_view{p, n}), opt);
        if (d && d->root().encoded_size() != n)
            throw std::logic_error("root extent");
        return d;
    }

    template <bool audit>
    static void visit(be::views::value_view v, sink<audit>& s, bool key = false) {
        auto data = v.encoded_bytes();
        auto p = reinterpret_cast<char const*>(data.data());
        if (v.is_array()) {
            auto a = *v.try_as_array();
            s.visit(tag::array, p, data.size(), nullptr, 0, a.size());
            for (auto x : a)
                visit(x, s);
        } else if (v.is_object()) {
            auto obj = *v.try_as_object();
            s.visit(tag::object, p, data.size(), nullptr, 0, obj.size());
            for (auto it = obj.begin(), end = obj.end(); it != end; ++it) {
                visit(it.key_node(), s, true);
                visit((*it).second, s);
            }
        } else {
            auto payload = v.payload_bytes();
            s.visit(key              ? tag::key
                    : v.is_integer() ? tag::integer
                                     : tag::bytes,
                    p, data.size(), reinterpret_cast<char const*>(payload.data()), payload.size(),
                    0);
        }
    }

    template <bool audit>
    static void walk(doc const& d, sink<audit>& s) {
        visit(d.root(), s);
    }
};
}  // namespace

operation FACTORY() {
    return kernel<web>::bind(LABEL);
}
}  // namespace study
