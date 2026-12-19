// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: Columns are never keys: a dynamic map has no table shape.
#include <webcpp/csv.hpp>

#include <map>
#include <string>

int main() {
    std::map<std::string, std::string> const tags{{"k", "v"}};
    boost::system::error_code ec;
    return static_cast<int>(webcpp::csv::serialize(tags, ec).size());
}
