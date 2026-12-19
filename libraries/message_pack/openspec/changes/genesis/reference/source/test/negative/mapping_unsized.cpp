// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a MessagePack head declares its count, so a sequence of unknown size has no mapping.
#include <webcpp/message_pack/adapters.hpp>

#include <forward_list>

int main() {
    std::forward_list<int> const values{1, 2};
    boost::system::error_code ec;
    auto const bytes = webcpp::message_pack::serialize(values, ec);
    return bytes.empty() ? 1 : 0;
}
