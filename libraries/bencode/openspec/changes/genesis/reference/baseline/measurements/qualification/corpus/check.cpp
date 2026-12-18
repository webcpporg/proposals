// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode.hpp>
#include <webcpp/bencode/stream_parser.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <string>

namespace bc = webcpp::bencode;

namespace {

struct usage {
    std::size_t tokens{}, depth{}, max_depth{}, max_string{}, int_digits{}, len_digits{},
        max_array{}, max_dict{}, key_bytes{}, max_key_bytes{};
    std::array<std::size_t, bc::limits{}.max_depth> previous{};

    bc::result<bc::flow> operator()(bc::event const& e) {
        using enum bc::event_kind;
        switch (e.type) {
            case dictionary_begin:
            case array_begin:
                ++tokens;
                previous.at(depth++) = 0;
                max_depth = std::max(max_depth, depth);
                break;
            case array_end:
            case dictionary_end: {
                auto& high = e.type == array_end ? max_array : max_dict;
                high = std::max(high, e.count);
                key_bytes -= previous.at(--depth);
                break;
            }
            case integer_end:
                ++tokens;
                int_digits = std::max(int_digits, e.count);
                break;
            case key:
                // Retain the previous key until the new key is complete.
                max_key_bytes = std::max(max_key_bytes, key_bytes + e.count);
                key_bytes -= previous.at(depth - 1);
                previous.at(depth - 1) = e.count;
                key_bytes += e.count;
                [[fallthrough]];
            case bytes_begin:
                ++tokens;
                max_string = std::max(max_string, e.count);
                len_digits = std::max(len_digits, e.payload - e.begin - 1);
                break;
            default: break;
        }
        return bc::flow::next;
    }
};

template <class Parser>
bc::result<bc::progress> feed(Parser& parser, bc::bytes_view bytes, std::size_t width) {
    while (!bytes.empty()) {
        auto chunk = bytes.first(std::min(bytes.size(), width));
        auto r = parser.write(chunk);
        if (!r)
            return r;
        if (r->consumed != chunk.size())
            return bc::fail(bc::errc::invalid_state);
        bytes = bytes.subspan(chunk.size());
    }
    return parser.finish();
}

bool check(bc::bytes_view input) {
    auto valid = bc::validate_canonical(input);
    auto tree = bc::parse(input);
    auto index = bc::views::parse_view(input);
    auto field = bc::views::find_view(input, "info");
    usage stats;
    bc::basic_parser events(stats);
    auto measured = feed(events, input, 64);

    auto agrees = [&](auto const& r) {
        if (valid)
            return bool(r);
        return !r && r.error().code == valid.error().code &&
               r.error().offset == valid.error().offset;
    };
    if (!agrees(tree) || !agrees(index) || !agrees(field) || !agrees(measured))
        return false;
    for (std::size_t width : {1u, 64u, 4096u}) {
        bc::stream_parser parser;
        auto status = feed(parser, input, width);
        if (!agrees(status))
            return false;
        auto result = parser.release();
        if (bool(result) != bool(tree) || (result && *result != *tree))
            return false;
    }
    if (!valid) {
        // Only the intentionally deep fixture may exceed the default.
        if (valid.error().code != bc::errc::depth_limit_exceeded)
            return false;
        std::cout << "depth_limit_exceeded," << valid.error().offset.value << ",,,,,,,,,\n";
        return true;
    }
    auto info = index->root().at("info");
    auto output = bc::serialize(*tree);
    if (measured->status != bc::parse_status::item_complete || stats.depth || stats.key_bytes ||
        stats.tokens != index->token_count() || !output || !std::ranges::equal(*output, input) ||
        !info || info->kind() != bc::kind::object ||
        info->encoded_bytes().data() != field->encoded_bytes().data() ||
        info->encoded_bytes().size() != field->encoded_bytes().size())
        return false;
    std::cout << "ok,," << field->encoded_bytes().size() << ',' << stats.tokens << ','
              << stats.max_depth << ',' << stats.max_string << ',' << stats.int_digits << ','
              << stats.len_digits << ',' << stats.max_array << ',' << stats.max_dict << ','
              << stats.max_key_bytes << '\n';
    return true;
}

}  // namespace

int main() {
    std::string input{std::istreambuf_iterator<char>(std::cin), {}};
    return check(bc::as_bytes(input)) ? 0 : 1;
}
