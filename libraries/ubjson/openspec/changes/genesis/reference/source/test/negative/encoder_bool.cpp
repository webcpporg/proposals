// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a boolean is not an integer; T and F are written with boolean().
#include <webcpp/ubjson/encoder.hpp>

#include <string>

int main() {
    std::string out;
    webcpp::ubjson::encoder<webcpp::ubjson::append_sink<std::string>> e{
        webcpp::ubjson::append_sink<std::string>(out)};
    (void)e.integer(true);
    return 0;
}
