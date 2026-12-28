// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Two numbers with nothing but the library: compiles the 2020-12 meta-schema 100 times and
// validates it against itself 1,000 times, and prints the median of each in nanoseconds, as
// `compile,warm`. It reads no file, so that it runs on every target alike.

#include <webcpp/json_schema.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

using steady = std::chrono::steady_clock;

// The median time of `times` calls of `what`, or -1 when one of them returns false.
template <class What>
long long median_of(std::size_t times, What what) {
    std::vector<long long> took;
    took.reserve(times);
    for (std::size_t i = 0; i < times; ++i) {
        const auto start = steady::now();
        const bool held = what();
        const auto end = steady::now();
        if (!held) {
            return -1;
        }
        took.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
    }
    const auto middle = took.begin() + static_cast<std::ptrdiff_t>(times / 2);
    std::ranges::nth_element(took, middle);
    return *middle;
}

}  // namespace

int main() {
    const auto meta_schema =
        js::parse(js::detail::find_meta_schema(js::uri_of(js::dialect::draft2020_12))->text);
    const js::validator validator;
    const long long compile =
        median_of(100, [&] { return validator.compile(*meta_schema).has_value(); });
    const auto schema = validator.compile(*meta_schema);
    const long long warm =
        schema ? median_of(1000, [&] { return schema->is_valid(meta_schema->value); }) : -1;
    if (compile < 0 || warm < 0) {
        std::cerr << "micro: the meta-schema is refused, or not valid against itself\n";
        return 1;
    }
    std::cout << compile << ',' << warm << '\n';
}
