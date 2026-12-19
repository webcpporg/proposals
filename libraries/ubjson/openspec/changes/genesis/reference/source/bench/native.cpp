// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Native UBJSON measurements: parser events, cursor traversal, view
// indexing, typed parse_into, projection, the push encoder, the pull
// serializer and a round trip, over deterministic corpora; plus the native
// direct loops (a hand-written handler that fills the manifest, a
// hand-written encoder loop) against the shared Wire paths that do the same
// work. Every operation is verified before it is timed. Not a test.
//
// Usage: native [--check]. Output: CSV on stdout, one line per operation:
// corpus,operation,input_bytes,median_ns,min_ns,mib_per_s.

#include <webcpp/ubjson.hpp>

#include <webcpp/wire/cursor.hpp>

#include <boost/describe.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ub = webcpp::ubjson;
using code = boost::system::error_code;

struct file_entry {
    std::string name;
    std::uint64_t size{};
    bool operator==(file_entry const&) const = default;
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

template <>
inline constexpr std::string_view webcpp::wire::field_name<&file_entry::size> = "length";

struct manifest {
    std::vector<file_entry> files;
    std::unordered_map<std::string, std::string> tags;
    bool operator==(manifest const&) const = default;
};
BOOST_DESCRIBE_STRUCT(manifest, (), (files, tags))

struct blob {
    std::string name;
    std::vector<std::byte> data;
    bool operator==(blob const&) const = default;
};
BOOST_DESCRIBE_STRUCT(blob, (), (name, data))

struct series {
    std::vector<double> samples;
    std::vector<std::int64_t> ids;
    bool operator==(series const&) const = default;
};
BOOST_DESCRIBE_STRUCT(series, (), (samples, ids))

namespace {

/** The corpus generator: a 64-bit linear congruential sequence, seed 20261219. */
struct lcg {
    std::uint64_t state = 20261219;

    std::uint64_t next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return state >> 11;
    }
};

manifest make_records() {
    lcg g;
    manifest m;
    for (int i = 0; i < 1024; ++i) {
        char name[32];
        std::snprintf(name, sizeof name, "file-%04d.dat", i);
        auto const r = g.next();
        // Sizes spread over every integer marker width.
        std::uint64_t const size = (r % 4 == 0)   ? r % 256
                                   : (r % 4 == 1) ? r % 30000
                                   : (r % 4 == 2) ? r % 2000000000
                                                  : r;
        m.files.push_back({name, size});
    }
    for (int i = 0; i < 16; ++i)
        m.tags["tag-" + std::to_string(i)] = "value-" + std::to_string(g.next() % 100000);
    return m;
}

blob make_binary() {
    blob b{"payload.bin", {}};
    lcg g;
    b.data.resize(256 * 1024);
    for (auto& x : b.data)
        x = static_cast<std::byte>(g.next());
    return b;
}

series make_numbers() {
    lcg g;
    series s;
    for (int i = 0; i < 8192; ++i) {
        s.samples.push_back(static_cast<double>(g.next() % 1000000) / 1024.0);
        s.ids.push_back(static_cast<std::int64_t>(g.next()) - (std::int64_t{1} << 52));
    }
    return s;
}

void require(bool ok, char const* what) {
    if (!ok) {
        std::fprintf(stderr, "check failed: %s\n", what);
        std::exit(1);
    }
}

template <class T>
void keep(T const& value) {
    asm volatile("" : : "r"(&value) : "memory");
}

/** Counts events and payload bytes; no conversion. */
struct counter {
    std::size_t events{}, payload{};

    bool on_document_begin(code&) { return true; }

    bool on_document_end(code&) { return true; }

    bool on_event(ub::event const& e, code&) {
        ++events;
        payload += e.data.size();
        return true;
    }
};

/** A hand-written native handler that fills the manifest from named callbacks. */
struct manifest_handler {
    manifest* out{};
    enum class at { root_key, files, entry_key, tags_key } where{};
    std::string key, text, map_key;
    std::uint64_t* number{};
    std::string* target{};
    int depth{};
    bool failed{};

    bool on_document_begin(code&) {
        out->files.clear();
        out->tags.clear();
        depth = 0;
        return true;
    }

    bool on_document_end(code&) { return true; }

    bool on_null(code&) { return false; }

    bool on_bool(bool, code&) { return false; }

    bool on_integer(std::int64_t v, ub::marker, code& ec) {
        if (!number || v < 0) {
            ec = ub::errc::type_mismatch;
            return false;
        }
        *number = static_cast<std::uint64_t>(v);
        number = nullptr;
        return true;
    }

    bool on_float32(float, code&) { return false; }

    bool on_float64(double, code&) { return false; }

    bool on_char(char, code&) { return false; }

    bool on_string_part(std::string_view s, std::size_t, code&) {
        text.append(s);
        return true;
    }

    bool on_string(std::string_view s, std::size_t, code& ec) {
        text.append(s);
        if (target) {
            *target = std::move(text);
            target = nullptr;
        } else if (depth == 2 && where == at::tags_key) {
            out->tags.emplace(std::move(map_key), std::move(text));
        } else {
            ec = ub::errc::type_mismatch;
            return false;
        }
        text.clear();
        return true;
    }

    bool on_key_part(std::string_view s, std::size_t, code&) {
        key.append(s);
        return true;
    }

    bool on_key(std::string_view s, std::size_t, code& ec) {
        key.append(s);
        if (depth == 1) {
            where = key == "files" ? at::files : at::tags_key;
        } else if (depth == 3) {
            if (key == "name")
                target = &out->files.back().name;
            else if (key == "length")
                number = &out->files.back().size;
            else {
                ec = ub::errc::unknown_field;
                return false;
            }
        } else {
            map_key = std::move(key);
        }
        key.clear();
        return true;
    }

    bool on_high_precision_part(std::string_view s, std::size_t, code&) {
        text.append(s);
        return true;
    }

    bool on_high_precision(std::string_view s, std::size_t, code& ec) {
        text.append(s);
        std::uint64_t v = 0;
        for (char c : text) {
            if (c < '0' || c > '9' || v > (UINT64_MAX - 9) / 10) {
                ec = ub::errc::unsupported_value;
                return false;
            }
            v = v * 10 + static_cast<unsigned>(c - '0');
        }
        text.clear();
        if (!number)
            return false;
        *number = v;
        number = nullptr;
        return true;
    }

    bool on_array_begin(ub::container_header h, code&) {
        ++depth;
        if (h.count)
            out->files.reserve(
                static_cast<std::size_t>(std::min<std::uint64_t>(*h.count, 1 << 16)));
        return true;
    }

    bool on_array_end(std::size_t, code&) {
        --depth;
        return true;
    }

    bool on_object_begin(ub::container_header, code&) {
        ++depth;
        if (depth == 3)
            out->files.emplace_back();
        return true;
    }

    bool on_object_end(std::size_t, code&) {
        --depth;
        return true;
    }
};

/** The records corpus written by a hand-written loop over the push encoder. */
template <class Sink>
void encode_direct(ub::encoder<Sink>& e, manifest const& m) {
    (void)e.begin_object({2, ub::marker::none});
    (void)e.key("files");
    (void)e.begin_array({m.files.size(), ub::marker::none});
    for (auto const& f : m.files) {
        (void)e.begin_object({2, ub::marker::none});
        (void)e.key("name");
        (void)e.string(f.name);
        (void)e.key("length");
        (void)e.integer(f.size);
        (void)e.end_object();
    }
    (void)e.end_array();
    (void)e.key("tags");
    (void)e.begin_object({m.tags.size(), ub::marker::none});
    for (auto const& [k, v] : m.tags) {
        (void)e.key(k);
        (void)e.string(v);
    }
    (void)e.end_object();
    (void)e.end_object();
}

struct timing {
    double median_ns;
    double min_ns;
};

/** Run f in batches; each batch lasts at least 20 ms; 15 batches after warm-up. */
timing measure(std::function<void()> const& f) {
    using clock = std::chrono::steady_clock;
    for (int i = 0; i < 3; ++i)
        f();
    std::size_t reps = 1;
    for (;;) {
        auto const t0 = clock::now();
        for (std::size_t i = 0; i < reps; ++i)
            f();
        auto const ns = std::chrono::duration<double, std::nano>(clock::now() - t0).count();
        if (ns >= 20e6)
            break;
        reps *= 2;
    }
    std::vector<double> per_op;
    for (int b = 0; b < 15; ++b) {
        auto const t0 = clock::now();
        for (std::size_t i = 0; i < reps; ++i)
            f();
        auto const ns = std::chrono::duration<double, std::nano>(clock::now() - t0).count();
        per_op.push_back(ns / static_cast<double>(reps));
    }
    std::sort(per_op.begin(), per_op.end());
    return {per_op[per_op.size() / 2], per_op.front()};
}

bool check_only = false;

void report(char const* corpus, char const* op, std::size_t bytes, std::function<void()> const& f) {
    if (check_only) {
        f();
        return;
    }
    auto const t = measure(f);
    double const mib = static_cast<double>(bytes) / (1024.0 * 1024.0);
    std::printf("%s,%s,%zu,%.1f,%.1f,%.1f\n", corpus, op, bytes, t.median_ns, t.min_ns,
                mib / (t.median_ns * 1e-9));
    std::fflush(stdout);
}

std::string drain64(ub::serializer& sr, std::size_t expected) {
    std::string out;
    out.reserve(expected);
    char chunk[64];
    code ec;
    while (!sr.done()) {
        out.append(sr.read(chunk, ec));
        require(!ec, "serializer");
    }
    return out;
}

template <class T>
void typed_suite(char const* corpus, T const& value) {
    code ec;
    auto const bytes = ub::serialize(value, ec);
    require(!ec, "serialize");
    auto const in = ub::as_bytes(bytes);
    auto const n = bytes.size();

    // Verification before timing.
    {
        T back;
        ub::parse_into(back, in, ec);
        require(!ec && back == value, "parse_into");
        auto doc = ub::parse_view(in);
        require(doc.has_value(), "parse_view");
        T projected;
        ub::adapters::project(doc->root(), projected, ec);
        require(!ec && projected == value, "project");
        ub::serializer sr;
        sr.reset(&value);
        require(drain64(sr, n) == bytes, "serializer");
    }

    report(corpus, "events", n, [&] {
        ub::basic_parser<counter> p(ub::parse_options{});
        code e;
        p.write_some(false, in, e);
        require(!e && p.done(), "events");
        keep(p.handler().events);
    });
    report(corpus, "events_64", n, [&] {
        ub::basic_parser<counter> p(ub::parse_options{});
        code e;
        std::size_t used = 0;
        while (!p.done() && !e) {
            auto const k = std::min<std::size_t>(64, n - used);
            used += p.write_some(used + k < n, in.subspan(used, k), e);
        }
        require(!e, "events_64");
        keep(p.handler().events);
    });
    report(corpus, "cursor", n, [&] {
        code e;
        ub::cursor c(in, e);
        std::size_t events = 0;
        while (!c.done()) {
            ++events;
            c.next(e);
        }
        require(!e, "cursor");
        keep(events);
    });
    report(corpus, "view", n, [&] {
        auto doc = ub::parse_view(in);
        require(doc.has_value(), "view");
        keep(doc->record_count());
    });
    report(corpus, "parse_into", n, [&] {
        T out;
        code e;
        ub::parse_into(out, in, e);
        require(!e, "parse_into");
        keep(out);
    });
    report(corpus, "parser_for_64", n, [&] {
        T out;
        ub::parser_for<T> p(ub::parse_options{}, &out);
        code e;
        std::size_t used = 0;
        while (!p.done() && !e) {
            auto const k = std::min<std::size_t>(64, n - used);
            used += p.write_some(used + k < n, in.subspan(used, k), e);
        }
        require(!e, "parser_for_64");
        keep(out);
    });
    report(corpus, "cursor_typed", n, [&] {
        T out;
        code e;
        ub::cursor c(in, e);
        ub::adapters::typed_reader<T> reader(out);
        webcpp::wire::drive(c, reader, e);
        require(!e, "cursor_typed");
        keep(out);
    });
    {
        auto doc = ub::parse_view(in);
        report(corpus, "project_only", n, [&] {
            T out;
            code e;
            ub::adapters::project(doc->root(), out, e);
            require(!e, "project_only");
            keep(out);
        });
    }
    report(corpus, "view_and_project", n, [&] {
        auto doc = ub::parse_view(in);
        require(doc.has_value(), "view_and_project");
        T out;
        code e;
        ub::adapters::project(doc->root(), out, e);
        require(!e, "view_and_project");
        keep(out);
    });
    report(corpus, "serialize", n, [&] {
        code e;
        auto out = ub::serialize(value, e);
        require(!e && out.size() == n, "serialize");
        keep(out);
    });
    report(corpus, "serializer_64", n, [&] {
        ub::serializer sr;
        sr.reset(&value);
        char chunk[64];
        code e;
        std::size_t total = 0;
        while (!sr.done()) {
            total += sr.read(chunk, e).size();
            require(!e, "serializer_64");
        }
        require(total == n, "serializer_64 size");
        keep(total);
    });
    report(corpus, "round_trip", n, [&] {
        code e;
        auto out = ub::serialize(value, e);
        T back;
        ub::parse_into(back, out, e);
        require(!e, "round_trip");
        keep(back);
    });
}

void native_loops(manifest const& m) {
    code ec;
    auto const bytes = ub::serialize(m, ec);
    auto const in = ub::as_bytes(bytes);
    auto const n = bytes.size();
    {
        std::string direct;
        ub::encoder<ub::append_sink<std::string>> e{ub::append_sink<std::string>(direct)};
        encode_direct(e, m);
        require(e.done() && !e.error() && direct == bytes, "encode_direct");
        manifest out;
        ub::basic_parser<manifest_handler> p(ub::parse_options{});
        p.handler().out = &out;
        p.write_some(false, in, ec);
        require(!ec && out == m, "native handler");
    }
    report("records", "native_handler", n, [&] {
        manifest out;
        ub::basic_parser<manifest_handler> p(ub::parse_options{});
        p.handler().out = &out;
        code e;
        p.write_some(false, in, e);
        require(!e, "native_handler");
        keep(out);
    });
    report("records", "encoder_direct", n, [&] {
        std::string out;
        ub::encoder<ub::append_sink<std::string>> e{ub::append_sink<std::string>(out)};
        encode_direct(e, m);
        require(e.done(), "encoder_direct");
        keep(out);
    });
    report("records", "encoder_wire", n, [&] {
        std::string out;
        ub::encoder<ub::append_sink<std::string>> e{ub::append_sink<std::string>(out)};
        webcpp::wire::output_traversal<manifest, ub::adapters::detail::wire_binding> t(m);
        ub::adapters::detail::wire_writer<decltype(e)> w{e};
        while (!t.done())
            require(static_cast<bool>(t(w)), "encoder_wire step");
        keep(out);
    });
}

}  // namespace

int main(int argc, char** argv) {
    check_only = argc > 1 && std::strcmp(argv[1], "--check") == 0;
    if (!check_only)
        std::printf("corpus,operation,input_bytes,median_ns,min_ns,mib_per_s\n");
    auto const records = make_records();
    auto const binary = make_binary();
    auto const numbers = make_numbers();
    file_entry const small{"demo", 42};
    typed_suite("small", small);
    typed_suite("records", records);
    typed_suite("binary", binary);
    typed_suite("numbers", numbers);
    native_loops(records);
    if (check_only)
        std::printf("check: every operation verified\n");
}
