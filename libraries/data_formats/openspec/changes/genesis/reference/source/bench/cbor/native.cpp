// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include "../manifest.hpp"
#include "../samples.hpp"

#include <webcpp/data_formats/cbor.hpp>
#include <webcpp/data_formats/cbor/adapters/handler.hpp>
#include <webcpp/data_formats/cbor/adapters/wire.hpp>
#include <webcpp/data_formats/cbor/adapters/wire/codecs.hpp>
#include <webcpp/wire/cursor.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace {
namespace cbor = webcpp::data_formats::cbor;
namespace wire = webcpp::wire;
using sample::require;
using code = boost::system::error_code;

struct counter {
    std::size_t& seen;

    cbor::result<cbor::event_action> operator()(cbor::event_view const& event) const {
        seen += 1 + static_cast<std::size_t>(event.type());
        return cbor::event_action::proceed;
    }
};

auto parser_for(std::size_t& seen) {
    return cbor::basic_parser(cbor::adapters::event_handler(counter{seen}));
}

std::size_t events(cbor::bytes_view rest, std::size_t chunk) {
    std::size_t seen = 0;
    auto parser = parser_for(seen);
    while (!rest.empty()) {
        auto const n = (std::min)(rest.size(), chunk);
        auto const r = parser.write_some(rest.first(n));
        require(r && r->consumed == n, "parser");
        rest = rest.subspan(n);
    }
    require(parser.finish().has_value(), "finish");
    return seen;
}

// Hand-written encoder for the same declaration order as the general profile.
void direct(cbor::bytes_encoder& e, model::manifest const& m) {
    require(e.begin_map(2) && e.text("files") && e.begin_array(m.files.size()), "manifest");
    for (auto const& file : m.files)
        require(e.begin_map(2) && e.text("name") && e.text(file.name) && e.text("length") &&
                    e.unsigned_integer(file.size) && e.end_map(),
                "file");
    require(e.end_array() && e.text("tags") && e.begin_map(m.tags.size()), "tags");
    for (auto const& [key, value] : m.tags)
        require(e.text(key) && e.text(value), "tag");
    require(e.end_map() && e.end_map(), "manifest end");
}

template <class T>
void run(std::string_view name, T const& value, std::size_t repeat) {
    auto const source = webcpp::codecs::encode(cbor::format{}, value);
    require(source.has_value(), "fixture");
    cbor::bytes_view const input(*source);
    sample::workload const group{name, input.size(), repeat};
    group.conversions<cbor::adapters::serializer>(cbor::format{}, input, value);

    auto const expected = events(input, input.size());
    group.measure("parser_events", [&] { sample::observe(events(input, input.size())); });
    group.measure("parser_events_64", [&] { sample::observe(events(input, 64)); });
    group.measure("cursor", [&](bool verify) {
        cbor::bytes_cursor cursor(input);
        std::size_t seen = 0;
        for (;;) {
            auto const result = cursor.next();
            require(result.has_value(), "cursor");
            if (!*result)
                break;
            seen += 1 + static_cast<std::size_t>((**result).type());
        }
        require(!verify || seen == expected, "cursor trace");
        sample::observe(seen);
    });
    group.measure("wire_cursor_drive", [&] {
        code ec;
        cbor::adapters::wire_cursor cursor(input, ec);
        std::size_t count = 0;
        auto visit = [&](wire::event const& event, code& /*error*/) {
            count += 1 + event.data.size();
            return wire::flow::next;
        };
        require(!ec && wire::drive(cursor, visit, ec) == wire::drive_status::completed && !ec,
                "Wire drive");
        sample::observe(count);
    });

    auto const view = cbor::views::read(input);
    require(view.has_value(), "lazy view");
    auto const root = view->root().as_map();
    require(root.has_value(), "map");
    auto const count = cbor::views::measure_index(*root);
    require(count.has_value(), "index size");
    std::vector<cbor::views::index_record> slots(*count);
    cbor::views::index_workspace workspace(slots);
    group.measure("view_lazy", [&] {
        auto const item = cbor::views::read(input);
        require(item.has_value(), "view");
        sample::retain(*item);
    });
    group.measure("view_index_fixed", [&] {
        auto const index = root->indexed(workspace);
        require(index && index->size() == slots.size(), "map index");
        sample::retain(*index);
    });
    auto const index = root->indexed(workspace);
    require(index.has_value(), "index");
    group.measure("index_reuse", [&] {
        std::size_t bytes = 0;
        for (auto const& entry : *index)
            bytes += entry.key.encoded_bytes().size() + entry.value.encoded_bytes().size();
        sample::observe(bytes);
    });
    group.measure("project_only", [&](bool verify) {
        T out{};
        code ec;
        cbor::adapters::project(view->root(), out, ec);
        require(!ec && (!verify || out == value), "project");
        sample::retain(out);
    });
    std::vector<std::uint8_t> storage(input.size());
    auto push = [&](auto write, bool verify) {
        cbor::bytes_encoder encoder{cbor::span_sink(cbor::writable_bytes(storage))};
        write(encoder);
        auto const n = encoder.finish();
        require(n && *n == input.size() && (!verify || std::ranges::equal(input, storage)),
                "encoder bytes");
        sample::observe(storage);
    };
    group.measure("encoder_wire", [&](bool verify) {
        push([&](auto& e) { require(cbor::adapters::write(e, value).has_value(), "write"); },
             verify);
    });
    if constexpr (std::same_as<T, model::manifest>) {
        group.measure("encoder_direct",
                      [&](bool verify) { push([&](auto& e) { direct(e, value); }, verify); });
    }
}

}  // namespace

int main(int argc, char** argv) {
    using parser = decltype(parser_for(std::declval<std::size_t&>()));
    if (!sample::begin<parser, cbor::bytes_cursor, cbor::views::index_record,
                       cbor::adapters::serializer>(argc, argv))
        return 0;
    run("small", small_value(), 300);
    run("records", records_value(), 3);
    run("binary", binary_value(), 4);
}
