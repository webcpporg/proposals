// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A minimal executable for linked size, independent of the timing driver.
#include "frontier_probe.hpp"

#include <array>
#include <boost/endian/conversion.hpp>
#include <cstdio>

int main(int argc, char**) {
    std::array<transaction, 5> tx{};
    for (std::size_t i = 0; i < tx.size(); ++i)
        boost::endian::store_little_u64(tx[i].id.data(), i + argc);
    output root{};
    if (!probe_reduce(tx.data(), tx.size(), &root) || root.mutated)
        return 1;
    for (auto byte : root.hash_value)
        std::printf("%02x", static_cast<unsigned>(byte));
    std::puts("");
}
