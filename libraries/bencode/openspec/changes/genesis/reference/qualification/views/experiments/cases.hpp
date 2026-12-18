// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_STUDY_CASES_HPP
#define WEBCPP_BENCODE_STUDY_CASES_HPP

#include <fstream>
#include <iterator>
#include "api.hpp"

namespace study {
struct input {
    std::string name, wire;
    int repeats;
};

inline std::vector<input> cases(std::string const& directory) {
    std::vector<input> v;
    auto add = [&](std::string name, std::string bytes, int n) {
        v.push_back({name, std::move(bytes), n});
    };
    std::string rows = "l", numbers = "l", strings = "l", empty = "l", boundary = "l";
    for (int i = 0; i < 1024; i++) {
        auto id = std::to_string(i);
        auto payload = "record-payload-" + id;
        rows += "d2:idi" + id + "e7:payload" + std::to_string(payload.size()) + ":" + payload + "e";
    }
    for (int i = 0; i < 5120; i++) {
        auto digits = std::to_string(1000 + i);
        numbers += "i" + digits + "e";
        strings += "4:" + digits;
        if (i < 3072)
            empty += "le";
        if (i < 2047)
            boundary += "li1ee";
    }
    add("records", rows + "e", 3);
    add("small",
        std::string("d2:idi42e7:payload3:A\0\xff"
                    "e",
                    24),
        800);
    std::string bytes(262140, ' ');
    for (size i = 0; i < bytes.size(); i++)
        bytes[i] = char(i & 255);
    add("binary", "d2:idi2147483648e7:payload262140:" + bytes + "e", 28);
    add("integers", numbers + "e", 3);
    add("strings", strings + "e", 3);
    add("empty_lists", empty + "e", 3);
    add("boundary", boundary + "lee", 3);
    for (auto file : {"v2_hybrid", "v2_multiple_files", "large"}) {
        std::ifstream stream(directory + "/" + file + ".torrent", std::ios::binary);
        if (!stream)
            throw std::runtime_error(file);
        add(file, std::string(std::istreambuf_iterator<char>(stream), {}), 28);
    }
    return v;
}
}  // namespace study

#endif  // WEBCPP_BENCODE_STUDY_CASES_HPP
