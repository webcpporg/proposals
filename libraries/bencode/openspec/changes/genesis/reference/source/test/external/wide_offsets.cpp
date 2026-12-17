// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/views.hpp>

#include <boost/core/lightweight_test.hpp>

#include <sys/mman.h>

#include <array>
#include <cstddef>
#include <cstring>
#include <string_view>

namespace bc = webcpp::bencode;
namespace bv = webcpp::bencode::views;

// Linux only. The large payload consists of anonymous zero-filled pages.
// A correct view parser can skip the whole payload by reading its prefix.
int main() {
    static_assert(sizeof(std::size_t) == 8);
    constexpr auto length = std::size_t{1} << 32;
    constexpr std::string_view prefix = "l4294967296:", suffix = "01:xe";
    constexpr auto marker = prefix.size() + length;
    constexpr auto size = marker + suffix.size();
    auto* p = static_cast<std::byte*>(mmap(nullptr, size, PROT_READ | PROT_WRITE,
                                           MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
    if (!BOOST_TEST(p != MAP_FAILED))
        return boost::report_errors();
    std::memcpy(p, prefix.data(), prefix.size());
    std::memcpy(p + marker, suffix.data(), suffix.size());

    bc::parse_options options;
    options.limits.max_document_size = size;
    options.limits.max_string_size = length;
    auto check = [](auto doc) {
        if (!BOOST_TEST(doc && doc->token_count() == 3))
            return;
        auto root = doc->root();
        BOOST_TEST(root.encoded_size() == size);
        BOOST_TEST(root.first_noncanonical() == bc::byte_offset{marker});
        auto first = root.at(0);
        auto last = root.at(1);
        if (!BOOST_TEST(first && last))
            return;
        BOOST_TEST(first->payload_bytes().size() == length);
        BOOST_TEST(!first->first_noncanonical());
        BOOST_TEST(last->source_offset() == bc::byte_offset{marker});
        BOOST_TEST(bc::as_text(last->payload_bytes()) == "x");
    };
    bc::bytes_view input{p, size};
    check(bv::inspect_view(input, options));
    std::array<bv::index_record, 3> fixed;
    check(bv::inspect_view(input, fixed, options));
    BOOST_TEST(munmap(p, size) == 0);
    return boost::report_errors();
}
