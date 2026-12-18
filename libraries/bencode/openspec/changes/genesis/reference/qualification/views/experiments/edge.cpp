// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <cassert>
#include <iostream>
#include <memory_resource>
#include <string>
#include <webcpp/bencode/views.hpp>
namespace be = webcpp::bencode;

int main() {
    auto check = [](std::string const& s, std::size_t count) {
        auto d = be::views::parse_view(be::as_bytes(s));
        assert(d);
        assert(d->token_count() == count);
        auto root = d->root();
        assert(root.encoded_size() == s.size());
        std::size_t vals = 1;
        for (auto v : be::views::descendants(root)) {
            ++vals;
            auto lo = v.source_range().begin.value;
            auto len = v.encoded_size();
            assert(lo + len <= s.size());
            assert(s.substr(lo, len) == be::as_text(v.encoded_bytes()));
        }
        if (s[0] == 'l')
            assert(vals == count);
    };
    check("0:", 1);
    check("de", 1);
    check("le", 1);
    check("li-7ei10e0:e", 4);
    check(std::string(64, 'l') + std::string(64, 'e'), 64);
    check("d0:le1:ad1:xlee1:bdee", 9);
    std::string s = "l";
    for (int i = 0; i < 260000; ++i)
        s += "le";
    s += "e";
    check(s, 260001);
    auto doc = be::views::parse_view(be::as_bytes(s));
    assert(doc && doc->root().try_as_array()->size() == 260000);
    std::size_t length = (1u << 26) - 9;
    s = std::to_string(length) + ":" + std::string(length, 'x');
    check(s, 1);
    auto max = be::views::parse_view(be::as_bytes(s));
    assert(max->root().try_as_byte_string()->size() == length);
    std::cout << "Boundary probes passed" << std::endl;
}
