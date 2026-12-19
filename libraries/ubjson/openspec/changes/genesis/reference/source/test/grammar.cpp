// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Normative coverage of UBJSON Draft 12: every marker and construct, the
// vectors of the specification checklist (V, N and E rows of spec-ubjson
// section 15) and the no-op placement matrix. Each input goes through the
// parser, the cursor and the views, which must agree with the expected trace
// or with the expected error and byte offset.

#include "vectors.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace {

using namespace test;

void check_valid(valid_case const& c) {
    auto const in = hex(c.input);
    auto const p = parse_whole(in);
    auto const k = cursor_whole(in);
    auto const v = view_whole(in);
    if (!BOOST_TEST(!p.error) || !BOOST_TEST(!k.error) || !BOOST_TEST(!v.error))
        std::printf("%s: %s %s %s\n", c.id, p.error.message().c_str(), k.error.message().c_str(),
                    v.error.message().c_str());
    BOOST_TEST_EQ(p.trace, c.trace);
    BOOST_TEST_EQ(k.trace, c.trace);
    BOOST_TEST_EQ(v.trace, c.trace);
    // A completed root leaves its suffix to the caller; only no-op bytes may follow.
    BOOST_TEST(p.consumed <= in.size());
    BOOST_TEST(std::all_of(in.begin() + static_cast<std::ptrdiff_t>(p.consumed), in.end(),
                           [](std::byte b) { return b == std::byte{0x4e}; }));
}

void check_invalid(invalid_case const& c) {
    auto const in = hex(c.input);
    auto const k = cursor_whole(in);
    auto const v = view_whole(in);
    auto const p = parse_whole(in);
    if (!BOOST_TEST(k.error == c.error) || !BOOST_TEST_EQ(k.offset, c.offset))
        std::printf("%s cursor: %s at %zu\n", c.id, k.error.message().c_str(), k.offset);
    if (!BOOST_TEST(v.error == c.error) || !BOOST_TEST_EQ(v.offset, c.offset))
        std::printf("%s view: %s at %zu\n", c.id, v.error.message().c_str(), v.offset);
    if (c.error == errc::trailing_data) {
        // The parser stops after one root and leaves the suffix to the caller.
        BOOST_TEST(!p.error);
        BOOST_TEST_EQ(p.consumed, c.offset);
    } else if (!BOOST_TEST(p.error == c.error) || !BOOST_TEST_EQ(p.offset, c.offset)) {
        std::printf("%s parser: %s at %zu\n", c.id, p.error.message().c_str(), p.offset);
    }
}

void depth_boundary() {
    // Exactly max_depth containers are accepted.
    std::string ok;
    for (int i = 0; i < 64; ++i)
        ok += "5b ";
    for (int i = 0; i < 64; ++i)
        ok += "5d ";
    auto const in = hex(ok);
    BOOST_TEST(!parse_whole(in).error);
    BOOST_TEST(!cursor_whole(in).error);
    BOOST_TEST(!view_whole(in).error);
    ub::parse_options flat;
    flat.limits.max_depth = 0;
    BOOST_TEST(parse_whole(hex("5a"), flat).trace == "Z");
    BOOST_TEST(cursor_whole(hex("5b 5d"), flat).error == errc::depth_limit_exceeded);
}

void markers_outside_the_grammar() {
    // Every byte that is not a value marker fails at a value position.
    for (int b = 0; b < 256; ++b) {
        auto const m = static_cast<ub::marker>(b);
        std::vector<std::byte> in{static_cast<std::byte>(b)};
        auto const r = cursor_whole(in);
        if (ub::is_value_marker(m))
            BOOST_TEST(r.error != errc::invalid_marker);
        else if (m == ub::marker::array_end || m == ub::marker::object_end)
            BOOST_TEST(r.error == errc::unexpected_close);
        else if (m == ub::marker::noop)
            BOOST_TEST(r.error == errc::incomplete);
        else
            BOOST_TEST(r.error == errc::invalid_marker);
        // The same byte as an optimized type.
        auto typed = hex("5b 24");
        typed.push_back(static_cast<std::byte>(b));
        auto const tail = hex("23 55 00");
        typed.insert(typed.end(), tail.begin(), tail.end());
        auto const t = cursor_whole(typed);
        BOOST_TEST_EQ(!t.error, ub::is_value_marker(m));
        // The same byte as a length marker.
        std::vector<std::byte> length{std::byte{0x53}, static_cast<std::byte>(b), std::byte{0},
                                      std::byte{0}, std::byte{0}, std::byte{0},  std::byte{0},
                                      std::byte{0}, std::byte{0}, std::byte{0}};
        auto const l = cursor_whole(length);
        if (ub::is_integer_marker(m))
            BOOST_TEST(l.error == errc::trailing_data || !l.error);
        else
            BOOST_TEST(l.error == errc::invalid_length);
    }
}

}  // namespace

int main() {
    for (auto const& c : valid_cases())
        check_valid(c);
    for (auto const& c : invalid_cases())
        check_invalid(c);
    depth_boundary();
    markers_outside_the_grammar();
    BOOST_TEST(test::support_ok());
    return boost::report_errors();
}
