// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/wire.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <list>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wire = webcpp::wire;
using boost::system::error_code;

namespace {

// An indexed cursor with independent counters for its two ways of advancing.
struct cursor {
    std::span<wire::event const> events;
    std::size_t after_subtree{};
    std::size_t at{};
    std::size_t advances{};
    std::size_t skips{};
    bool refuse{};
    error_code failure{};

    [[nodiscard]] bool done() const { return failure || at == events.size(); }

    [[nodiscard]] error_code error() const { return failure; }

    [[nodiscard]] wire::event current() const { return events[at]; }

    void advance_to(std::size_t position, error_code& ec) {
        if (refuse) {
            failure = wire::errc::incomplete;
        }
        ec = failure;
        if (!ec) {
            at = position;
        }
    }

    void next(error_code& ec) {
        ++advances;
        advance_to(at + 1, ec);
    }

    void skip(error_code& ec) {
        ++skips;
        advance_to(after_subtree, ec);
    }
};

void cursor_control() {
    using enum wire::event_kind;
    std::array const events{
        wire::event{.kind = begin_array},
        wire::make_integer(1),
        wire::event{.kind = end_array},
        wire::make_integer(2),
        wire::make_integer(3),
    };
    cursor in{.events = events, .after_subtree = 3};
    std::vector<wire::event_kind> visited;
    auto skip = [&](wire::event const& e, error_code&) {
        visited.push_back(e.kind);
        return wire::flow::skip;
    };
    error_code ec;
    BOOST_TEST(wire::drive(in, skip, ec) == wire::drive_status::completed);
    BOOST_TEST(!ec && in.done());
    BOOST_TEST(visited == (std::vector{begin_array, integer, integer}));
    BOOST_TEST_EQ(in.skips, 1u);
    BOOST_TEST_EQ(in.advances, 2u);

    // A failing advance takes precedence over stop, and a failing native
    // skip must not fall back to walking descendants. Both errors persist.
    for (auto const action : {wire::flow::stop, wire::flow::skip}) {
        cursor broken{.events = events, .after_subtree = 3, .refuse = true};
        std::size_t deliveries = 0;
        auto visitor = [&](wire::event const&, error_code&) {
            ++deliveries;
            return action;
        };
        for (int attempt = 0; attempt < 2; ++attempt) {
            ec.clear();
            BOOST_TEST(wire::drive(broken, visitor, ec) == wire::drive_status::failed);
            BOOST_TEST(broken.done() && ec == wire::errc::incomplete);
            BOOST_TEST_EQ(deliveries, 1u);
            BOOST_TEST_EQ(broken.skips, action == wire::flow::skip ? 1u : 0u);
            BOOST_TEST_EQ(broken.advances, action == wire::flow::stop ? 1u : 0u);
        }
    }
}

// A writer with a transient refusal. It never accepts bytes on failure.
struct fragment_writer {
    wire::fragment_state fragments{};
    std::size_t reject{};
    std::size_t attempts{};
    std::string accepted;

    bool fragment(wire::event const& e, bool first) {
        BOOST_TEST_EQ(first, accepted.empty());
        if (attempts++ == reject) {
            return false;
        }
        accepted.append(wire::as_text(e.data));
        return true;
    }

    static error_code error_of(bool /*result*/) { return wire::errc::sink_rejected; }
};

wire::event part(std::string_view bytes, bool partial) {
    auto e = wire::make_text(bytes);
    e.count = 6;
    e.where = wire::position::element;
    e.depth = 1;
    e.partial = partial;
    return e;
}

// A conflicting parent must be refused before reaching the writer.
void wrong_parent(fragment_writer& writer, wire::event const& next) {
    auto const attempts = writer.attempts;
    auto const remaining = writer.fragments.remaining;
    for (bool const change_depth : {false, true}) {
        auto other = next;
        if (change_depth) {
            ++other.depth;
        } else {
            other.where = wire::position::key;
        }
        error_code ec;
        wire::forward(other, writer, ec);
        BOOST_TEST(ec == wire::errc::unsupported_value);
        BOOST_TEST_EQ(writer.attempts, attempts);
        BOOST_TEST_EQ(writer.fragments.remaining, remaining);
    }
}

void fragment_retries() {
    std::array const events{part("ab", true), part("cd", true), part("ef", false)};
    constexpr std::string_view expected = "abcdef";
    for (std::size_t fail = 0; fail < events.size(); ++fail) {
        cursor in{.events = events};
        fragment_writer writer{.reject = fail, .accepted = {}};
        wire::encoder_visitor visitor{writer};
        error_code ec;
        BOOST_TEST(wire::drive(in, visitor, ec) == wire::drive_status::failed);
        BOOST_TEST(ec == wire::errc::sink_rejected);
        BOOST_TEST_EQ(in.at, fail);
        BOOST_TEST_EQ(writer.accepted, expected.substr(0, 2 * fail));
        auto const remaining = fail == 0 ? 0 : expected.size() - (2 * fail);
        BOOST_TEST_EQ(writer.fragments.remaining, remaining);
        if (fail != 0) {
            wrong_parent(writer, events[fail]);
        }
        ec.clear();
        BOOST_TEST(wire::drive(in, visitor, ec) == wire::drive_status::completed);
        BOOST_TEST(!ec && in.done());
        BOOST_TEST_EQ(in.advances, events.size());
        BOOST_TEST_EQ(writer.accepted, expected);
        BOOST_TEST_EQ(writer.attempts, events.size() + 1);
        BOOST_TEST_EQ(writer.fragments.remaining, 0u);
    }
}

struct checked_binding {
    template <class T>
    static constexpr bool leaf = std::same_as<T, int>;

    static error_code error(wire::errc code) {
        if (code == wire::errc::sink_rejected) {
            return boost::system::errc::make_error_code(boost::system::errc::no_buffer_space);
        }
        return wire::make_error_code(code);
    }
};

enum class rejection { full, boolean, pair, unchanged };

// A destination with room for one complete value. The void response tests
// that the reader verifies actual growth even when insertion reports nothing.
template <rejection Mode>
struct one_slot {
    std::list<int> values{99};
    std::size_t clears{};
    std::size_t attempts{};

    [[nodiscard]] auto begin() const { return values.begin(); }

    [[nodiscard]] auto end() const { return values.end(); }

    // Keep the explicit responses independent of the growth check.
    [[nodiscard]] auto size() const
        requires(Mode == rejection::unchanged)
    {
        return values.size();
    }

    void clear() {
        ++clears;
        values.clear();
    }

    [[nodiscard]] bool full() const { return Mode == rejection::full && !values.empty(); }

    auto push_back(int value) {
        ++attempts;
        bool const inserted = values.empty();
        if (inserted) {
            values.push_back(value);
        }
        if constexpr (Mode == rejection::boolean) {
            return inserted;
        } else if constexpr (Mode == rejection::pair) {
            return std::pair{values.begin(), inserted};
        }
    }
};

template <rejection Mode>
void refused_insertion() {
    using enum wire::event_kind;
    std::array const events{
        wire::event{.kind = begin_array},
        wire::make_integer(7),
        wire::make_integer(8),
        wire::event{.kind = end_array},
    };
    cursor in{.events = events};
    one_slot<Mode> out;
    static_assert(std::ranges::sized_range<one_slot<Mode> const> == (Mode == rejection::unchanged));
    wire::typed_reader<one_slot<Mode>, checked_binding> reader(out);
    error_code ec;
    BOOST_TEST(wire::drive(in, reader, ec) == wire::drive_status::failed);
    BOOST_TEST(ec == boost::system::errc::no_buffer_space);
    BOOST_TEST_EQ(in.at, 2u);
    BOOST_TEST(!reader.done());
    BOOST_TEST_EQ(out.clears, 1u);
    BOOST_TEST_EQ(out.attempts, Mode == rejection::full ? 1u : 2u);
    BOOST_TEST(out.values == std::list{7});
}

}  // namespace

int main() {
    cursor_control();
    fragment_retries();
    refused_insertion<rejection::full>();
    refused_insertion<rejection::boolean>();
    refused_insertion<rejection::pair>();
    refused_insertion<rejection::unchanged>();
    return boost::report_errors();
}
