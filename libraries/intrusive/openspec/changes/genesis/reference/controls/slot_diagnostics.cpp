// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// A dedicated, single-translation-unit process. Never link this handler into a user program.
#define BOOST_ENABLE_ASSERT_HANDLER
#define BOOST_ASSERT_HANDLER_IS_NORETURN
#include <boost/assert.hpp>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <webcpp/intrusive/trees/iterator.hpp>

#if defined(BOOST_ASSERT_IS_VOID) || defined(BOOST_DISABLE_ASSERTS) || defined(NDEBUG)
#error This test requires active Boost assertions.
#endif

namespace boost {
void assertion_failed(char const* expression, char const* /*function_name*/, char const* file_name,
                      long line_number) {
    if (!std::string_view(file_name).ends_with("webcpp/intrusive/trees/iterator.hpp")) {
        std::_Exit(87);
    }
    std::printf("assert %s trees/iterator.hpp %ld\n", expression, line_number);
    if (std::fflush(stdout) != 0) {
        std::_Exit(88);
    }
    std::_Exit(86);
}
}  // namespace boost

int main(int count, char* const* values) {
    if (count != 2) {
        return 2;
    }
    std::string_view const mode(values[1]);
    std::optional<unsigned> slot;
    if (mode == "zero" || mode == "released") {
        slot.emplace(0);
    }
    if (mode == "released") {
        slot.reset();
    }
    auto const& item = webcpp::intrusive::detail::read_slot<unsigned>{}(slot);
    if (mode != "zero" || item != 0) {
        return 1;
    }
    std::puts("zero present");
}
