// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Native BSON benchmark: every reader and writer of the library over three
// deterministic inputs, plus the native direct loops next to the shared Wire
// paths. Not a test; build it in release mode (see README.md). `--check`
// verifies every result once without timing.

#include <webcpp/bson.hpp>

#include <boost/describe.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory_resource>
#include <string>
#include <string_view>
#include <vector>

namespace bson = webcpp::bson;
namespace wire = webcpp::wire;
using code = boost::system::error_code;

namespace model {

struct file_entry {
    std::string name;
    std::uint64_t size{};
    bool operator==(file_entry const&) const = default;
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

struct manifest {
    std::vector<file_entry> files;
    std::map<std::string, std::string> tags;
    bool operator==(manifest const&) const = default;
};
BOOST_DESCRIBE_STRUCT(manifest, (), (files, tags))

struct blob {
    std::string name;
    std::vector<std::byte> data;
    bool operator==(blob const&) const = default;
};
BOOST_DESCRIBE_STRUCT(blob, (), (name, data))

}  // namespace model

template <>
inline constexpr std::string_view webcpp::wire::field_name<&model::file_entry::size> = "length";

namespace {

/** The recorded seed of the generated inputs. */
constexpr std::uint64_t seed = 0x5eed'b50e'0000'2026ULL;

struct splitmix {
    std::uint64_t state;

    std::uint64_t next() {
        std::uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
};

[[noreturn]] void fail(char const* what) {
    std::fprintf(stderr, "check failed: %s\n", what);
    std::exit(1);
}

void require(bool ok, char const* what) {
    if (!ok)
        fail(what);
}

/** Opaque use of a value, so the optimizer keeps the work. */
volatile std::uint64_t sink_value = 0;

void keep(std::uint64_t v) {
    sink_value = sink_value + v;
}

// Inputs ----------------------------------------------------------------------

model::file_entry small_value() {
    return {"demo", 42};
}

model::manifest records_value() {
    splitmix r{seed};
    model::manifest m;
    for (int i = 0; i < 1024; ++i)
        m.files.push_back({"file-" + std::to_string(i) + ".bin", r.next() >> 20});
    for (int i = 0; i < 16; ++i)
        m.tags["tag-" + std::to_string(i)] = "value-" + std::to_string(r.next() % 1000);
    return m;
}

model::blob binary_value() {
    splitmix r{seed + 1};
    model::blob b;
    b.name = "payload";
    b.data.resize(256 * 1024);
    for (auto& x : b.data)
        x = static_cast<std::byte>(r.next());
    return b;
}

// Native consumers ---------------------------------------------------------------

/** Counts events and payload bytes from named callbacks. */
struct counter {
    std::uint64_t events{};
    std::uint64_t bytes{};

    bool hit() {
        ++events;
        return true;
    }

    bool on_document_begin(std::size_t, code&) { return hit(); }

    bool on_document_end(std::size_t, code&) { return hit(); }

    bool on_array_begin(std::size_t, code&) { return hit(); }

    bool on_array_end(std::size_t, code&) { return hit(); }

    bool on_key_part(std::string_view s, code&) { return bytes += s.size(), true; }

    bool on_key(std::string_view s, code&) { return bytes += s.size(), hit(); }

    bool on_double(double, code&) { return hit(); }

    bool on_int32(std::int32_t, code&) { return hit(); }

    bool on_int64(std::int64_t v, code&) {
        return bytes += static_cast<std::uint64_t>(v & 1), hit();
    }

    bool on_bool(bool, code&) { return hit(); }

    bool on_null(code&) { return hit(); }

    bool on_undefined(code&) { return hit(); }

    bool on_min_key(code&) { return hit(); }

    bool on_max_key(code&) { return hit(); }

    bool on_datetime(std::int64_t, code&) { return hit(); }

    bool on_timestamp(bson::timestamp, code&) { return hit(); }

    bool on_object_id(bson::object_id const&, code&) { return hit(); }

    bool on_decimal128(bson::decimal128 const&, code&) { return hit(); }

    bool on_string_part(std::string_view s, code&) { return bytes += s.size(), true; }

    bool on_string(std::string_view s, code&) { return bytes += s.size(), hit(); }

    bool on_javascript_part(std::string_view, code&) { return true; }

    bool on_javascript(std::string_view, code&) { return hit(); }

    bool on_symbol_part(std::string_view, code&) { return true; }

    bool on_symbol(std::string_view, code&) { return hit(); }

    bool on_binary_part(bson::byte_view b, std::uint8_t, code&) { return bytes += b.size(), true; }

    bool on_binary(bson::byte_view b, std::uint8_t, code&) { return bytes += b.size(), hit(); }

    bool on_regex_pattern_part(std::string_view, code&) { return true; }

    bool on_regex_pattern(std::string_view, code&) { return true; }

    bool on_regex_options_part(std::string_view, code&) { return true; }

    bool on_regex_options(std::string_view, code&) { return hit(); }

    bool on_db_pointer_namespace_part(std::string_view, code&) { return true; }

    bool on_db_pointer_namespace(std::string_view, code&) { return true; }

    bool on_db_pointer_id(bson::object_id const&, code&) { return hit(); }

    bool on_code_with_scope_begin(std::size_t, code&) { return hit(); }

    bool on_code_with_scope_end(code&) { return hit(); }
};

std::uint64_t parser_events(bson::byte_view in, std::size_t chunk) {
    bson::basic_parser<counter> p({});
    code ec;
    std::size_t at = 0;
    while (!p.done()) {
        auto const n = std::min(chunk, in.size() - at);
        at += p.write_some(at + n != in.size(), in.subspan(at, n), ec);
        require(!ec, "parser");
    }
    return p.handler().events + p.handler().bytes;
}

std::uint64_t cursor_events(bson::byte_view in) {
    code ec;
    bson::cursor c(in, ec);
    std::uint64_t n = 0;
    while (!c.done()) {
        n += c.current().data.size() + 1;
        c.next(ec);
    }
    require(!ec, "cursor");
    return n;
}

struct wire_counter {
    std::uint64_t n{};

    wire::flow operator()(wire::event const& e, code&) {
        n += e.data.size() + 1;
        return wire::flow::next;
    }
};

std::uint64_t wire_cursor_events(bson::byte_view in) {
    code ec;
    bson::wire_cursor c(in, ec);
    wire_counter v;
    wire::drive(c, v, ec);
    require(!ec, "wire cursor");
    return v.n;
}

std::uint64_t view_index(bson::byte_view in, std::pmr::memory_resource* r) {
    auto doc = bson::parse_view(in, bson::parse_options{}, r);
    require(doc.has_value(), "view");
    return doc->record_count();
}

/** The native direct loop: decode a manifest from the native cursor by hand. */
model::manifest manual_manifest(bson::byte_view in) {
    code ec;
    bson::cursor c(in, ec);
    model::manifest m;
    enum class where { root, files, entry, tags } at = where::root;
    std::string key;
    model::file_entry current;
    while (!c.done()) {
        auto const& e = c.current();
        switch (e.kind) {
            case bson::event_kind::key: key.assign(e.text()); break;
            case bson::event_kind::array_begin: at = where::files; break;
            case bson::event_kind::array_end: at = where::root; break;
            case bson::event_kind::document_begin:
                if (at == where::files)
                    at = where::entry;
                else if (at == where::root && key == "tags")
                    at = where::tags;
                break;
            case bson::event_kind::document_end:
                if (at == where::entry) {
                    m.files.push_back(std::move(current));
                    current = {};
                    at = where::files;
                } else if (at == where::tags) {
                    at = where::root;
                }
                break;
            case bson::event_kind::text:
                if (at == where::entry)
                    current.name.assign(e.text());
                else if (at == where::tags)
                    m.tags.emplace(key, e.text());
                break;
            case bson::event_kind::scalar:
                current.size = static_cast<std::uint64_t>(e.int64());
                break;
            default: break;
        }
        c.next(ec);
    }
    require(!ec, "manual manifest");
    return m;
}

/** The native direct loop over a view: navigate and copy by hand. */
model::manifest manual_projection(bson::views::value_view root) {
    model::manifest m;
    for (auto item : *root.at("files")->as_array()) {
        auto entry = *item.as_document();
        m.files.push_back({std::string(*entry.at("name")->as_string()),
                           *entry.at("length")->to_integer<std::uint64_t>()});
    }
    for (auto [k, v] : *root.at("tags")->as_document())
        m.tags.emplace(std::string(k), std::string(*v.as_string()));
    return m;
}

template <class T>
std::vector<std::byte> push_encode(T const& value) {
    std::vector<std::byte> out;
    bson::append_sink<std::vector<std::byte>> sink(out);
    bson::encoder<bson::append_sink<std::vector<std::byte>>> e(sink);
    require(bson::adapters::write(e, value).has_value(), "push encoder");
    return out;
}

template <class T>
std::size_t push_encode_span(T const& value, std::vector<std::byte>& storage) {
    bson::span_sink sink(storage);
    bson::encoder<bson::span_sink> e(sink);
    require(bson::adapters::write(e, value).has_value(), "push encoder into a span");
    return sink.position();
}

template <class T>
std::size_t pull_serialize(T const& value, std::span<std::byte> buffer) {
    bson::serializer sr;
    sr.reset(&value);
    code ec;
    std::size_t total = 0;
    while (!sr.done()) {
        total += sr.read(buffer, ec).size();
        require(!ec, "serializer");
    }
    return total;
}

/** A cheap witness of a decoded value, so the optimizer keeps the decoding. */
std::uint64_t witness(model::file_entry const& v) {
    return v.size + v.name.size();
}

std::uint64_t witness(model::manifest const& v) {
    return v.files.size() + v.tags.size() + v.files.back().size;
}

std::uint64_t witness(model::blob const& v) {
    return v.data.size() + static_cast<std::uint64_t>(v.data.back());
}

// Timing ------------------------------------------------------------------------

struct row {
    std::string input;
    std::string operation;
    std::size_t bytes{};
    std::size_t repeat{};
    double median_ns{};
};

template <class F>
double median_ns(std::size_t repeat, F&& f) {
    std::vector<double> samples;
    for (int round = 0; round < 15; ++round) {
        auto const start = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < repeat; ++i)
            f();
        auto const stop = std::chrono::steady_clock::now();
        samples.push_back(std::chrono::duration<double, std::nano>(stop - start).count() /
                          static_cast<double>(repeat));
    }
    std::sort(samples.begin(), samples.end());
    return samples[samples.size() / 2];
}

template <class T>
void measure(char const* name, T const& value, std::size_t repeat, bool check,
             std::vector<row>& rows) {
    code ec;
    auto const bytes = bson::serialize(value, ec);
    require(!ec, "serialize");
    bson::byte_view const in(bytes);
    require(push_encode(value) == bytes, "push equals pull");
    {
        T a;
        bson::parse_into(a, in, ec);
        require(!ec && a == value, "parse_into result");
        auto doc = bson::parse_view(in);
        T b;
        bson::adapters::project(doc->root(), b, ec);
        require(!ec && b == value, "project result");
    }
    std::array<std::byte, 4096> buffer{};
    std::vector<std::byte> storage(bytes.size());
    std::vector<bson::views::index_record> records(bytes.size() / 2 + 1);
    std::array<std::byte, 1 << 16> arena{};

    auto add = [&](char const* op, auto&& f) {
        if (check) {
            f();
            return;
        }
        rows.push_back({name, op, bytes.size(), repeat, median_ns(repeat, f)});
    };
    add("parser_events", [&] { keep(parser_events(in, in.size())); });
    add("parser_events_64", [&] { keep(parser_events(in, 64)); });
    add("cursor", [&] { keep(cursor_events(in)); });
    add("wire_cursor_drive", [&] { keep(wire_cursor_events(in)); });
    add("view_index", [&] { keep(view_index(in, std::pmr::get_default_resource())); });
    add("view_index_arena", [&] {
        std::pmr::monotonic_buffer_resource r(arena.data(), arena.size());
        keep(view_index(in, &r));
    });
    add("view_index_fixed", [&] {
        auto doc = bson::parse_view(in, records);
        require(doc.has_value(), "fixed view");
        keep(doc->record_count());
    });
    add("parse_into", [&] {
        T out;
        bson::parse_into(out, in, ec);
        require(!ec, "parse_into");
        keep(witness(out));
    });
    add("view_project", [&] {
        auto doc = bson::parse_view(in);
        require(doc.has_value(), "view for projection");
        T out;
        bson::adapters::project(doc->root(), out, ec);
        require(!ec, "project");
        keep(witness(out));
    });
    add("push_encoder_vector", [&] { keep(push_encode(value).size()); });
    add("push_encoder_span", [&] { keep(push_encode_span(value, storage)); });
    add("serializer_4096", [&] { keep(pull_serialize(value, buffer)); });
    add("serialize", [&] {
        auto out = bson::serialize(value, ec);
        keep(out.size());
    });
    add("round_trip", [&] {
        auto out = bson::serialize(value, ec);
        T back;
        bson::parse_into(back, out, ec);
        require(!ec, "round trip");
        keep(witness(back));
    });
    if constexpr (std::same_as<T, model::manifest>) {
        require(manual_manifest(in) == value, "manual manifest");
        add("manual_cursor_loop", [&] { keep(manual_manifest(in).files.size()); });
        add("manual_view_loop", [&] {
            auto doc = bson::parse_view(in);
            keep(manual_projection(doc->root()).files.size());
        });
    }
}

}  // namespace

int main(int argc, char** argv) {
    bool const check = argc > 1 && std::strcmp(argv[1], "--check") == 0;
    std::vector<row> rows;
    measure("small", small_value(), 20000, check, rows);
    measure("records", records_value(), 20, check, rows);
    measure("binary", binary_value(), 50, check, rows);
    if (check) {
        std::printf("check: all results verified\n");
        return 0;
    }
    std::printf("input,operation,bytes,repeat,median_ns,mb_per_s\n");
    for (auto const& r : rows)
        std::printf("%s,%s,%zu,%zu,%.1f,%.1f\n", r.input.c_str(), r.operation.c_str(), r.bytes,
                    r.repeat, r.median_ns, static_cast<double>(r.bytes) / r.median_ns * 1000.0);
}
