// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/algorithm/compute_root.hpp>

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/system/result.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <utility>
#include "support/checked_main.hpp"

namespace wi = webcpp::intrusive;
using boost::system::result;

namespace {
// The client keeps the highest level first. No optional slots or common base.
struct table {
    using value_type = unsigned;
    std::array<unsigned, 4> values{};
    std::uint8_t accepted{};
    unsigned writes{};
    std::size_t missing_level = 4;

    [[nodiscard]] std::uint8_t leaf_count() const noexcept { return accepted; }

    [[nodiscard]] std::uint8_t leaf_capacity() const noexcept {
        return static_cast<std::uint8_t>((1u << values.size()) - 1);
    }

    [[nodiscard]] unsigned const* peak(std::size_t level) const noexcept {
        return level != missing_level && level < values.size() &&
                       ((static_cast<unsigned>(accepted) >> level) & 1u) != 0u
                   ? &values[values.size() - 1 - level]
                   : nullptr;
    }

    void publish(std::size_t level, unsigned value) noexcept {
        values[values.size() - 1 - level] = value;
        ++accepted;
        ++writes;
    }
};

// Inspection does not require a mutation primitive.
struct view {
    using value_type = unsigned;
    table const& ref;

    [[nodiscard]] std::uint8_t leaf_count() const noexcept { return ref.leaf_count(); }

    [[nodiscard]] unsigned const* peak(std::size_t level) const noexcept { return ref.peak(level); }
};

struct reset_table {
    using value_type = unsigned;
    table storage;

    [[nodiscard]] auto leaf_count() const noexcept { return storage.leaf_count(); }

    [[nodiscard]] auto leaf_capacity() const noexcept { return storage.leaf_capacity(); }

    [[nodiscard]] auto peak(std::size_t level) const noexcept { return storage.peak(level); }

    void publish(std::size_t level, unsigned value) noexcept { storage.publish(level, value); }

    void clear() noexcept { storage.accepted = 0; }
};

struct database {
    reset_table records;
};

}  // namespace

template <>
struct webcpp::intrusive::frontier_access<database> {
    static reset_table& access(database& db) noexcept { return db.records; }

    static reset_table const& access(database const& db) noexcept { return db.records; }
};

namespace {
struct row {
    unsigned id;
};

constexpr std::array rows{row{1}, row{2}, row{3}, row{4}, row{5}};
constexpr auto parent = [](std::size_t, unsigned left, unsigned right) -> result<unsigned> {
    return (10 * left) + right;
};
constexpr auto pad = [](std::size_t, unsigned last) -> result<unsigned> { return last * 11; };
constexpr auto empty = [] -> result<unsigned> { return 0u; };

template <class P>
concept can_reduce =
    requires(P& peaks) { wi::compute_root(rows, peaks, parent, pad, empty, &row::id); };
template <class P>
concept can_append = requires(P& peaks) { wi::append(peaks, 1u, parent); };

struct invalid {
    using value_type = unsigned;
    [[nodiscard]] int leaf_count() const;
    [[nodiscard]] unsigned const* peak(std::size_t) const;
};

struct throwing {
    using value_type = unsigned;
    [[nodiscard]] unsigned leaf_count() const;
    [[nodiscard]] unsigned leaf_capacity() const;
    [[nodiscard]] unsigned const* peak(std::size_t) const;
    void publish(std::size_t, unsigned);
};

static_assert(wi::readable_frontier<view> && !wi::readable_frontier<invalid>);
static_assert(wi::appendable_frontier<table> && !wi::appendable_frontier<throwing>);
static_assert(!wi::appendable_frontier<view> && !wi::appendable_frontier<table const>);
static_assert(wi::resettable_frontier<database> && !wi::resettable_frontier<table>);
static_assert(!can_reduce<table> && can_reduce<database> && !can_reduce<int>);
static_assert(can_append<table> && !can_append<table const> && !can_append<view>);
static_assert(std::same_as<wi::frontier_value_t<database>, unsigned>);

// A callback must not be able to rewind the algorithm's own height cursor.
struct mutable_parent {
    result<unsigned> operator()(std::size_t&, unsigned, unsigned) const;
};

struct mutable_tail {
    result<unsigned> operator()(std::size_t&, unsigned) const;
};

struct mutable_height {
    using value_type = unsigned;
    [[nodiscard]] unsigned leaf_count() const;
    unsigned const* peak(std::size_t&) const;
};

struct mutable_publish {
    using value_type = unsigned;
    [[nodiscard]] unsigned leaf_count() const;
    [[nodiscard]] unsigned leaf_capacity() const;
    [[nodiscard]] unsigned const* peak(std::size_t) const;
    void publish(std::size_t&, unsigned) noexcept;
};
template <class Tail>
concept can_finalize =
    requires(view const& peaks, Tail tail) { wi::root(peaks, parent, tail, empty); };
static_assert(!wi::ordered_parent<mutable_parent, unsigned>);
static_assert(!can_finalize<mutable_tail>);
static_assert(!wi::readable_frontier<mutable_height>);
static_assert(!wi::appendable_frontier<mutable_publish>);

void transactionality() {
    table peaks;
    BOOST_TEST(wi::append_range(peaks, rows.begin(), rows.begin() + 3, parent, &row::id));
    auto const prior = peaks.values;
    auto const fail = [](std::size_t h, unsigned left, unsigned right) -> result<unsigned> {
        if (h == 1) {
            return wi::error::conflict;
        }
        return parent(h, left, right);
    };
    BOOST_TEST(wi::append(peaks, 4u, fail).error() == wi::error::conflict);
    BOOST_TEST(peaks.values == prior && peaks.writes == 3 && peaks.accepted == 3);
    BOOST_TEST(wi::root(view{peaks}, parent, pad, empty) == 153u);
    BOOST_TEST(wi::append(peaks, 4u, parent));
    BOOST_TEST(wi::root(view{peaks}, parent, pad, empty) == 154u);
    BOOST_TEST(peaks.writes == 4 && peaks.values[1] == 154);
}

// A broken external reader can lose either the first or a later peak.
void missing_peak() {
    table peaks;
    if (!BOOST_TEST(wi::append_range(peaks, rows.begin(), rows.begin() + 3, parent, &row::id))) {
        return;
    }
    auto const stored = peaks.values;
    for (auto const gap : std::array{0u, 1u}) {
        peaks.missing_level = gap;
        BOOST_TEST(wi::root(view{peaks}, parent, pad, empty).error() == wi::error::invalid_state);
        BOOST_TEST(wi::append(peaks, 4u, parent).error() == wi::error::invalid_state);
        BOOST_TEST(peaks.accepted == 3 && peaks.writes == 3 && peaks.values == stored);
    }
    peaks.missing_level = peaks.values.size();
    BOOST_TEST(wi::append(peaks, 4u, parent));
    BOOST_TEST(wi::root(peaks, parent, pad, empty) == 154u);
}

void projected() {
    database db;
    BOOST_TEST(wi::assign_range(db, rows, parent, &row::id));
    BOOST_TEST(db.records.storage.accepted == 5 && wi::root(db, parent, pad, empty) == 2145u);
    BOOST_TEST(wi::assign_range(db, rows.begin(), rows.end(), parent, &row::id));
    BOOST_TEST(db.records.storage.accepted == 5);
    db.records.storage.writes = 0;
    auto const first = wi::compute_root(rows, db, parent, pad, empty, &row::id);
    BOOST_TEST(first == 2145u);
    BOOST_TEST(db.records.storage.writes == 5);
    auto const second =
        wi::compute_root(rows.begin(), rows.end(), db, parent, pad, empty, &row::id);
    BOOST_TEST(first == second && db.records.storage.writes == 10);
    BOOST_TEST(wi::root(std::as_const(db), parent, pad, empty) == 2145u);
    db.records.clear();
    BOOST_TEST(wi::root(db, parent, pad, empty) == 0u);
    for (unsigned i = 0; i < 3; ++i) {
        BOOST_TEST(wi::append_range(db, rows, parent, &row::id));
    }
    BOOST_TEST(wi::append(db, 1u, parent).error() == wi::error::insufficient_capacity);
}
}  // namespace

namespace {
void run_tests() {
    transactionality();
    missing_peak();
    projected();
}
}  // namespace

int main() {
    return webcpp::test::checked_main(run_tests);
}
