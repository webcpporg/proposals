// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstdint>
#include <intrusive/examples/support/digest.hpp>
#include <span>
#include "support/checked_main.hpp"

namespace digest_api = webcpp::intrusive::examples::support;

namespace {
struct observer {
    std::size_t updates = 0;

    boost::system::result<void> update(std::span<std::uint8_t const> byte_span) {
        BOOST_TEST(byte_span.data() != nullptr);
        if (updates == 1) {
            BOOST_TEST(byte_span.empty());
        }
        ++updates;
        return {};
    }
};

}  // namespace

namespace {
void run_tests() {
    std::array<std::uint8_t, 3> abc_input{97, 98, 99};
    auto const bytes_view = std::span(abc_input);
    observer observed;
    BOOST_TEST(digest_api::feed_digest(observed, {}));
    BOOST_TEST_EQ(observed.updates, 0u);
    BOOST_TEST(digest_api::feed_digest(observed, {bytes_view.first(1), {}, bytes_view.last(2)}));
    BOOST_TEST_EQ(observed.updates, 3u);
    auto abc_hash = digest_api::sha256({bytes_view.first(1), {}, bytes_view.last(2)});
    constexpr std::array<std::uint8_t, 32> expected_hash{
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40,
        0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17,
        0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad,
    };
    BOOST_TEST(abc_hash && *abc_hash == expected_hash);
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
