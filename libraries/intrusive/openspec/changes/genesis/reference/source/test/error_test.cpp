// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <string_view>
#include <webcpp/intrusive/error.hpp>

int main() {
    namespace wi = webcpp::intrusive;
    for (int error_number = 1; error_number <= 11; ++error_number) {
        boost::system::result<bool> const failure_result = static_cast<wi::error>(error_number);
        BOOST_TEST(!failure_result.has_value());
        auto const error_code = failure_result.error();
        BOOST_TEST_EQ(error_code.value(), error_number);
        BOOST_TEST(std::string_view(error_code.category().name()) == "webcpp.intrusive");
        std::array<char, 3> short_buffer = {'?', '?', '?'};
        BOOST_TEST(std::string_view(error_code.message(short_buffer.data(), short_buffer.size())) ==
                   error_code.message());
        BOOST_TEST_EQ(short_buffer[2], 0);
        BOOST_TEST(!error_code.message().starts_with("unknown"));
    }
    BOOST_TEST(wi::category().message(100).starts_with("unknown"));
    return boost::report_errors();
}
