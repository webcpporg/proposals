// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BITCOIN_TEST_CLOCK_HPP
#define WEBCPP_BITCOIN_TEST_CLOCK_HPP

#include <bitcoinkernel.h>
#include <webcpp/bitcoin/values.hpp>

namespace webcpp::bitcoin::test_clock {
inline result<void> set(std::int64_t seconds) {
    if (btck_set_mock_time(seconds))
        return failure(error::range);
    return {};
}
}  // namespace webcpp::bitcoin::test_clock

#endif  // WEBCPP_BITCOIN_TEST_CLOCK_HPP
