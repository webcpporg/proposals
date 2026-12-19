// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: CSV fields are text; a binary member has no CSV form.
#include <webcpp/csv.hpp>

#include <boost/describe.hpp>

#include <cstddef>
#include <string_view>
#include <vector>

struct blob {
    std::vector<std::byte> payload;
};
BOOST_DESCRIBE_STRUCT(blob, (), (payload))

int main() {
    std::vector<blob> out;
    boost::system::error_code ec;
    webcpp::csv::parse_into(out, std::string_view("payload\r\nx\r\n"), ec);
    return ec ? 1 : 0;
}
