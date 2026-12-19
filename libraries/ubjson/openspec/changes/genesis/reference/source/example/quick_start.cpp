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
#include <print>
#include <string>
#include <string_view>

namespace {

struct file_entry {
    std::string name;
    std::uint64_t size{};
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

}  // namespace

// Every format writes `size` under the key "length".
template <>
inline constexpr std::string_view webcpp::wire::field_name<&file_entry::size> = "length";

int main() {
    namespace ub = webcpp::ubjson;
    boost::system::error_code ec;

    // tag::serialize[]
    file_entry const entry{.name = "demo", .size = 42};
    std::string const bytes = ub::serialize(entry, ec);
    // end::serialize[]
    if (ec) {
        return 1;
    }
    std::print("{} bytes:", bytes.size());
    for (unsigned char const c : bytes) {
        std::print(" {:02x}", c);
    }
    std::print("\n");

    // tag::parse_into[]
    file_entry back;
    ub::parse_into(back, bytes, ec);
    // end::parse_into[]
    if (ec) {
        return 1;
    }
    std::println("name {}, length {}", back.name, static_cast<unsigned long long>(back.size));

    // A closed record refuses a key it does not describe.
    ub::parse_into(back,
                   std::string_view("{U\x04nameS\x55\x01xU\x05owner"
                                    "Z}"),
                   ec);
    std::println("unknown key: {}", ec.message());
}

// end::program[]
