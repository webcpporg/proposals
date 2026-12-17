// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifdef USE_TEMME
// This release uses several GCC standard library declarations transitively.
#include <bits/stdc++.h>
#include <bencode/bencode.hpp>
#else
#include <libtorrent/bdecode.hpp>
#include <libtorrent/bencode.hpp>
#include <libtorrent/entry.hpp>
#endif
#include "cases.hpp"

int main() {
    sample::fixtures([](sample::fixture const& f) {
        using sample::observe;
        using sample::require;
#ifdef USE_TEMME
        auto input = std::string_view(f.input);
        auto value = bencode::decode_value(input);
        require(bencode::encode(value) == input);
        auto table = bencode::decode_view(input);
        require(table.get_root().bencoded_view() == input);
        f.measure("temme_index", [&] {
            auto index = bencode::decode_view(input);
            observe(index);
        });
        f.measure("temme_dom", [&] {
            auto root = bencode::decode_value(input);
            observe(root);
        });
        f.measure("temme_write", [&] { observe(bencode::encode(value)); });
#else
        namespace lt = libtorrent;
        auto parse = [&] {
            lt::error_code ec;
            auto root = lt::bdecode({f.input.data(), std::ssize(f.input)}, ec);
            require(!ec && root.data_section().size() == std::ssize(f.input));
            return root;
        };
        auto value = lt::entry{parse()};
        auto encode = [&] {
            std::string text;
            lt::bencode(std::back_inserter(text), value);
            return text;
        };
        require(encode() == f.input);
        f.measure("lt_index", [&] { observe(parse()); });
        f.measure("lt_index_to_dom", [&] { observe(lt::entry{parse()}); });
        f.measure("lt_write", [&] { observe(encode()); });
#endif
    });
}
