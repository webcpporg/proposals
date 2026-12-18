// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <cstdint>
#include <cstdlib>
#include <webcpp/bencode/views.hpp>

// The strict validator and the compact index share grammar, but use different
// consumers. Every accepted node must point inside the unchanged source.
extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const* data, std::size_t size) {
    namespace be = webcpp::bencode;
    if (size > 65536)
        return 0;
    auto wire = std::as_bytes(std::span(data, size));
    auto valid = be::validate_canonical(wire);
    auto doc = be::views::parse_view(wire);
    if (valid.has_value() != doc.has_value())
        std::abort();
    if (!doc)
        return 0;
    auto root = doc->root();
    if (root.encoded_size() != size || root.encoded_bytes().data() != wire.data())
        std::abort();
    for (auto v : be::views::descendants(root)) {
        auto where = v.source_range();
        if (where.end.value > size || where.begin.value >= where.end.value ||
            v.encoded_bytes().data() != wire.data() + where.begin.value)
            std::abort();
        if (v.is_integer())
            (void)v.try_to_number<std::int64_t>();
    }
    return 0;
}
