// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/core/lightweight_test.hpp>
#include <webcpp/bitcoin/values.hpp>
using namespace webcpp::bitcoin;
static_assert(!std::convertible_to<txid, block_hash>);
static_assert(!std::convertible_to<input_index, output_index>);
static_assert(!std::convertible_to<int, money>);
static_assert(money::constant<2100000000000000>().value() == money::limit);
static_assert(!supports_v<kernel, capability::wtxid>);
static_assert(!supports_v<void, capability::script>);
static_assert(sizeof(header_bytes) == 80);

int main() {
    BOOST_TEST(!money::make({-1}));
    BOOST_TEST(!money::make({money::limit + 1}));
    BOOST_TEST(!money::constant<0>().subtract(money::constant<1>()));
    BOOST_TEST(!money::constant<money::limit>().add(money::constant<1>()));
    BOOST_TEST(money::constant<10>().subtract(money::constant<3>())->value() == 7);
    BOOST_TEST((outpoint{{}, {UINT32_MAX}}.is_null()));
    static_assert(!std::convertible_to<vout_index, output_index>);
    txid id{};
    id.value[0] = 0xf3;
    id.value[31] = 0x12;
    auto text = display(id);
    BOOST_TEST(text.text[0] == '1' && text.text[1] == '2' && text.text[63] == '3');
    BOOST_TEST(*parse_display(text) == id);
    text.text[30] = 'x';
    BOOST_TEST(!parse_display(text));
    return boost::report_errors();
}
