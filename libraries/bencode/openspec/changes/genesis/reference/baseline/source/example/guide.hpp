// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_EXAMPLE_GUIDE_HPP
#define WEBCPP_BENCODE_EXAMPLE_GUIDE_HPP

// tag::core[]
#include <webcpp/bencode.hpp>
// end::core[]
#include <webcpp/bencode/codecs.hpp>

// tag::array[]
#include <array>
// end::array[]
#include <cstdint>
#include <map>
#include <optional>
#include <ostream>
#include <string>

namespace bencode_guide {
// tag::readme[]

inline int read_field() {
    namespace bc = webcpp::bencode;
    auto original = bc::as_bytes("d4:infod4:name1:xee");
    std::array<bc::views::index_record, 5> slots{};
    auto doc = bc::views::parse_view(original, slots);
    if (!doc)
        return 1;
    auto info = doc->root().at("info");
    if (!info)
        return 2;
    if (bc::as_text(info->encoded_bytes()) != "d4:name1:xe")
        return 3;

    auto encoded = bc::serialize(bc::value{});
    return encoded && bc::as_text(*encoded) == "i0e" ? 0 : 4;
}

// end::readme[]

namespace bc = webcpp::bencode;
namespace codecs = webcpp::codecs;

// tag::message[]
inline int read_message(std::ostream& output) {
    std::string message = "d4:name3:cate";
    {
        auto index = bc::views::parse_view(bc::as_bytes(message));
        if (!index) {
            return 1;
        }
        auto name = index->root().at("name");
        if (!name || !name->is_byte_string()) {
            return 2;
        }
        output << bc::as_text(name->encoded_bytes()) << '\n';
        output << bc::as_text(name->payload_bytes()) << '\n';
    }

    auto tree = bc::parse(bc::as_bytes(message));
    if (!tree) {
        return 3;
    }
    message.clear();
    auto encoded = bc::serialize(*tree);
    if (!encoded) {
        return 4;
    }
    output << bc::as_text(*encoded) << '\n';
    return 0;
}

// end::message[]

// tag::events[]
inline bc::result<std::size_t> count_integers(bc::bytes_view input) {
    std::size_t n{};
    auto count = [&](bc::event const& e) -> bc::result<bc::flow> {
        if (e.type == bc::event_kind::integer_end) {
            ++n;
        }
        return bc::flow::next;
    };
    auto parsed = bc::read_all(count, input);
    if (!parsed) {
        return parsed.error();
    }
    return n;
}

// end::events[]

// tag::info[]
inline bc::result<bc::bytes_view> original_info(bc::bytes_view input) {
    std::array<bc::views::index_record, 5> records;
    auto document = bc::views::parse_view(input, records);
    if (!document) {
        return document.error();
    }
    auto info = document->root().at("info");
    if (!info) {
        return info.error();
    }
    // Only the original buffer needs to survive this function.
    return info->encoded_bytes();
}

// end::info[]

// tag::field[]
inline int check_field() {
    auto input = bc::as_bytes("d4:infod4:name1:xee");
    auto field = bc::views::find_view(input, "info");
    if (!field) {
        return 1;
    }
    auto range = field->source_range();
    if (range.begin.value != 7 || range.end.value != 18) {
        return 2;
    }
    return bc::as_text(field->encoded_bytes()) == "d4:name1:xe" ? 0 : 3;
}

// end::field[]

// tag::map[]
inline bc::result<bc::value> counters() {
    std::map<std::string, std::uint64_t> input{{"writes", 12}, {"reads", 35}};
    return bc::value_from(input);
}

// end::map[]

// tag::bridge[]
inline bool round_trip(bc::value const& original) {
    std::optional<bc::diagnostic> note;
    auto fmt = bc::adapters::with_diagnostics(bc::format{}, note);
    auto bytes = codecs::encode(fmt, original);
    if (!bytes) {
        return false;
    }
    auto decoded = codecs::decode<bc::value>(fmt, *bytes);
    return decoded && *decoded == original;
}

// end::bridge[]

}  // namespace bencode_guide

#endif  // WEBCPP_BENCODE_EXAMPLE_GUIDE_HPP
