// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::program[]
#include <webcpp/message_pack/basic_parser.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace mp = webcpp::message_pack;
using code = boost::system::error_code;

// Named callbacks; a str arrives in fragments when the input is cut inside it.
struct printer {
    bool on_document_begin(code&) { return std::puts("begin"), true; }

    bool on_document_end(code&) { return std::puts("end"), true; }

    bool on_nil(code&) { return std::puts("nil"), true; }

    bool on_bool(bool b, code&) { return std::printf("bool %d\n", b), true; }

    bool on_int64(std::int64_t v, code&) {
        return std::printf("int %lld\n", static_cast<long long>(v)), true;
    }

    bool on_uint64(std::uint64_t v, code&) {
        return std::printf("uint %llu\n", static_cast<unsigned long long>(v)), true;
    }

    bool on_float32(float v, code&) { return std::printf("float32 %g\n", v), true; }

    bool on_float64(double v, code&) { return std::printf("float64 %g\n", v), true; }

    bool on_str_size(std::uint32_t n, code&) { return std::printf("str of %u bytes\n", n), true; }

    bool on_str_part(std::string_view s, std::size_t n, code&) {
        return std::printf("  part \"%.*s\" (%zu so far)\n", static_cast<int>(s.size()), s.data(),
                           n),
               true;
    }

    bool on_str(std::string_view s, std::size_t n, code&) {
        return std::printf("  last \"%.*s\" (%zu in all)\n", static_cast<int>(s.size()), s.data(),
                           n),
               true;
    }

    bool on_bin_part(mp::byte_view, std::size_t, code&) { return true; }

    bool on_bin(mp::byte_view b, std::size_t, code&) {
        return std::printf("bin %zu\n", b.size()), true;
    }

    bool on_ext_part(std::int8_t, mp::byte_view, std::size_t, code&) { return true; }

    bool on_ext(std::int8_t t, mp::byte_view, std::size_t, code&) {
        return std::printf("ext %d\n", t), true;
    }

    bool on_array_begin(std::uint32_t n, code&) { return std::printf("array of %u\n", n), true; }

    bool on_array_end(std::uint32_t, code&) { return std::puts("array end"), true; }

    bool on_map_begin(std::uint32_t n, code&) { return std::printf("map of %u\n", n), true; }

    bool on_map_end(std::uint32_t, code&) { return std::puts("map end"), true; }
};

int main() {
    // ["streamed text", -1, true] followed by a second root, nil.
    constexpr unsigned char input[] = {0x93, 0xad, 's', 't', 'r', 'e', 'a',  'm',  'e',
                                       'd',  ' ',  't', 'e', 'x', 't', 0xff, 0xc3, 0xc0};
    auto const bytes = mp::byte_view(reinterpret_cast<std::byte const*>(input), sizeof input);

    // tag::split[]
    // Feed the bytes four at a time, as they would arrive from a network.
    mp::basic_parser<printer> parser(mp::parse_options{});
    code ec;
    std::size_t at = 0;
    while (!parser.done() && !ec) {
        auto const chunk = bytes.subspan(at, at + 4 <= bytes.size() ? 4 : bytes.size() - at);
        at += parser.write_some(true, chunk, ec);
    }
    // end::split[]
    std::printf("root used %zu of %zu bytes\n", at, bytes.size());

    // tag::suffix[]
    // The suffix is the next root: reset and write it as the final fragment.
    parser.reset();
    at += parser.write_some(false, bytes.subspan(at), ec);
    // end::suffix[]
    return ec || at != bytes.size() ? 1 : 0;
}

// end::program[]
