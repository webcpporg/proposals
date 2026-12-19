// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// reason: MessagePack has a boolean type; a bool is never written as an integer.
#include <webcpp/message_pack/encoder.hpp>

int main() {
    webcpp::message_pack::count_sink sink;
    webcpp::message_pack::encoder<webcpp::message_pack::count_sink> e(sink);
    return e.integer(true) ? 0 : 1;
}
