// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a char is a text unit, not an integer, so it has no exact BSON
// mapping; text is std::string.
#include <webcpp/bson.hpp>

#include <boost/describe.hpp>

struct sample {
    char letter;
};
BOOST_DESCRIBE_STRUCT(sample, (), (letter))

int main() {
    boost::system::error_code ec;
    auto out = webcpp::bson::serialize(sample{'a'}, ec);
    return out.empty() ? 0 : 1;
}
