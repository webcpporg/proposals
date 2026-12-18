// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/conversion.hpp>

#include <string_view>
#include <vector>

int main() {
    namespace bc = webcpp::bencode;
    // reason: Every nested element would outlive the temporary owner.
    (void)bc::value_to<std::vector<std::string_view>>(bc::value{});
}
