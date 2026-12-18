// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/describe.hpp>
#include <boost/system/error_code.hpp>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <string_view>
#include <webcpp/bencode/adapters.hpp>

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const*, std::size_t);

struct reading {
    std::string payload;
    std::int64_t delta;
    std::uint32_t id;
    bool operator==(reading const&) const = default;
};
BOOST_DESCRIBE_STRUCT(reading, (), (payload, delta, id))

int main() {
    namespace be = webcpp::bencode;
    constexpr unsigned trials = 250000;
    constexpr unsigned seed = 0x193b;
    std::mt19937_64 rng(seed);
    std::size_t total = 0;
    std::size_t negative = 0;
    for (std::uint32_t i = 0; i < trials; ++i) {
        reading const expected = [&] {
            reading record{{}, static_cast<std::int64_t>(rng()), i};
            record.payload.resize(rng() % 257);
            for (auto& c : record.payload)
                c = static_cast<char>(rng());
            return record;
        }();
        auto wire = "d5:deltai" + std::to_string(expected.delta) + "e2:idi" +
                    std::to_string(i) + "e7:payload" + std::to_string(expected.payload.size()) +
                    ":" + expected.payload + "e";
        total += wire.size();
        negative += expected.delta < 0;
        if (LLVMFuzzerTestOneInput(reinterpret_cast<std::uint8_t const*>(wire.data()), wire.size()))
            return 1;
        reading value{};
        boost::system::error_code ec;
        (void)be::parse_into(value, std::string_view(wire), ec);
        if (ec || !(value == expected)) {
            std::cerr << "Decode mismatch at id " << i << '\n';
            return 2;
        }
        auto bytes = be::serialize(value, ec);
        if (ec || wire != bytes) {
            std::cerr << "Encode mismatch at id " << i << '\n';
            return 3;
        }
    }
    std::cout << "mt19937_64 seed " << seed << ", " << trials << " canonical records, " << negative
              << " negative deltas, " << total << " input bytes, zero mismatches.\n";
}
