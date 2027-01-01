// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <boost/intrusive/options.hpp>
#include <cstdint>
#include <cstdio>
#include <intrusive/examples/bitcoin/frontier.hpp>
#include <intrusive/examples/ct/frontier.hpp>
#include <intrusive/examples/torrent/frontier.hpp>
#include <intrusive/examples/utreexo/frontier.hpp>
#include <limits>
#include <webcpp/hash/digest.hpp>
#include <webcpp/intrusive/frontier_traits.hpp>
#include <webcpp/intrusive/merkle/frontier.hpp>

namespace wi = webcpp::intrusive;

template <class Rules, class Tag, class Count>
void observe(char const* model) {
    using F = wi::merkle::frontier<Rules, boost::intrusive::size_type<Count>>;
    using Backend = webcpp::hash::default_backend<Tag>;
    for (std::uint64_t n : {1ULL, 2ULL, 3ULL, 4ULL, 10ULL, 100ULL, 1000ULL, 10000ULL, 100000ULL,
                            1000000ULL, 1000000000ULL, 4294967295ULL, 18446744073709551615ULL}) {
        if (n > std::numeric_limits<Count>::max())
            continue;
        auto levels = wi::required_levels(n);
        std::printf("%s,%zu,%zu,%llu,%zu,%zu,%zu,%zu,%zu,%zu,%zu\n", model, sizeof(void*) * 8,
                    sizeof(Count) * 8, static_cast<unsigned long long>(n), levels, sizeof(F),
                    sizeof(typename F::slot_type), sizeof(typename F::slot_type) * levels,
                    sizeof(typename F::iterator),
                    sizeof(boost::system::result<typename F::value_type>),
                    sizeof(webcpp::hash::hasher<Tag, Backend>));
    }
}

template <class Count>
void all() {
    using sha = webcpp::hash::digests::sha2_256;
    observe<webcpp::intrusive::examples::bitcoin::bitcoin, sha, Count>("bitcoin");
    observe<webcpp::intrusive::examples::torrent::bittorrent_v2, sha, Count>("bittorrent_v2");
    observe<webcpp::intrusive::examples::ct::rfc9162, sha, Count>("rfc9162");
    observe<webcpp::intrusive::examples::utreexo::utreexo, webcpp::hash::digests::sha2_512_256,
            Count>("utreexo");
}

int main() {
    std::puts(
        "profile,address_bits,count_bits,leaves,levels,container,slot,storage,iterator,result,"
        "hasher");
    all<std::uint16_t>();
    all<std::uint32_t>();
    all<std::uint64_t>();
}
