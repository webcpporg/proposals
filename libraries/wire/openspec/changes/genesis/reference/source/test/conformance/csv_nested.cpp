// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Must not compile: the manifest nests a sequence of records and a map,
// which have no CSV form, so csv::serialize refuses it at compile time.
// csv.cpp serializes the manifest's files with the same call and compiles.

#include "model.hpp"

#include <webcpp/csv.hpp>

int main() {
    boost::system::error_code ec;
    auto const text = webcpp::csv::serialize(conformance::demo_manifest(), ec);
    return text.empty() ? 0 : 1;
}
