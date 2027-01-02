// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// BEP 52 FileHasher fixture. Byte i equals i % 251. Keep the piece layer alive
// while rebuilding or authenticating hashes against the external file root.
#include <webcpp/intrusive/config.hpp>

#include <array>
#include <cstdio>
#include <span>
#include <webcpp/intrusive/algorithm/sequence.hpp>
#include "fixture.hpp"
namespace bt = example::torrent;
namespace wi = webcpp::intrusive;

namespace {
int run_example() {
    // tag::file-hashes[]
    std::array<bt::digest, 3> pieces{};
    auto file = bt::hash_file(65537, 32768, 4095, pieces);
    if (!file || file->published != 3 || file->root != bt::anchor()) {
        return 1;
    }
    auto rebuilt = bt::rebuild(pieces, 1);
    if (!rebuilt || *rebuilt != bt::anchor()) {
        return 1;
    }
    std::printf("Pieces root ");
    for (auto const byte : *rebuilt) {
        std::printf("%02x", static_cast<unsigned>(byte));
    }
    std::printf("\n%zu published bytes\n", file->published * bt::digest{}.size());
    // end::file-hashes[]

    // tag::file-range[]
    std::array<bt::digest, 8> blocks{};
    auto leaves = bt::hash_file(65537, 16384, 4095, blocks);
    if (!leaves || leaves->published != 5) {
        return 1;
    }
    wi::range_request const request{.base = 1, .index = 0, .length = 2, .proof_layers = 1};
    std::array<bt::digest, 3> response{};
    auto size = wi::make_range_proof(request, 3, bt::reader{blocks}, std::span(response));
    if (!size || *size != response.size()) {
        return 1;
    }
    auto ok = wi::verify_range_proof(bt::anchor(), 3, request, request, response, bt::parent);
    if (!ok || !*ok) {
        return 1;
    }
    // end::file-range[]
    std::puts("Two pieces verified with one uncle");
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
