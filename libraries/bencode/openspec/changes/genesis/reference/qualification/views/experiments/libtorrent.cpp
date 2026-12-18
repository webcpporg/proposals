// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <cstring>
#include <libtorrent/bdecode.hpp>
#include "api.hpp"

namespace study {
namespace {
using node = libtorrent::bdecode_node;

// Candidate bytes can occur in a string. Only actual integers are subject to this rule.
bool negative_zero_prefix(node const& v) {
    switch (v.type()) {
        case node::int_t: {
            auto s = v.data_section();
            return s[1] == '-' && s[2] == '0';
        }
        case node::dict_t:
            for (int i = 0, n = v.dict_size(); i < n; ++i)
                if (negative_zero_prefix(v.dict_at(i).second))
                    return true;
            break;
        case node::list_t:
            for (int i = 0, n = v.list_size(); i < n; ++i)
                if (negative_zero_prefix(v.list_at(i)))
                    return true;
            break;
        default: break;
    }
    return false;
}

template <bool audit>
void visit(node const& v, sink<audit>& s, bool key = false) {
    auto data = v.data_section();
    auto p = data.data();
    auto const type = v.type();
    if (type == node::dict_t) {
        int n = v.dict_size();
        s.visit(tag::object, p, data.size(), nullptr, 0, n);
        for (int i = 0; i < n; ++i) {
            auto pair = v.dict_at_node(i);
            visit(pair.first, s, true);
            visit(pair.second, s);
        }
    } else if (type == node::list_t) {
        int n = v.list_size();
        s.visit(tag::array, p, data.size(), nullptr, 0, n);
        for (int i = 0; i < n; ++i)
            visit(v.list_at(i), s);
    } else if (type == node::int_t) {
        s.visit(tag::integer, p, data.size(), p + 1, data.size() - 2, 0);
    } else {
        auto str = v.string_value();
        s.visit(key ? tag::key : tag::bytes, p, data.size(), str.data(), str.size(), 0);
    }
}

template <bool full, bool matched = false>
struct peer {
    using doc = node;

    static std::optional<node> parse(char const* p, size n) {
        if (n > wire_limit)
            return {};
        libtorrent::error_code ec;
        // The peer checks depth before consuming the closing delimiter.
        auto d =
            libtorrent::bdecode({p, std::ptrdiff_t(n)}, ec, nullptr, max_depth + 1, wire_limit);
        if (ec || d.data_section().size() != std::ptrdiff_t(n))
            return {};
        char error[128];
        if constexpr (matched) {
            if (d.has_aligned_error(error))
                return {};
        } else if (d.has_soft_error(error))
            return {};
        if constexpr (full) {
            if (::memmem(p, n, "i-0", 3) && negative_zero_prefix(d))
                return {};
        }
        return d;
    }

    template <bool audit>
    static void walk(node const& d, sink<audit>& s) {
        // Use a fresh view so the owning root's lazy size or cursor cache is never reused.
        auto root = d.non_owning();
        visit(root, s);
    }
};
}  // namespace

operation make_lt_matched() {
    return kernel<peer<false, true>>::bind("lt_matched");
}

operation make_lt_strict() {
    return kernel<peer<true>>::bind("lt_strict");
}

operation make_lt_soft() {
    return kernel<peer<false>>::bind("lt_soft");
}
}  // namespace study
