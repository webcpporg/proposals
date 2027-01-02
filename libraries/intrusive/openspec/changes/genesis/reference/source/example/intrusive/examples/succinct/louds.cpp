// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::louds[]
#include <webcpp/intrusive/succinct.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {
int run_example() {
    namespace wi = webcpp::intrusive;
    using dictionary = wi::basic_succinct_trie_view<int>;
    constexpr std::array<std::string_view, 3> words{"be", "a", "b"};
    constexpr std::array scores{12, 7, 3};
    std::array<std::size_t, 12> scratch{};
    auto required = wi::succinct_requirements(words, scratch);
    if (!required || required->labels > 3) {
        return 1;
    }

    std::array<std::uint64_t, 1> degrees{};
    std::array<std::uint64_t, 1> terminals{};
    std::array<std::uint8_t, 3> labels{};
    std::array<std::size_t, 3> ids{};
    wi::succinct_storage const tables{
        .topology = degrees,
        .labels = labels,
        .terminals = terminals,
        .ids = ids,
    };
    auto built = dictionary::build(words, scores, tables, scratch);
    if (!built) {
        return 1;
    }
    auto const* score = built->find("be");
    if (score == nullptr) {
        return 1;
    }
    std::printf("%zu nodes, %zu records, score %d\n", built->node_count(), built->size(), *score);
    return 0;
}
}  // namespace

// end::louds[]

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_example();
    } catch (...) {
        return 2;
    }
#else
    return run_example();
#endif
}
