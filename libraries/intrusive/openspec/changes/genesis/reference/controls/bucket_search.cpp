// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Equivalent valid buckets. Identical C++ descriptors keep key and record ownership constant.
#include <webcpp/intrusive/bucket_tree.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>

namespace wi = webcpp::intrusive;
using slot = wi::bucket_entry<unsigned>;
using block = std::span<slot const>;
using label = std::string_view;

extern "C" std::size_t wrapped_linear(block slots, std::size_t live, label key, std::size_t depth) {
    return wi::trees::storage_traits<wi::bucket_arena<unsigned>>::locate(slots, live, key, depth);
}

extern "C" std::size_t direct_linear(block slots, std::size_t live, label key, std::size_t depth) {
    auto suffix = key.substr(depth);
    for (std::size_t i = 0; i < live; ++i) {
        if (slots[i].key.substr(depth) == suffix)
            return i;
    }
    return live;
}

extern "C" std::size_t wrapped_hash(block slots, std::size_t live, label key, std::size_t depth) {
    using arena = wi::bucket_arena<unsigned, std::uint32_t, wi::hash_bucket>;
    return wi::trees::storage_traits<arena>::locate(slots, live, key, depth);
}

extern "C" std::size_t direct_hash(block slots, std::size_t, label key, std::size_t depth) {
    auto suffix = key.substr(depth);
    auto offset = std::hash<label>{}(suffix) % slots.size();
    while (slots[offset].value && slots[offset].key.substr(depth) != suffix) {
        if (++offset == slots.size())
            offset = 0;
    }
    return offset;
}

int main() {
    unsigned value = 1;
    std::array<slot, 8> linear{}, hashed{};
    std::array<label, 4> keys{"x", "xa", "xb", "xc"};
    for (std::size_t i = 0; i < keys.size(); ++i) {
        linear[i] = {keys[i], &value};
        hashed[direct_hash(hashed, i, keys[i], 1)] = linear[i];
    }
    for (auto key : {"x", "xa", "xb", "xc", "xd", "xq"}) {
        if (direct_linear(linear, keys.size(), key, 1) !=
                wrapped_linear(linear, keys.size(), key, 1) ||
            direct_hash(hashed, keys.size(), key, 1) != wrapped_hash(hashed, keys.size(), key, 1))
            return 1;
    }
}
