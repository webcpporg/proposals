// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a char member is neither text nor a number, so the record has no mapping.
#include <webcpp/message_pack/adapters.hpp>

#include <boost/describe.hpp>

struct letter {
    char value;
};
BOOST_DESCRIBE_STRUCT(letter, (), (value))

int main() {
    letter out{};
    boost::system::error_code ec;
    webcpp::message_pack::parse_into(out, webcpp::message_pack::byte_view{}, ec);
    return ec ? 1 : 0;
}
