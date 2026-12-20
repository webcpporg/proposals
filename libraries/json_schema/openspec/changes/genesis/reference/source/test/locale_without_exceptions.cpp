// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The locale header is refused by name in a build without exceptions.

// clang-format off
// expected-error@*:* {{<webcpp/json_schema/output/locale.hpp> needs exceptions: Boost.Locale reports errors by throwing}}
// clang-format on
#include <webcpp/json_schema/output/locale.hpp>
