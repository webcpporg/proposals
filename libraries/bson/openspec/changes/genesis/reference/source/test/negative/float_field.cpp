// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: BSON has no 32-bit float, so a float field has no exact mapping.
#include <webcpp/bson.hpp>

#include <boost/describe.hpp>

struct sample {
    float ratio;
};
BOOST_DESCRIBE_STRUCT(sample, (), (ratio))

int main() {
    boost::system::error_code ec;
    auto out = webcpp::bson::serialize(sample{1.5f}, ec);
    return out.empty() ? 0 : 1;
}
