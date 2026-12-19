// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Describe a record once, write it as UBJSON and read it back.

// tag::program[]
#include <webcpp/ubjson.hpp>

#include <boost/describe.hpp>

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

struct file_entry {
    std::string name;
    std::uint64_t size{};
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

// Every format writes `size` under the key "length".
template <>
inline constexpr std::string_view webcpp::wire::field_name<&file_entry::size> = "length";

int main() {
    namespace ub = webcpp::ubjson;
    boost::system::error_code ec;

    // tag::serialize[]
    file_entry const entry{"demo", 42};
    std::string const bytes = ub::serialize(entry, ec);
    // end::serialize[]
    if (ec)
        return 1;
    std::printf("%zu bytes:", bytes.size());
    for (unsigned char c : bytes)
        std::printf(" %02x", c);
    std::printf("\n");

    // tag::parse_into[]
    file_entry back;
    ub::parse_into(back, bytes, ec);
    // end::parse_into[]
    if (ec)
        return 1;
    std::printf("name %s, length %llu\n", back.name.c_str(),
                static_cast<unsigned long long>(back.size));

    // A closed record refuses a key it does not describe.
    ub::parse_into(back,
                   std::string_view("{U\x04nameS\x55\x01xU\x05owner"
                                    "Z}"),
                   ec);
    std::printf("unknown key: %s\n", ec.message().c_str());
}

// end::program[]
