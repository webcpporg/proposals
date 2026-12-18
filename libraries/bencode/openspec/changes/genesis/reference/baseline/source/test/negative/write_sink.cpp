// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/encoder.hpp>

// reason: A partial-count sink cannot satisfy the all-or-error sink contract.
struct partial_sink {
    std::size_t write(webcpp::bencode::bytes_view);
};

int main() {
    partial_sink sink;
    webcpp::bencode::encoder<partial_sink> writer(sink);
}
