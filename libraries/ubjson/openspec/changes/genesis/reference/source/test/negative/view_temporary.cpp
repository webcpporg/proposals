// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: a temporary owning byte vector cannot back a borrowed index.
#include <webcpp/ubjson/views.hpp>

#include <cstddef>
#include <vector>

int main() {
    auto result = webcpp::ubjson::parse_view(std::vector<std::byte>{});
    return !result;
}
