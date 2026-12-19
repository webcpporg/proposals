// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Describe a record once, rename one member for every format and print the
// key orders a format can select at run time.

#include <webcpp/wire/schema.hpp>

#include <boost/describe.hpp>

#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

namespace wire = webcpp::wire;

struct file_entry {
    std::string name;
    std::uint64_t size{};
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

// Every format writes and matches "length" for this member unless it has its own override.
template <>
inline constexpr std::string_view wire::field_name<&file_entry::size> = "length";

// A binding states which leaves and keys a format admits.
struct binding {
    template <class T>
    static constexpr bool leaf = std::same_as<T, std::string> || std::same_as<T, std::uint64_t>;
};

int main() {
    using schema = wire::record_schema<file_entry, binding>;
    static_assert(schema::unique, "two members resolve to the same key");
    auto print = [](char const* label, wire::key_order order) {
        std::cout << label << ':';
        for (auto i : schema::permutation(order))
            std::cout << ' ' << schema::declared[i];
        std::cout << '\n';
    };
    print("declaration", wire::key_order::declaration);
    print("bytewise", wire::key_order::bytewise);
    print("length_first", wire::key_order::length_first);
    std::cout << "find(\"length\") = member " << schema::find("length") << '\n';
}
