// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/basic_parser.hpp>

#include <boost/core/lightweight_test.hpp>
#include <concepts>

namespace bc = webcpp::bencode;

struct observer {
    bc::result<bc::flow> operator()(bc::event const&) { return bc::flow::next; }
};

struct mutable_event {
    bc::result<bc::flow> operator()(bc::event&) { return bc::flow::next; }
};

struct untyped {
    bool operator()(bc::event const&) { return true; }
};

static_assert(bc::event_handler_for<observer>);
static_assert(!bc::event_handler_for<mutable_event>);
static_assert(!bc::event_handler_for<untyped>);
static_assert(!bc::event_handler_for<void>);
static_assert(!std::copyable<bc::basic_parser<observer>>);
static_assert(!std::constructible_from<bc::basic_parser<observer>, observer&&>);

int main() {
    return boost::report_errors();
}
