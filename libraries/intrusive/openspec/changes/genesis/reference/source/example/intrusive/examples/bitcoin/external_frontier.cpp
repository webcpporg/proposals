// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// tag::external-table[]
#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/algorithm/compute_root.hpp>

#include "fixture.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>

namespace wi = webcpp::intrusive;
namespace btc = example::bitcoin;

namespace {
// The application keeps hashes and flags in a fixed table with reversed levels.
// Values in inactive rows stay alive and must never be returned as active peaks.
class block_index {
public:
    using value_type = btc::commitment;

    [[nodiscard]] std::size_t leaf_count() const noexcept { return count_; }

    [[nodiscard]] std::size_t leaf_capacity() const noexcept {
        return (std::size_t{1} << records_.size()) - 1;
    }

    [[nodiscard]] value_type const* peak(std::size_t level) const noexcept {
        if (level >= records_.size() || ((count_ >> level) & 1u) == 0u) {
            return nullptr;
        }
        return &records_[records_.size() - 1 - level];
    }

    void publish(std::size_t level, value_type const& next) noexcept {
        records_[records_.size() - 1 - level] = next;
        ++count_;
    }

    void clear() noexcept { count_ = 0; }

private:
    std::array<value_type, 3> records_{};
    std::size_t count_{};
};

static_assert(wi::resettable_frontier<block_index>);
}  // namespace

// end::external-table[]

namespace {
int run_example() {
    // tag::external-reduction[]
    std::array<btc::commitment, 5> ids{};
    for (std::size_t i = 0; i < ids.size(); ++i) {
        ids[i].hash_value[0] = static_cast<std::uint8_t>(i + 1);
    }
    block_index state;
    auto const stream = std::span(ids);
    if (!wi::append_range(state, stream.first(4), btc::parent)) {
        return 1;
    }
    auto const prefix = wi::root(state, btc::parent, btc::duplicate, btc::empty);
    if (!prefix || !wi::append(state, ids.back(), btc::parent)) {
        return 1;
    }
    auto const result = wi::root(state, btc::parent, btc::duplicate, btc::empty);
    if (!result || result->hash_value != btc::anchor() || result->mutated) {
        return 1;
    }
    auto const rebuilt = wi::compute_root(ids, state, btc::parent, btc::duplicate, btc::empty);
    if (!rebuilt || rebuilt->hash_value != result->hash_value || rebuilt->mutated) {
        return 1;
    }
    // end::external-reduction[]
    std::printf("External table, %zu leaves. Bitcoin root verified.\n", state.leaf_count());
    return 0;
}
}  // namespace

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
