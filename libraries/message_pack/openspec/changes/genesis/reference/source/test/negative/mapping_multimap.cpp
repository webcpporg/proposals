// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a multimap could repeat a key on output and hide a duplicate on input.
#include <webcpp/message_pack/adapters.hpp>

#include <map>
#include <string>

int main() {
    std::multimap<std::string, int> const tags{{"a", 1}, {"a", 2}};
    boost::system::error_code ec;
    auto const bytes = webcpp::message_pack::serialize(tags, ec);
    return bytes.empty() ? 1 : 0;
}
