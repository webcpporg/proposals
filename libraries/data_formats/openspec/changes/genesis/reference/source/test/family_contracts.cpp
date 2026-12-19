// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "support/formats.hpp"

#include <boost/core/lightweight_test.hpp>
#include <boost/describe.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

namespace formats = webcpp::test::formats;
namespace codecs = webcpp::codecs;

struct entry {
    std::string name;
    std::uint64_t length{};
    bool operator==(entry const&) const = default;
};
BOOST_DESCRIBE_STRUCT(entry, (), (name, length))

struct small_entry {
    std::string name;
    std::uint8_t length{};
};
BOOST_DESCRIBE_STRUCT(small_entry, (), (name, length))

// A checked front end with a small transport budget. Real adapters do not
// necessarily have a finite maximum length we can exercise in a unit test.
template <class Format>
struct checked_format {
    Format const& format;
    unsigned& calls;
    bool invalid{};
};

}  // namespace

namespace webcpp::codecs {

template <class Format>
struct codec<checked_format<Format>> {
    static std::optional<error> configuration_fault(checked_format<Format> const& f) noexcept {
        return f.invalid ? std::optional{error::invalid_prefix} : std::nullopt;
    }
};

template <class Format>
struct value_codec<checked_format<Format>, entry> {
    static constexpr output_kind output = value_codec<Format, entry>::output;
    static constexpr std::size_t max_decode_input_size = 40;
    using source = std::conditional_t<output == output_kind::text, std::string_view,
                                      std::span<std::uint8_t const>>;

    static result<void> decode_into(checked_format<Format> const& f, source bytes, entry& out) {
        ++f.calls;
        return webcpp::codecs::decode_into(f.format, bytes, out);
    }
};

}  // namespace webcpp::codecs

namespace {

template <class Case>
using unit = std::conditional_t<Case::root == formats::root_kind::table, char, std::uint8_t>;

template <class Case>
auto transport(std::string_view bytes) {
    if constexpr (Case::root == formats::root_kind::table) {
        return std::string(bytes);
    } else {
        return std::vector<std::uint8_t>(bytes.begin(), bytes.end());
    }
}

template <class Case>
void preflight(Case const& fixture) {
    typename Case::format_type const format{};
    unsigned calls{};
    checked_format wrapper{.format = format, .calls = calls, .invalid = true};
    entry out{.name = "previous", .length = 81};
    out.name.reserve(96);
    auto const* storage = out.name.data();
    auto const capacity = out.name.capacity();
    auto const unchanged = [&] {
        BOOST_TEST_EQ(calls, 0u);
        BOOST_TEST_EQ(out.name, "previous");
        BOOST_TEST_EQ(out.length, 81u);
        BOOST_TEST(out.name.data() == storage);
        BOOST_TEST_EQ(out.name.capacity(), capacity);
    };
    auto const too_large = transport<Case>(std::string(41, 'x'));
    auto const invalid = codecs::decode_into(wrapper, too_large, out);
    BOOST_TEST(!invalid && invalid.error() == codecs::error::invalid_prefix);
    unchanged();
    wrapper.invalid = false;
    auto const refused = codecs::decode_into(wrapper, too_large, out);
    BOOST_TEST(!refused && refused.error() == codecs::error::input_too_long);
    unchanged();
    auto const good = transport<Case>(fixture.bytes);
    BOOST_TEST(codecs::decode_into(wrapper, good, out).has_value());
    BOOST_TEST_EQ(calls, 1u);
    BOOST_TEST(out.name == "demo" && out.length == 42);
}

template <class Case>
void reference_bytes(Case const& fixture) {
    typename Case::format_type const format{};
    entry const expected{.name = "demo", .length = 42};
    auto const input = transport<Case>(fixture.bytes);
    auto const n = input.size();
    auto const owned = codecs::encode(format, expected);
    BOOST_TEST(owned && *owned == input);
    BOOST_TEST_EQ(codecs::encoded_size(format, expected), n);
    auto const decoded = codecs::decode<entry>(format, input);
    BOOST_TEST(decoded && *decoded == expected);
    if (decoded) {
        auto const round = codecs::encode(format, *decoded);
        BOOST_TEST(round && *round == input);
    }
}

template <class Case>
void bounded_output(Case const& fixture) {
    typename Case::format_type const format{};
    entry const expected{.name = "demo", .length = 42};
    auto const input = transport<Case>(fixture.bytes);
    auto const n = input.size();
    // Protect both ends of the span. A size refusal must precede the first write.
    constexpr auto guard = static_cast<unit<Case>>(0x5a);
    std::array<unit<Case>, 64> buffer{};
    if (!BOOST_TEST(n > 0 && n + 2 <= buffer.size())) {
        return;
    }
    // Saturation means the format rejected the size. Even a larger span cannot help.
    BOOST_TEST_EQ(codecs::encoded_size(fixture.limited, expected),
                  (std::numeric_limits<std::size_t>::max)());
    auto const budget = codecs::encode(fixture.limited, expected);
    BOOST_TEST(!budget && budget.error() == codecs::error::input_too_long);
    buffer.fill(guard);
    for (auto const capacity : {std::size_t{0}, n, buffer.size() - 2}) {
        auto const blocked =
            codecs::encode(fixture.limited, expected, std::span(buffer).subspan(1, capacity));
        BOOST_TEST(!blocked && blocked.error() == codecs::error::input_too_long);
        BOOST_TEST(std::ranges::all_of(buffer, [](auto byte) { return byte == guard; }));
    }
    for (std::size_t capacity = 0; capacity < n; ++capacity) {
        buffer.fill(guard);
        auto const target = std::span(buffer).subspan(1, capacity);
        auto const result = codecs::encode(format, expected, target);
        BOOST_TEST(!result && result.error() == codecs::error::output_too_small);
        BOOST_TEST(std::ranges::all_of(buffer, [](auto byte) { return byte == guard; }));
    }
    auto const target = std::span(buffer).subspan(1, n);
    auto const exact = codecs::encode(format, expected, target);
    BOOST_TEST(exact && *exact == n);
    BOOST_TEST(std::ranges::equal(target, input));
    BOOST_TEST(buffer.front() == guard && buffer[n + 1] == guard);
}

template <class Case>
void direct_recovery(Case const& fixture) {
    typename Case::format_type const format{};
    entry out{.name = "stale", .length = 99};
    auto const bad = transport<Case>(fixture.invalid);
    auto const rejected = codecs::decode_into(format, bad, out);
    BOOST_TEST(!rejected && rejected.error());
    BOOST_TEST(!codecs::decode<entry>(format, bad));
    // The failure can update a prefix. The same object must still accept new input.
    {
        auto input = transport<Case>(fixture.bytes);
        BOOST_TEST(codecs::decode_into(format, input, out).has_value());
        std::ranges::fill(input, unit<Case>{});
    }
    BOOST_TEST(out.name == "demo" && out.length == 42);
    auto const too_large = codecs::encode(format, entry{.name = "limit", .length = 256});
    if (!BOOST_TEST(too_large.has_value())) {
        return;
    }
    small_entry small{};
    BOOST_TEST(!codecs::decode_into(format, *too_large, small));
    auto const input = transport<Case>(fixture.bytes);
    BOOST_TEST(codecs::decode_into(format, input, small).has_value());
    BOOST_TEST(small.name == "demo" && small.length == 42);
}

void recover_partial_vector() {
    namespace mp = webcpp::data_formats::message_pack;
    std::pmr::monotonic_buffer_resource resource;
    std::pmr::vector<int> out(&resource);
    out.reserve(8);
    out.assign({1, 2, 3});
    auto const* const storage = out.data();
    auto const capacity = out.capacity();
    constexpr std::array<std::uint8_t, 4> partial{0x92, 7, 0xcd, 1};
    auto const failed = codecs::decode_into(mp::formats::message_pack, partial, out);
    BOOST_TEST(!failed && failed.error() == mp::errc::incomplete);
    BOOST_TEST(!out.empty() && out.front() == 7);
    BOOST_TEST(out.get_allocator().resource() == &resource);
    constexpr std::array<std::uint8_t, 2> valid{0x91, 42};
    BOOST_TEST(codecs::decode_into(mp::formats::message_pack, valid, out).has_value());
    BOOST_TEST(out.size() == 1 && out.front() == 42);
    BOOST_TEST(out.data() == storage && out.capacity() == capacity);
}

}  // namespace

int main() {
    formats::each([](auto const& fixture) {
        preflight(fixture);
        reference_bytes(fixture);
        bounded_output(fixture);
        direct_recovery(fixture);
    });
    recover_partial_vector();
    return boost::report_errors();
}
