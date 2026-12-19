// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Differential and property tests from a deterministic generator.
// Seed: 0x6373762D77697265 ("csv-wire"), splitmix64.
// 1. Random tables under random dialects: encode, then every reader returns
//    the same table, also under random chunking.
// 2. Random byte strings from a CSV-heavy alphabet under random dialects:
//    the push parser (whole, byte by byte, random splits), the cursor and
//    the views agree on acceptance, values, raw slices and failure positions.

#include "harness.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace csv = webcpp::csv;
using boost::system::error_code;
using test::table;

namespace {

constexpr std::uint64_t seed = 0x6373762D77697265ull;

struct generator {
    std::uint64_t state;

    std::uint64_t next() {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    std::size_t below(std::size_t n) { return static_cast<std::size_t>(next() % n); }

    bool coin() { return (next() & 1) != 0; }
};

csv::encode_options random_writer(generator& g) {
    csv::encode_options o;
    static constexpr char delimiters[] = {',', ';', '\t', '|'};
    static constexpr char quotes[] = {'"', '\''};
    o.dialect.delimiter = delimiters[g.below(4)];
    o.dialect.quote = quotes[g.below(2)];
    if (g.coin()) {
        o.dialect.breaks = csv::line_breaks::crlf_or_lf;
        o.terminator = g.coin() ? csv::line_break::lf : csv::line_break::crlf;
    }
    o.dialect.last = g.coin() ? csv::final_break::required : csv::final_break::optional;
    o.dialect.blanks = g.coin() ? csv::blank_lines::skip : csv::blank_lines::record;
    o.dialect.terminal = g.coin() ? csv::terminal_empty::reject : csv::terminal_empty::field;
    o.dialect.bom = static_cast<csv::bom_policy>(g.below(3));
    o.dialect.header = g.coin() ? csv::header_row::present : csv::header_row::absent;
    o.dialect.text = g.coin() ? csv::text_validation::utf8_controls : csv::text_validation::utf8;
    o.quoting = g.below(4) == 0 ? csv::quoting::all : csv::quoting::minimal;
    o.quote_padded = g.coin();
    return o;
}

std::string random_value(generator& g, csv::encode_options const& o) {
    std::string const tokens[] = {"a",
                                  "b",
                                  " ",
                                  std::string(1, o.dialect.delimiter),
                                  std::string(1, o.dialect.quote),
                                  "\r",
                                  "\n",
                                  "\r\n",
                                  "\xC3\xA9",
                                  "\xE2\x82\xAC",
                                  "\xF0\x9F\x98\x80",
                                  "\xEF\xBB\xBF",
                                  "=",
                                  "-",
                                  "7",
                                  "\"",
                                  "'",
                                  ",",
                                  "\t"};
    std::size_t const usable = o.dialect.text == csv::text_validation::utf8_controls
                                   ? std::size(tokens)
                                   : std::size(tokens) - 1;
    std::string v;
    auto const n = g.below(6);
    for (std::size_t i = 0; i < n; ++i) {
        auto const& t = tokens[g.below(usable)];
        if (t == "\t" && o.dialect.delimiter != '\t' &&
            o.dialect.text != csv::text_validation::utf8_controls)
            continue;
        v += t;
    }
    if (o.dialect.text == csv::text_validation::utf8 && v.find('\t') != std::string::npos &&
        o.dialect.delimiter != '\t')
        v.clear();
    return v;
}

void encoded_tables_read_back() {
    generator g{seed};
    std::size_t checked = 0;
    for (int round = 0; round < 600; ++round) {
        auto const o = random_writer(g);
        auto const columns = 1 + g.below(4);
        auto rows = g.below(6);
        bool const header = o.dialect.header == csv::header_row::present;
        if (header && rows == 0)
            rows = 1;
        table t;
        for (std::size_t r = 0; r < rows; ++r) {
            t.emplace_back();
            for (std::size_t c = 0; c < columns; ++c) {
                auto v = random_value(g, o);
                if (header && r == 0)
                    v = std::to_string(c) + v;  // unique names
                t.back().push_back(v);
            }
        }
        error_code ec;
        auto const out = test::encode(t, o, ec);
        BOOST_TEST(!ec);
        if (ec)
            continue;
        csv::parse_options const read{o.dialect, o.limits};
        auto const back = test::read_all(out, read);
        BOOST_TEST(!back.ec);
        if (test::values(back) != t) {
            BOOST_ERROR("round trip differs");
            continue;
        }
        std::vector<std::size_t> splits;
        for (auto n = g.below(4); n > 0; --n)
            splits.push_back(1 + g.below(out.size() + 1));
        std::sort(splits.begin(), splits.end());
        BOOST_TEST_EQ(test::parse_chunks(out, splits, read, g.coin()), back);
        ++checked;
    }
    BOOST_TEST_EQ(checked, 600u);
}

csv::parse_options random_reader(generator& g) {
    csv::parse_options o;
    o.dialect.breaks = g.coin() ? csv::line_breaks::crlf_or_lf : csv::line_breaks::crlf;
    o.dialect.last = g.below(4) == 0 ? csv::final_break::required : csv::final_break::optional;
    o.dialect.header = g.coin() ? csv::header_row::present : csv::header_row::absent;
    o.dialect.bom = static_cast<csv::bom_policy>(g.below(3));
    o.dialect.blanks = g.coin() ? csv::blank_lines::skip : csv::blank_lines::record;
    o.dialect.empty = g.coin() ? csv::empty_input::one_empty_field : csv::empty_input::no_records;
    o.dialect.terminal = g.coin() ? csv::terminal_empty::reject : csv::terminal_empty::field;
    o.dialect.ragged = g.coin() ? csv::ragged_rows::allow : csv::ragged_rows::reject;
    o.dialect.duplicates =
        g.coin() ? csv::duplicate_headers::allow : csv::duplicate_headers::reject;
    o.dialect.text = static_cast<csv::text_validation>(g.below(3));
    if (g.below(3) == 0) {
        o.limits.max_field_bytes = g.below(6);
        o.limits.max_record_bytes = g.below(12);
        o.limits.max_fields = g.below(4);
        o.limits.max_records = g.below(5);
        o.limits.max_input_bytes = g.below(24);
        o.limits.max_header_bytes = g.below(8);
    }
    return o;
}

void readers_agree() {
    generator g{seed ^ 1};
    std::string const alphabet[] = {"a",
                                    ",",
                                    "\"",
                                    "\r",
                                    "\n",
                                    "\r\n",
                                    " ",
                                    "\t",
                                    "\xC3",
                                    "\xA9",
                                    "\xEF\xBB\xBF",
                                    "\xEF",
                                    std::string(1, '\0'),
                                    "\"\"",
                                    "b"};
    std::size_t accepted = 0;
    for (int round = 0; round < 3000; ++round) {
        auto const o = random_reader(g);
        std::string in;
        for (auto n = g.below(16); n > 0; --n)
            in += alphabet[g.below(std::size(alphabet))];
        auto const all = test::read_all(in, o);
        accepted += all.ec ? 0 : 1;
        for (int k = 0; k < 3; ++k) {
            std::vector<std::size_t> splits{1 + g.below(in.size() + 1), 1 + g.below(in.size() + 1)};
            std::sort(splits.begin(), splits.end());
            BOOST_TEST_EQ(test::parse_chunks(in, splits, o, k == 1), all);
        }
    }
    // The alphabet produces both outcomes in quantity.
    BOOST_TEST(accepted > 300u);
    BOOST_TEST(accepted < 2700u);
}

}  // namespace

int main() {
    encoded_tables_read_back();
    readers_agree();
    return boost::report_errors();
}
