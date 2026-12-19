// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a char member has no UBJSON mapping (it is neither an integer nor
// text), so a record holding one is not a source.
#include <webcpp/ubjson/serializer.hpp>

#include <boost/describe.hpp>

struct letter {
    char c{};
};
BOOST_DESCRIBE_STRUCT(letter, (), (c))

int main() {
    boost::system::error_code ec;
    (void)webcpp::ubjson::serialize(letter{}, ec);
    return 0;
}
