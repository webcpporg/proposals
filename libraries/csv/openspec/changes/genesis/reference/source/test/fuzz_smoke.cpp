// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Deterministic fuzz smoke: the fuzz entry point over seeds, every prefix of
// each seed and every single-byte replacement, under several dialect
// selectors; then an encoder-misuse smoke of random call sequences from a
// splitmix64 generator (seed 0x656E636F646572, "encoder") whose invariants
// are checked: a failure is sticky until reset, nothing is accepted after
// it, the byte count matches the sink, and every completed table reads back
// to exactly the fields written.

#include "harness.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const*, std::size_t);

namespace csv = webcpp::csv;
using boost::system::error_code;
using test::table;

namespace {

void entry_point() {
    std::string const seeds[] = {
        "a,\"b,b\",\"c\"\"d\"\r\n",
        "name,length\r\ndemo,42\r\n",
        "\"aaa\",\"b\r\nbb\",\"ccc\"\r\nzzz,yyy,xxx",
        "\xEF\xBB\xBF"
        "a,\xE2\x82\xAC\r\n\r\n",
        "h,h\r\n1,\"\"\r\n,\n",
        "a\tb;c\x01,\"\"\"\"",
    };
    std::uint8_t const selectors[][2] = {
        {0x00, 0x00}, {0xFF, 0xFF}, {0x13, 0x24}, {0xA6, 0x49}, {0x59, 0x92}};
    std::size_t runs = 0;
    for (auto const& seed : seeds) {
        for (auto const& sel : selectors) {
            std::string wire;
            wire.push_back(static_cast<char>(sel[0]));
            wire.push_back(static_cast<char>(sel[1]));
            wire += seed;
            auto feed = [&](std::size_t n) {
                LLVMFuzzerTestOneInput(reinterpret_cast<std::uint8_t const*>(wire.data()), n);
                ++runs;
            };
            for (std::size_t n = 0; n <= wire.size(); ++n)
                feed(n);
            for (std::size_t i = 2; i < wire.size(); ++i) {
                auto const old = wire[i];
                for (int value = 0; value != 256; ++value) {
                    wire[i] = static_cast<char>(value);
                    feed(wire.size());
                }
                wire[i] = old;
            }
        }
    }
    BOOST_TEST(runs > 30000u);
}

struct generator {
    std::uint64_t state;

    std::uint64_t next() {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    std::size_t below(std::size_t n) { return static_cast<std::size_t>(next() % n); }
};

void encoder_misuse() {
    generator g{0x656E636F646572ull};
    std::string const values[] = {"",      "a",    "b,c",         "\"", "x\r\ny",
                                  " pad ", "\xC3", "\xA9",        "\t", "\xE2\x82\xAC",
                                  "\x01",  "=1",   "\xEF\xBB\xBF"};
    std::size_t completed = 0, failed = 0;
    for (int round = 0; round < 4000; ++round) {
        csv::encode_options o;
        o.dialect.header = g.below(2) ? csv::header_row::present : csv::header_row::absent;
        o.dialect.ragged = g.below(2) ? csv::ragged_rows::allow : csv::ragged_rows::reject;
        o.dialect.terminal = g.below(2) ? csv::terminal_empty::reject : csv::terminal_empty::field;
        o.dialect.empty =
            g.below(4) == 0 ? csv::empty_input::one_empty_field : csv::empty_input::no_records;
        o.dialect.text = static_cast<csv::text_validation>(g.below(3));
        o.quoting = g.below(4) == 0 ? csv::quoting::all : csv::quoting::minimal;
        if (g.below(4) == 0)
            o.limits.max_record_bytes = 4 + g.below(12);
        std::string out;
        csv::string_sink sink(out);
        csv::encoder e(sink, o);
        table model;
        std::vector<std::string> row;
        std::string piece;
        bool pieces = false;
        error_code first;
        // Mostly legal calls, with a misuse about once in twelve steps.
        enum class phase { idle, table, row, part, done } at = phase::idle;
        for (int step = 0; step < 40 && at != phase::done; ++step) {
            int op = static_cast<int>(g.below(7));
            if (g.below(12) != 0) {
                switch (at) {
                    case phase::idle: op = 0; break;
                    case phase::table: op = model.size() < 4 && g.below(4) ? 1 : 6; break;
                    case phase::row:
                        op = row.empty() || g.below(3) ? 2 + static_cast<int>(g.below(3)) : 5;
                        break;
                    case phase::part: op = 2 + 2 * static_cast<int>(g.below(2)); break;
                    case phase::done: break;
                }
            }
            boost::system::result<void> r;
            switch (op) {
                case 0:
                    r = e.begin_table();
                    if (r)
                        at = phase::table;
                    break;
                case 1:
                    r = e.begin_row();
                    if (r) {
                        row.clear();
                        at = phase::row;
                    }
                    break;
                case 2:
                case 3: {
                    auto const& v = values[g.below(std::size(values))];
                    r = e.field(v);
                    if (r) {
                        row.push_back(pieces ? piece + v : v);
                        piece.clear();
                        pieces = false;
                        at = phase::row;
                    }
                    break;
                }
                case 4: {
                    auto const& v = values[g.below(std::size(values))];
                    r = e.field_part(v);
                    if (r) {
                        piece += v;
                        pieces = true;
                        at = phase::part;
                    }
                    break;
                }
                case 5:
                    r = e.end_row();
                    if (r) {
                        model.push_back(row);
                        at = phase::table;
                    }
                    break;
                default:
                    r = e.end_table();
                    if (r)
                        at = phase::done;
                    break;
            }
            if (first) {
                // Sticky: every call after the first failure reports it.
                BOOST_TEST(!r);
                if (!r)
                    BOOST_TEST_EQ(r.error(), first);
            } else if (!r) {
                first = r.error();
            }
            BOOST_TEST_EQ(e.bytes_written(), out.size());
        }
        if (first) {
            ++failed;
            BOOST_TEST_EQ(e.error(), first);
            e.reset();
            BOOST_TEST(!e.error());
            BOOST_TEST(!e.done());
            continue;
        }
        if (!e.done())
            continue;
        ++completed;
        csv::parse_options read;
        read.dialect = o.dialect;
        read.limits = o.limits;
        auto const back = test::read_all(out, read);
        BOOST_TEST(!back.ec);
        BOOST_TEST(test::values(back) == model);
    }
    BOOST_TEST(completed > 50u);
    BOOST_TEST(failed > 500u);
}

}  // namespace

int main() {
    entry_point();
    encoder_misuse();
    return boost::report_errors();
}
