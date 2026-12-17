// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/parse.hpp>

#include <algorithm>
#include <iostream>
#include <ranges>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    auto document = bc::parse(bc::as_bytes("d4:name4:demo7:samplesli2e1:xi5eee"));
    if (!document || !document->is_dictionary()) {
        return 1;
    }
    auto const& fields = *document->if_dictionary();
    auto found =
        std::ranges::find_if(fields, [](auto const& entry) { return entry.second.is_list(); });
    if (found == fields.end()) {
        return 1;
    }

    auto const& [key, values] = *found;
    auto const& items = *values.if_list();
    auto count = std::ranges::count_if(items, [](auto const& v) { return v.is_integer(); });
    std::cout << bc::as_text(key.view()) << " has " << count << " integers\n";
    return 0;
}

// end::program[]
