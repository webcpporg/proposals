// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Pump events from a cursor into two visitors: one stops after each key and
// resumes without redelivery, the other fills an application record.

// tag::program[]
#include <webcpp/wire.hpp>

#include <boost/describe.hpp>

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace wire = webcpp::wire;

namespace {

struct file_entry {
    std::string name;
    std::uint64_t size{};
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

}  // namespace

template <>
inline constexpr std::string_view wire::field_name<&file_entry::size> = "length";

namespace {

struct binding {
    template <class T>
    static constexpr bool leaf = std::same_as<T, std::string> || std::same_as<T, std::uint64_t>;
};

// A cursor over recorded events. A format's cursor reads bytes instead.
class recorded {
    std::vector<wire::event> events_;
    std::size_t at_{};

public:
    explicit recorded(std::vector<wire::event> events) : events_(std::move(events)) {}

    [[nodiscard]] bool done() const { return at_ == events_.size(); }

    [[nodiscard]] wire::event current() const { return events_[at_]; }

    void next(boost::system::error_code& /*ec*/) { ++at_; }
};

std::vector<wire::event> entry_events() {
    wire::event open{};
    wire::event close{};
    open.kind = wire::event_kind::begin_map;
    close.kind = wire::event_kind::end_map;
    return {
        open,
        wire::make_text("name"),
        wire::make_text("demo"),
        wire::make_text("length"),
        wire::make_unsigned(42),
        close,
    };
}

}  // namespace

int main() {
    // 1. Stop after every key; each call of drive resumes after the consumed event.
    recorded keys(entry_events());
    wire::position_tracker where;
    auto stop_at_keys = [&](wire::event const& e, boost::system::error_code&) {
        auto annotated = e;
        where.annotate(annotated);
        if (annotated.where != wire::position::key) {
            return wire::flow::next;
        }
        std::cout << "key " << wire::as_text(e.data) << '\n';
        return wire::flow::stop;
    };
    boost::system::error_code ec;
    while (wire::drive(keys, stop_at_keys, ec) == wire::drive_status::stopped) {
        std::cout << "resumed\n";
    }

    // 2. Fill a record directly from events, without a document.
    recorded input(entry_events());
    file_entry out{};
    wire::typed_reader<file_entry, binding> reader(out);
    wire::drive(input, reader, ec);
    std::cout << "record " << out.name << ' ' << out.size << (ec ? " error" : "") << '\n';
}
// end::program[]
