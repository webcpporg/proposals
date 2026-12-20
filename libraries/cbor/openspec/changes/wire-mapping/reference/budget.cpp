// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/data_formats/cbor/adapters/diagnostics.hpp>
#include <webcpp/data_formats/cbor/adapters/wire/codecs.hpp>

#include <array>
#include <cstdint>
#include <memory_resource>
#include <optional>
#include <vector>

namespace cbor = webcpp::data_formats::cbor;
namespace codecs = webcpp::codecs;

int main() {
    // Two integers. The last one lies outside the initial input budget.
    constexpr std::array<std::uint8_t, 3> packet{0x82, 0x01, 0x02};
    std::pmr::monotonic_buffer_resource resource;
    std::pmr::vector<int> readings(&resource);
    readings.reserve(8);
    readings.assign({9, 8});
    auto const* const storage = readings.data();
    auto const capacity = readings.capacity();
    auto const retained = [&] {
        return readings.get_allocator().resource() == &resource && readings.data() == storage &&
               readings.capacity() == capacity;
    };

    cbor::format settings;
    settings.reading.max_input_bytes = packet.size() - 1;
    std::optional<cbor::diagnostic> error;
    auto const limited = cbor::adapters::with_diagnostics(settings, error);
    auto const status = codecs::decode_into(limited, packet, readings);
    if (status || status.error() != cbor::errc::size_limit || !error ||
        error->code != status.error()) {
        return 1;
    }
    if (!retained() || readings.size() != 2 || readings[0] != 9 || readings[1] != 8) {
        return 2;
    }
    if (error->stage != cbor::error_stage::resource || error->offset != 0U ||
        error->item_offset != 0U || error->path_size != 0U) {
        return 3;
    }

    // A retry at the exact limit clears the old diagnostic and reuses the vector.
    settings.reading.max_input_bytes = packet.size();
    auto const exact = cbor::adapters::with_diagnostics(settings, error);
    if (!codecs::decode_into(exact, packet, readings) || error || !retained()) {
        return 4;
    }
    return readings.size() == 2 && readings[0] == 1 && readings[1] == 2 ? 0 : 5;
}
