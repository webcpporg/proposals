// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Native CSV measurements: every reading and writing path over the same
// deterministic tables, with the direct native loops beside the shared Wire
// paths. Not a test: run it from run.sh in a release build.

#include <webcpp/csv.hpp>
#include <webcpp/csv/codecs.hpp>

#include <webcpp/wire/cursor.hpp>

#include <boost/describe.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory_resource>
#include <string>
#include <string_view>
#include <vector>

namespace csv = webcpp::csv;
namespace wire = webcpp::wire;
using code = boost::system::error_code;

namespace {

struct item {
    std::string name;
    std::uint64_t size{};
    double ratio{};
    std::string note;
    bool operator==(item const&) const = default;
};
BOOST_DESCRIBE_STRUCT(item, (), (name, size, ratio, note))

using items = std::vector<item>;

// splitmix64; the seed spells "csv-benc".
struct generator {
    std::uint64_t state = 0x6373762D62656E63ULL;

    std::uint64_t next() {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31U);
    }
};

// rows records; quoted selects how often a note needs quotes (in percent).
items make_items(std::size_t rows, unsigned quoted) {
    generator g;
    items out;
    out.reserve(rows);
    for (std::size_t i = 0; i < rows; ++i) {
        item it;
        it.name = "file-" + std::to_string(i) + ".dat";
        it.size = g.next() % 100000000U;
        it.ratio = static_cast<double>(g.next() % 1000000U) / 1024.0;
        it.note = "plain note number " + std::to_string(g.next() % 1000U);
        if (g.next() % 100U < quoted) {
            it.note += ", with a comma and a \"quote\"";
        }
        out.push_back(std::move(it));
    }
    return out;
}

void require(bool ok, char const* what) {
    if (!ok) {
        std::fprintf(stderr, "check failed: %s\n", what);
        std::exit(1);
    }
}

// Keep a value observable so that the optimizer cannot drop the work.
std::uint64_t volatile sink_value = 0;

void observe(std::uint64_t v) {
    sink_value = sink_value + v;
}

struct counter {
    std::uint64_t fields{};
    std::uint64_t bytes{};

    static bool on_table_begin(code& /*ec*/) { return true; }

    bool on_table_end(std::uint64_t n, code& /*ec*/) {
        bytes += n;
        return true;
    }

    static bool on_row_begin(std::uint64_t /*row*/, code& /*ec*/) { return true; }

    static bool on_row_end(std::uint64_t /*row*/, std::uint64_t /*n*/, code& /*ec*/) {
        return true;
    }

    bool on_field_part(std::string_view s, std::uint64_t /*n*/, code& /*ec*/) {
        bytes += s.size();
        return true;
    }

    bool on_field(std::string_view s, std::uint64_t /*n*/, code& /*ec*/) {
        bytes += s.size();
        ++fields;
        return true;
    }
};

struct wire_counter {
    std::uint64_t texts{};

    wire::flow operator()(wire::event const& e, code& /*ec*/) {
        texts += e.kind == wire::event_kind::text ? 1 : 0;
        return wire::flow::next;
    }
};

using clock_type = std::chrono::steady_clock;

// Median nanoseconds of one run of f over 7 batches of at least 50 ms each.
template <class F>
double measure(F&& f) {
    std::array<double, 7> samples{};
    std::size_t reps = 1;
    for (;;) {
        auto const t0 = clock_type::now();
        for (std::size_t i = 0; i < reps; ++i) {
            f();
        }
        auto const ns = std::chrono::duration<double, std::nano>(clock_type::now() - t0).count();
        if (ns > 50e6) {
            break;
        }
        reps *= 2;
    }
    for (auto& s : samples) {
        auto const t0 = clock_type::now();
        for (std::size_t i = 0; i < reps; ++i) {
            f();
        }
        s = std::chrono::duration<double, std::nano>(clock_type::now() - t0).count() /
            static_cast<double>(reps);
    }
    std::ranges::sort(samples);
    return samples[samples.size() / 2];
}

void report(char const* corpus, char const* operation, std::size_t bytes, std::size_t rows,
            double ns) {
    std::printf("%s,%s,%zu,%zu,%.0f,%.1f,%.1f\n", corpus, operation, bytes, rows, ns,
                static_cast<double>(bytes) / ns * 1e3, ns / static_cast<double>(rows));
}

void run(char const* corpus, items const& data, bool check_only) {
    code ec;
    auto const text = csv::serialize(data, ec);
    require(!ec, "serialize");
    csv::read_options const read;
    csv::parse_options const& parsing = read.parsing;
    std::size_t const rows = data.size();

    // Every path reads the same table back; the checks run before any timing.
    items typed;
    csv::parse_into(typed, text, ec);
    require(!ec && typed == data, "parse_into");
    auto doc = csv::parse_view(text, parsing);
    require(doc.has_value() && doc->rows().size() == rows, "parse_view");
    items projected;
    csv::adapters::project(*doc, projected, ec);
    require(!ec && projected == data, "project");
    std::string direct;
    {
        csv::string_sink sink(direct);
        csv::encoder e(sink, csv::encode_options{.dialect = csv::table_dialect});
        require(csv::adapters::write(e, data).has_value(), "write");
    }
    require(direct == text, "write equals serialize");
    auto const coded = webcpp::codecs::encode(csv::format(), data);
    require(coded && *coded == text, "codecs");
    if (check_only) {
        return;
    }

    auto const bytes = text.size();
    report(corpus, "parser_events", bytes, rows, measure([&] {
               csv::basic_parser<counter> p(parsing);
               code e;
               p.write_some(false, text, e);
               observe(p.handler().fields);
           }));
    report(corpus, "parser_events_4k", bytes, rows, measure([&] {
               csv::basic_parser<counter> p(parsing);
               code e;
               std::string_view rest = text;
               while (!rest.empty()) {
                   auto const n = std::min<std::size_t>(rest.size(), 4096);
                   p.write_some(true, rest.substr(0, n), e);
                   rest.remove_prefix(n);
               }
               p.write_some(false, std::string_view(), e);
               observe(p.handler().fields);
           }));
    report(corpus, "cursor_native", bytes, rows, measure([&] {
               code e;
               csv::cursor c(text, e, parsing);
               std::uint64_t n = 0;
               while (!c.done()) {
                   n += c.current().kind == csv::event_kind::field_end ? 1 : 0;
                   c.next(e);
               }
               observe(n);
           }));
    report(corpus, "cursor_wire_drive", bytes, rows, measure([&] {
               code e;
               csv::wire_cursor c(text, e, parsing);
               wire_counter v;
               wire::drive(c, v, e);
               observe(v.texts);
           }));
    report(corpus, "view_index", bytes, rows, measure([&] {
               auto d = csv::parse_view(text, parsing);
               observe(d->field_count());
           }));
    std::vector<csv::views::row_record> row_slots(rows + 1);
    std::vector<csv::views::field_record> field_slots((rows + 1) * 4);
    report(corpus, "view_fixed", bytes, rows, measure([&] {
               auto d = csv::parse_view(text, row_slots, field_slots, parsing);
               observe(d->field_count());
           }));
    report(corpus, "parse_into", bytes, rows, measure([&] {
               items out;
               code e;
               csv::parse_into(out, text, e);
               observe(out.size());
           }));
    report(corpus, "project", bytes, rows, measure([&] {
               items out;
               code e;
               csv::adapters::project(*doc, out, e);
               observe(out.size());
           }));
    report(
        corpus, "encoder_native", bytes, rows, measure([&] {
            std::string out;
            out.reserve(bytes);
            csv::string_sink sink(out);
            csv::encoder e(sink, csv::encode_options{.dialect = csv::table_dialect});
            std::array<char, 32> number{};
            static_cast<void>(e.begin_table());
            static_cast<void>(e.row({"name", "size", "ratio", "note"}));
            for (auto const& it : data) {
                static_cast<void>(e.begin_row());
                static_cast<void>(e.field(it.name));
                auto r = boost::charconv::to_chars(number.data(), number.data() + number.size(),
                                                   it.size);
                static_cast<void>(e.field(std::string_view(number.data(), r.ptr - number.data())));
                r = boost::charconv::to_chars(number.data(), number.data() + number.size(),
                                              it.ratio);
                static_cast<void>(e.field(std::string_view(number.data(), r.ptr - number.data())));
                static_cast<void>(e.field(it.note));
                static_cast<void>(e.end_row());
            }
            static_cast<void>(e.end_table());
            observe(out.size());
        }));
    report(corpus, "write_wire", bytes, rows, measure([&] {
               std::string out;
               out.reserve(bytes);
               csv::string_sink sink(out);
               csv::encoder e(sink, csv::encode_options{.dialect = csv::table_dialect});
               static_cast<void>(csv::adapters::write(e, data));
               observe(out.size());
           }));
    report(corpus, "serialize", bytes, rows, measure([&] {
               code e;
               observe(csv::serialize(data, e).size());
           }));
    report(corpus, "serializer_4k", bytes, rows, measure([&] {
               csv::serializer sr;
               sr.reset(&data);
               std::array<char, 4096> buffer{};
               code e;
               std::uint64_t n = 0;
               while (!sr.done()) {
                   n += sr.read(buffer.data(), buffer.size(), e).size();
               }
               observe(n);
           }));
    report(corpus, "codecs_encode", bytes, rows,
           measure([&] { observe(webcpp::codecs::encode(csv::format(), data)->size()); }));
    report(corpus, "round_trip", bytes, rows, measure([&] {
               code e;
               auto const t = csv::serialize(data, e);
               items out;
               csv::parse_into(out, t, e);
               observe(out.size());
           }));
}

}  // namespace

int main(int argc, char** argv) {
    bool const check_only = argc > 1 && std::strcmp(argv[1], "--check") == 0;
    auto const plain = make_items(20000, 0);
    auto const quoted = make_items(20000, 30);
    if (!check_only) {
        std::printf("corpus,operation,bytes,rows,ns,mb_per_s,ns_per_row\n");
    }
    run("plain", plain, check_only);
    run("quoted", quoted, check_only);
    return 0;
}
