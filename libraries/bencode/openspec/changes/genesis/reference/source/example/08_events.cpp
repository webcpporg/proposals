// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/basic_parser.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <string_view>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    std::size_t count = 0;
    std::size_t bytes = 0;
    auto measure = [&](bc::event const& event) -> bc::result<bc::flow> {
        if (event.type == bc::event_kind::bytes_part) {
            bytes += event.data.size();
        }
        if (event.type == bc::event_kind::bytes_end) {
            ++count;
        }
        return bc::flow::next;
    };

    bc::basic_parser parser(measure);
    constexpr std::array<std::string_view, 3> chunks{"l3:f", "oo0:4:b", "ar!e"};
    for (auto chunk : chunks) {
        auto progress = parser.write(bc::as_bytes(chunk));
        if (!progress || progress->consumed != chunk.size()) {
            return 1;
        }
    }
    // Publish the totals only once the complete input has passed validation.
    auto end = parser.finish();
    if (!end || end->status != bc::parse_status::item_complete) {
        return 1;
    }
    std::cout << count << " strings, " << bytes << " payload bytes\n";
    return 0;
}

// end::program[]
