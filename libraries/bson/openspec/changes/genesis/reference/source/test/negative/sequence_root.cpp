// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a BSON root is always a document, so a sequence cannot be
// serialized alone.
#include <webcpp/bson.hpp>

#include <cstdint>
#include <vector>

int main() {
    boost::system::error_code ec;
    auto out = webcpp::bson::serialize(std::vector<std::int32_t>{1, 2}, ec);
    return out.empty() ? 0 : 1;
}
