// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serialize.hpp>
#include <webcpp/bencode/views.hpp>
#include "cases.hpp"

namespace bc = webcpp::bencode;
using sample::observe;
using sample::require;

struct counter {
    std::size_t events{};

    bc::result<bc::flow> operator()(bc::event const&) {
        ++events;
        return bc::flow::next;
    }
};

int main(int argc, char** argv) {
    if (argc == 2) {
        std::string_view arg(argv[1]);
        if (arg == "--sizes") {
            std::cout << "type,bytes\nvalue," << sizeof(bc::value) << "\nindex_record,"
                      << sizeof(bc::views::index_record) << "\nvalue_view,"
                      << sizeof(bc::views::value_view) << "\nparser_frame,"
                      << sizeof(bc::parser_frame) << "\nbasic_parser_counter,"
                      << sizeof(bc::basic_parser<counter>) << "\nstream_parser,"
                      << sizeof(bc::stream_parser) << "\nserializer," << sizeof(bc::serializer)
                      << '\n';
            return 0;
        }
        if (arg != "--cold")
            return 2;
        auto first =
            bc::parse(bc::as_bytes("d1:ad2:id20:abcdefghij0123456789e1:q4:ping1:t2:aa1:y1:qe"));
        observe(first);
        return first ? 0 : 1;
    }
    sample::fixtures([](sample::fixture const& f) {
        auto input = bc::as_bytes(f.input);
        auto dom = bc::parse(input);
        auto doc = bc::views::parse_view(input);
        require(dom && doc && doc->root().encoded_size() == input.size());
        auto encoded = bc::serialize(*dom);
        require(encoded && bc::as_text(*encoded) == f.input);
        std::vector<bc::views::index_record> index(doc->token_count());
        bc::bytes fixed(input.size());
        f.measure("webcpp_dom", [&] {
            auto root = bc::parse(input);
            require(root.has_value());
            observe(*root);
        });
        f.measure("webcpp_index", [&] {
            auto root = bc::views::parse_view(input);
            require(root.has_value());
            observe(*root);
        });
        f.measure("webcpp_index_fixed", [&] {
            auto root = bc::views::parse_view(input, index);
            require(root.has_value());
            observe(*root);
        });
        f.measure("webcpp_events", [&] {
            counter h;
            auto progress = bc::read_all(h, input);
            require(progress && progress->consumed == input.size());
            observe(h.events);
        });
        f.measure("webcpp_stream_dom", [&] {
            bc::stream_parser stream;
            auto rest = input;
            while (!rest.empty()) {
                auto chunk = rest.first((std::min)(rest.size(), std::size_t(64)));
                auto part = stream.write(chunk);
                require(part && part->consumed == chunk.size());
                rest = rest.subspan(chunk.size());
            }
            require(stream.finish().has_value());
            auto root = stream.release();
            require(root.has_value());
            observe(*root);
        });
        f.measure("webcpp_write", [&] {
            auto text = bc::serialize(*dom);
            require(text && text->size() == input.size());
            observe(*text);
        });
        f.measure("webcpp_write_fixed", [&] {
            auto n = bc::serialize_into(*dom, fixed);
            require(n && *n == input.size());
            observe(fixed);
        });
        require(fixed == *encoded);
        f.measure("webcpp_write_stream", [&] {
            bc::serializer out;
            require(out.reset(*dom).has_value());
            auto dest = bc::buffer(fixed);
            while (!out.done()) {
                auto n = out.read(dest.first((std::min)(dest.size(), std::size_t(64))));
                require(n && *n > 0 && *n <= dest.size());
                dest = dest.subspan(*n);
            }
            require(dest.empty());
            observe(fixed);
        });
        require(fixed == *encoded);
    });
}
