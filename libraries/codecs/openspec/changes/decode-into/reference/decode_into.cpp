// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Read up to three big-endian temperature readings in tenths of a degree.
#include <webcpp/codecs.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory_resource>
#include <span>
#include <string_view>
#include <vector>

namespace {
struct big_endian_t {
    static constexpr std::string_view name = "big_endian";
};

static_assert(webcpp::codecs::format<big_endian_t>);

inline constexpr big_endian_t big_endian{};

struct temperatures {
    std::pmr::vector<std::uint16_t> tenths;

    explicit temperatures(std::pmr::memory_resource& resource) : tenths(&resource) {}

    temperatures(temperatures const&) = delete;
    temperatures& operator=(temperatures const&) = delete;
};
}  // namespace

namespace webcpp::codecs {
template <>
struct value_formats<temperatures> {
    using formats = format_list<big_endian_t>;
};

template <>
struct value_codec<big_endian_t, temperatures> {
    static constexpr output_kind output = output_kind::bytes;
    static constexpr bool requires_counted_input = true;
    static constexpr std::size_t max_decode_input_size = 6;

    static result<void> decode_into(big_endian_t const& /*format*/,
                                    std::span<std::uint8_t const> input,
                                    temperatures& destination) {
        destination.tenths.clear();
        while (!input.empty()) {
            if (input.size() < 2) {
                return error::invalid_length;
            }
            destination.tenths.push_back(
                static_cast<std::uint16_t>((unsigned{input[0]} << 8U) | input[1]));
            input = input.subspan(2);
        }
        return {};
    }
};
}  // namespace webcpp::codecs

template <class Input>
concept reading_input = requires(Input const& input, temperatures& batch) {
    webcpp::codecs::decode_into(big_endian, input, batch);
};
static_assert(!reading_input<decltype("AB")>);

int main() {
    namespace codecs = webcpp::codecs;
    std::pmr::monotonic_buffer_resource pool;
    temperatures batch(pool);
    auto& values = batch.tenths;
    values.reserve(3);
    constexpr std::array<std::uint8_t, 4> first{0, 215, 1, 4};
    if (!codecs::decode_into(big_endian, first, batch) ||
        !std::ranges::equal(values, std::array{215, 260})) {
        return 1;
    }
    auto const* const storage = values.data();
    auto const capacity = values.capacity();
    auto const retained = [&] {
        return values.data() == storage && values.capacity() == capacity &&
               values.get_allocator().resource() == &pool;
    };

    // Codecs rejects an oversized input before the hook clears the vector.
    constexpr std::array<std::uint8_t, 7> oversized{};
    auto const refused = codecs::decode_into(big_endian, oversized, batch);
    if (refused || refused.error() != codecs::error::input_too_long ||
        !std::ranges::equal(values, std::array{215, 260}) || !retained()) {
        return 2;
    }

    // This hook retains the complete prefix when the last reading is truncated.
    constexpr std::array<std::uint8_t, 3> truncated{0, 230, 1};
    auto const partial = codecs::decode_into(big_endian, truncated, batch);
    if (partial || partial.error() != codecs::error::invalid_length ||
        !std::ranges::equal(values, std::array{230}) || !retained()) {
        return 3;
    }

    constexpr std::array<std::uint8_t, 6> retry{0, 191, 1, 0, 0, 199};
    if (!codecs::decode_into(big_endian, retry, batch) ||
        !std::ranges::equal(values, std::array{191, 256, 199}) || !retained()) {
        return 4;
    }
    std::cout << "Recovered " << values.size() << " readings in the original buffer\n";
}
