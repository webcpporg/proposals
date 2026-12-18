// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/serialize.hpp>
#include <webcpp/bencode/views.hpp>

#include <boost/core/lightweight_test.hpp>

namespace bc = webcpp::bencode;

int main() {
    auto const raw = bc::as_bytes("d01:ali-1e03:abcee");
    auto doc = bc::views::inspect_view(raw);
    if (!BOOST_TEST(doc)) {
        return boost::report_errors();
    }
    auto root = doc->root();
    auto wire = bc::serialize(root);
    BOOST_TEST(wire && bc::as_text(*wire) == "d1:ali-1e3:abcee");
    BOOST_TEST_EQ(root.encoded_bytes().data(), raw.data());
    BOOST_TEST_EQ(bc::as_text(root.encoded_bytes()), "d01:ali-1e03:abcee");
    bc::basic_serializer<bc::views::value_view> writer;
    BOOST_TEST(writer.reset(root));
    std::byte byte{};
    bc::bytes out;
    while (!writer.done()) {
        auto n = writer.read({&byte, 1});
        if (!BOOST_TEST(n && *n == 1)) {
            break;
        }
        out.push_back(byte);
    }
    BOOST_TEST(wire && *wire == out);
    return boost::report_errors();
}
