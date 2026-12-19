// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::program[]
#include <webcpp/message_pack/codecs.hpp>

#include <boost/describe.hpp>

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>

namespace mp = webcpp::message_pack;
namespace codecs = webcpp::codecs;

struct point {
    std::map<std::string, std::string> labels;
    std::int32_t x{};
    std::int32_t y{};
};
BOOST_DESCRIBE_STRUCT(point, (), (labels, x, y))

int main() {
    point const p{{{"color", "red"}, {"shape", "dot"}}, 3, -4};
    // The exact size first, then the bytes, then the value back.
    std::printf("size %zu\n", codecs::encoded_size(mp::formats::message_pack, p));
    auto const bytes = codecs::encode(mp::formats::message_pack, p);
    if (!bytes)
        return 1;
    for (auto b : *bytes)
        std::printf("%02x", b);
    std::printf("\n");
    auto const back = codecs::decode<point>(mp::formats::message_pack, *bytes);
    if (!back)
        return 2;
    std::printf("x=%d y=%d color=%s\n", back->x, back->y, back->labels.at("color").c_str());

    // A configured format: keys ordered by their encodings, shorter keys first.
    mp::formats::message_pack_t format{};
    format.writing.profile = mp::encoding_profile::deterministic;
    auto const sorted = codecs::encode(format, p);
    for (auto b : *sorted)
        std::printf("%02x", b);
    std::printf("\n");
    return 0;
}

// end::program[]
