// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/serialize.hpp>

#include <boost/hash2/sha1.hpp>

#include <iostream>
#include <string>

// tag::program[]
namespace bc = webcpp::bencode;

int main() {
    // BEP 44 test vectors 1 and 3 share the same v.
    bc::value const item{"Hello World!"};
    auto v = bc::serialize(item);
    auto sequence = bc::serialize(bc::value{1});
    if (!v || !sequence) {
        return 1;
    }

    // The immutable target covers the whole representation, including "12:".
    boost::hash2::sha1_160 hash;
    hash.update(v->data(), v->size());
    std::cout << "Immutable target " << hash.result() << '\n';

    // For an unsalted mutable item the application selects the signed fields.
    std::string signable{"3:seq"};
    signable.append(bc::as_text(*sequence));
    signable.append("1:v");
    signable.append(bc::as_text(*v));
    std::cout << "Mutable signing input " << signable << '\n';
    return 0;
}

// end::program[]
