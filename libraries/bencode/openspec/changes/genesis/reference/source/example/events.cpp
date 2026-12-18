// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::program[]
#include <webcpp/bencode/basic_parser.hpp>

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace be = webcpp::bencode;
using code = boost::system::error_code;

// Accept a single byte string and report fragment sizes. No input pointer is retained.
struct receiver {
    static constexpr std::size_t max_array_size = 0;
    static constexpr std::size_t max_dictionary_size = 0;
    static constexpr std::size_t max_key_size = 0;
    static constexpr std::size_t max_bytes_size = 1024;
    static constexpr std::size_t max_integer_digits = 0;

    bool on_document_begin(code&) { return true; }

    bool on_document_end(code&) { return true; }

    bool on_bytes_size(std::size_t size, code&) {
        std::cout << "Declared " << size << '\n';
        return true;
    }

    bool on_bytes_part(be::byte_view chunk, std::size_t n, code&) {
        std::cout << "Part " << chunk.size() << " total " << n << '\n';
        return true;
    }

    bool on_bytes(be::byte_view chunk, std::size_t n, code&) {
        std::cout << "Final " << chunk.size() << " total " << n << '\n';
        return true;
    }

    bool on_array_begin(code&) { return false; }

    bool on_array_end(std::size_t, code&) { return false; }

    bool on_dictionary_begin(code&) { return false; }

    bool on_dictionary_end(std::size_t, code&) { return false; }

    bool on_key_part(be::byte_view, std::size_t, code&) { return false; }

    bool on_key(be::byte_view, std::size_t, code&) { return false; }

    bool on_integer_part(std::string_view, std::size_t, code&) { return false; }

    bool on_int64(std::int64_t, std::string_view, std::size_t, code&) { return false; }

    bool on_uint64(std::uint64_t, std::string_view, std::size_t, code&) { return false; }

    bool on_big_integer(std::string_view, std::size_t, code&) { return false; }
};

int main() {
    be::basic_parser<receiver> parser({});
    code ec;
    for (std::string_view part : {"5:", "he", "", "l"}) {
        auto used = parser.write_some(true, part.data(), part.size(), ec);
        if (ec || used != part.size() || parser.done()) {
            return 1;
        }
    }
    std::string_view last = "loXYZ";
    auto used = parser.write_some(false, last.data(), last.size(), ec);
    if (ec || !parser.done() || used != 2) {
        return 1;
    }
    std::cout << "Unread " << last.substr(used) << '\n';
}

// end::program[]
