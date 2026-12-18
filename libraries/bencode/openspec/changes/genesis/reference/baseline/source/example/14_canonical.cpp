// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/serialize.hpp>
#include <webcpp/bencode/validate.hpp>
#include <webcpp/bencode/views.hpp>

#include <iostream>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    auto const input = bc::as_bytes("03:abc");
    auto strict = bc::validate_canonical(input);
    if (strict || strict.error().code != bc::errc::non_canonical_encoding) {
        return 1;
    }

    auto inspected = bc::views::inspect_view(input);
    if (!inspected || inspected->root().is_canonical()) {
        return 1;
    }
    auto original = inspected->root().encoded_bytes();
    auto canonical = bc::serialize(inspected->root());
    if (!canonical || !bc::validate_canonical(*canonical)) {
        return 1;
    }
    std::cout << "Received " << bc::as_text(original) << '\n';
    std::cout << "Canonical " << bc::as_text(*canonical) << '\n';
    return 0;
}

// end::program[]
