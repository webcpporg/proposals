// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::program[]
#include <webcpp/bson.hpp>

#include <boost/describe.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace bson = webcpp::bson;
namespace wire = webcpp::wire;
using code = boost::system::error_code;

// Print each callback; fragments of keys and strings arrive as they come.
struct printer {
    bool say(char const* what) {
        std::printf("  %s\n", what);
        return true;
    }

    bool say(char const* what, std::string_view s) {
        std::printf("  %s \"%.*s\"\n", what, static_cast<int>(s.size()), s.data());
        return true;
    }

    bool on_document_begin(std::size_t n, code&) {
        std::printf("  document of %zu bytes\n", n);
        return true;
    }

    bool on_document_end(std::size_t n, code&) {
        std::printf("  end of document, %zu elements\n", n);
        return true;
    }

    bool on_array_begin(std::size_t, code&) { return say("array"); }

    bool on_array_end(std::size_t, code&) { return say("end of array"); }

    bool on_key_part(std::string_view s, code&) { return say("key part", s); }

    bool on_key(std::string_view s, code&) { return say("key", s); }

    bool on_string_part(std::string_view s, code&) { return say("string part", s); }

    bool on_string(std::string_view s, code&) { return say("string", s); }

    bool on_int32(std::int32_t v, code&) { return std::printf("  int32 %d\n", v) > 0; }

    bool on_int64(std::int64_t v, code&) {
        return std::printf("  int64 %lld\n", static_cast<long long>(v)) > 0;
    }

    bool on_text_size(bson::element_type, std::size_t n, code&) {
        return std::printf("  text of %zu bytes follows\n", n) > 0;
    }

    // Other BSON types are not expected here: refuse them.
    bool on_double(double, code&) { return false; }

    bool on_bool(bool, code&) { return false; }

    bool on_null(code&) { return false; }

    bool on_undefined(code&) { return false; }

    bool on_min_key(code&) { return false; }

    bool on_max_key(code&) { return false; }

    bool on_datetime(std::int64_t, code&) { return false; }

    bool on_timestamp(bson::timestamp, code&) { return false; }

    bool on_object_id(bson::object_id const&, code&) { return false; }

    bool on_decimal128(bson::decimal128 const&, code&) { return false; }

    bool on_javascript_part(std::string_view, code&) { return false; }

    bool on_javascript(std::string_view, code&) { return false; }

    bool on_symbol_part(std::string_view, code&) { return false; }

    bool on_symbol(std::string_view, code&) { return false; }

    bool on_binary_part(bson::byte_view, std::uint8_t, code&) { return false; }

    bool on_binary(bson::byte_view, std::uint8_t, code&) { return false; }

    bool on_regex_pattern_part(std::string_view, code&) { return false; }

    bool on_regex_pattern(std::string_view, code&) { return false; }

    bool on_regex_options_part(std::string_view, code&) { return false; }

    bool on_regex_options(std::string_view, code&) { return false; }

    bool on_db_pointer_namespace_part(std::string_view, code&) { return false; }

    bool on_db_pointer_namespace(std::string_view, code&) { return false; }

    bool on_db_pointer_id(bson::object_id const&, code&) { return false; }

    bool on_code_with_scope_begin(std::size_t, code&) { return false; }

    bool on_code_with_scope_end(code&) { return false; }
};

struct message {
    std::string name;
    std::int64_t n{};
    std::vector<std::int32_t> list;
};
BOOST_DESCRIBE_STRUCT(message, (), (name, n, list))

// Print the keys of every document a generic cursor delivers.
struct key_printer {
    wire::flow operator()(wire::event const& e, code&) {
        if (e.where == wire::position::key)
            std::printf("  key \"%.*s\" at depth %u\n", static_cast<int>(e.data.size()),
                        reinterpret_cast<char const*>(e.data.data()), e.depth);
        return wire::flow::next;
    }
};

int main() {
    code ec;
    auto const bytes = bson::serialize(message{"streamed text", 7, {1, 2}}, ec);
    if (ec)
        return 1;

    // Feed the document in fragments of 9 bytes, as a socket would deliver it.
    std::printf("push parser, %zu bytes in fragments of 9:\n", bytes.size());
    bson::basic_parser<printer> parser({});
    bson::byte_view rest(bytes);
    while (!parser.done()) {
        auto const piece = rest.first(rest.size() < 9 ? rest.size() : 9);
        auto const used = parser.write_some(piece.size() != rest.size(), piece, ec);
        if (ec)
            return 2;
        rest = rest.subspan(used);
    }

    // The same message parsed directly into a record, one byte at a time.
    message typed;
    bson::parser_for<message> into({}, &typed);
    for (std::size_t i = 0; i < bytes.size(); ++i)
        into.write_some(i + 1 != bytes.size(), bson::byte_view(bytes).subspan(i, 1), ec);
    std::printf("typed, one byte at a time: %s, name \"%s\", n %lld, %zu list items\n",
                ec ? ec.message().c_str() : "ok", typed.name.c_str(),
                static_cast<long long>(typed.n), typed.list.size());

    // Two documents back to back, read with a cursor in sequence framing.
    auto two = bytes;
    two.insert(two.end(), bytes.begin(), bytes.end());
    bson::wire_cursor cursor(two, ec, {}, bson::framing::sequence);
    key_printer keys;
    std::printf("generic cursor over two documents:\n");
    wire::drive(cursor, keys, ec);
    std::printf("drive: %s\n", ec ? ec.message().c_str() : "completed");

    // A truncated buffer is an error, never a normal end.
    bson::cursor cut(bson::byte_view(bytes).first(bytes.size() - 1), ec);
    std::printf("truncated: %s at offset %zu\n", ec.message().c_str(), cut.error_offset());
}

// end::program[]
