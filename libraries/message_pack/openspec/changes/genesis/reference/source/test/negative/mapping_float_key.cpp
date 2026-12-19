// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: dynamic map keys are str or integers; a floating key has no typed mapping.
#include <webcpp/message_pack/adapters.hpp>

#include <map>

int main() {
    std::map<double, int> out;
    boost::system::error_code ec;
    webcpp::message_pack::parse_into(out, webcpp::message_pack::byte_view{}, ec);
    return ec ? 1 : 0;
}
