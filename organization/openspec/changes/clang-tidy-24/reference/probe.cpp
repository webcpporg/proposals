// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Build the two negative controls independently. Both should fail static analysis.
namespace {
struct level {
    int index;

#ifdef IMPLICIT_CONVERSION
    constexpr operator int() const { return index; }
#else
    explicit(false) constexpr operator int() const { return index; }
#endif
};

constexpr int root_index = level{1};
static_assert(root_index == 1);

template <auto const& Keys>
struct dictionary {
    static constexpr auto const& source_keys = Keys;
};

template <auto const& Keys>
consteval auto make_dictionary() {
    return dictionary<Keys>{};
}

constexpr level entry{1};
using result_type = decltype(make_dictionary<entry>());
static_assert(result_type::source_keys.index == root_index);

#ifdef EXTRA_PARENTHESES
constexpr int lookup(int position) {
    return (position);
}

static_assert(lookup(1) == root_index);
#endif
}  // namespace
