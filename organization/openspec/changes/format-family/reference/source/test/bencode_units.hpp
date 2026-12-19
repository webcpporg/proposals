// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_DATA_FORMATS_TEST_BENCODE_UNITS_HPP
#define WEBCPP_DATA_FORMATS_TEST_BENCODE_UNITS_HPP

#include <webcpp/data_formats/bencode.hpp>

#include <boost/describe.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace app {
struct file_entry {
    std::string name;
    std::uint64_t size{};
    bool operator==(file_entry const&) const = default;
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))
}  // namespace app

// A specialization declared through the family alias is the owner's specialization.
template <>
inline constexpr std::string_view
    webcpp::data_formats::bencode::adapters::field_name<&app::file_entry::size> = "length";

std::string encode_in_second_unit(app::file_entry const& value);

#endif
