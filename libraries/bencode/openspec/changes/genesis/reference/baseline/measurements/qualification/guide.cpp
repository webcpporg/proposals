// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "../../source/example/guide.hpp"

#include <iostream>
#include <sstream>

namespace bc = webcpp::bencode;

int main() {
    std::ostringstream output;
    if (bencode_guide::read_message(output) != 0 || output.str() != "3:cat\ncat\nd4:name3:cate\n") {
        return 1;
    }

    auto count = bencode_guide::count_integers(bc::as_bytes("li-7e1:2i42ee"));
    if (!count || *count != 2 || bencode_guide::count_integers(bc::as_bytes("i1eX"))) {
        return 2;
    }

    auto input = bc::as_bytes("d4:infod4:name1:xee");
    auto info = bencode_guide::original_info(input);
    if (!info || info->data() != input.data() + 7 || bc::as_text(*info) != "d4:name1:xe") {
        return 3;
    }
    if (bencode_guide::check_field() != 0) {
        return 4;
    }

    auto value = bencode_guide::counters();
    if (!value) {
        return 5;
    }
    auto encoded = bc::serialize(*value);
    if (!encoded || bc::as_text(*encoded) != "d5:readsi35e6:writesi12ee") {
        return 5;
    }
    if (!bencode_guide::round_trip(*value)) {
        return 6;
    }
    if (bencode_guide::read_field() != 0) {
        return 7;
    }
    std::cout << output.str();
    return 0;
}
