// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Tests that a depth of content past what every default stack holds is refused as it compiles, by
// a name that says what to write in its place, which clang's -verify finds. The expectations are
// longer than a line, which clang-format would otherwise break.

#include <webcpp/json_schema/validator/options.hpp>

namespace js = webcpp::json_schema;

// clang-format off
// expected-note@webcpp/json_schema/validator/options.hpp:* {{non-constexpr function 'a_content_depth_past_256_is_written_with_unchecked' cannot be used in a constant expression}}
// expected-note@webcpp/json_schema/validator/options.hpp:* {{declared here}}
int main() {
    constexpr js::content_depth most{256};
    constexpr js::content_depth asked = js::content_depth::unchecked(257);
    // expected-error@+2 {{call to consteval function 'webcpp::json_schema::content_depth::content_depth' is not a constant expression}}
    // expected-note@+1 {{in call to 'content_depth(257)'}}
    const js::content_depth refused{257};
    return most.levels() + asked.levels() + refused.levels() == 0 ? 1 : 0;
}
// clang-format on
