// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: The event writer declares no integer operation: a number would come back as text.
#include <webcpp/csv.hpp>

#include <string>

int main() {
    std::string text;
    webcpp::csv::string_sink sink(text);
    webcpp::csv::encoder e(sink);
    webcpp::csv::adapters::event_writer<decltype(e)> w{e};
    return w.integer(false, 42) ? 0 : 1;
}
