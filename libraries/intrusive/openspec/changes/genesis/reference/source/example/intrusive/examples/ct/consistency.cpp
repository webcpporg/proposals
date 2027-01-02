// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// RFC 9162 prefix of six entries in the eight-entry transparency-dev test log.
// Published digests are decoded from testdata/consistency/2/happy-path.json.
#include <webcpp/intrusive/config.hpp>

#include <array>
#include <cstdio>
#include <intrusive/examples/ct/consistency.hpp>
#include <webcpp/intrusive/algorithm/consistency.hpp>
#include "../support/sequence_fixture.hpp"

namespace {
int run_example() {
    // tag::prefix-proof[]
    using example::from_hex;
    constexpr auto old_root =
        from_hex("76e67dadbcdf1e10e1b74ddc608abd2f98dfb16fbce75277b5232a127f2087ef");
    constexpr auto new_root =
        from_hex("5dc9da79a70659a9ad559cb701ded9a2ab9d823aad2f4960cfe370eff4604328");
    constexpr std::array proof{
        from_hex("0ebc5d3437fbe2db158b9f126a1d118e308181031d0a949f8dededebc558ef6a"),
        from_hex("ca854ea128ed050b41b35ffc1b87b8eb2bde461e9e3b5596ece6b9d5975a0ae0"),
        from_hex("d37ee418976dd95753c1c73862b9398fa2a2cf9b4ff0fdfe8b30cd95209614b7"),
    };
    auto ok = webcpp::intrusive::verify_consistency(old_root, 6, new_root, 8, proof,
                                                    webcpp::intrusive::examples::ct::parent);
    if (!ok || !*ok) {
        return 1;
    }
    // end::prefix-proof[]
    std::puts("The first 6 entries match the 8-entry log");
    return 0;
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 2;
    }
#else
    return run_example();
#endif
}
