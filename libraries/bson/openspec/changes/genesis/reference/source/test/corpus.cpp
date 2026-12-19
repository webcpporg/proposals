// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// An optional external oracle: the MongoDB BSON corpus, read at run time with
// Boost.JSON (a test-only dependency). The corpus is licensed CC BY-NC-SA 3.0
// US, so no part of it is copied into this tree: the test reads the directory
// named by its first argument or by the environment variable
// WEBCPP_BSON_CORPUS, and reports itself skipped when neither is set.
//
// Source: https://github.com/mongodb/specifications, directory
// source/bson-corpus/tests, commit 49d9ac24315a5d4b3d0ab367bdc42b4374dd5e6d.
// Adaptation: none of the files is modified; decimal128-6.json and
// decimal128-7.json hold only decimal text parse errors and are not read.
//
// Checks: every canonical encoding is accepted by the parser, the cursor and
// the views with one trace and re-encoded bit for bit; every decode error is
// rejected identically by the three readers. Of the four degenerate
// encodings, three are arrays with keys other than "0", "1", ...: the strict
// default refuses them with invalid_array_key, the lenient array-key policy
// reads them, and the encoder writes them back canonically. The fourth is a
// regex whose options are unsorted: the default policy preserves options as
// read, the sorted policy refuses them with unsorted_regex_options, and the
// library has no canonicalising path (its encoder refuses unsorted options);
// the canonical form is produced by the test's re-encoder, which sorts and
// de-duplicates the options as a set before writing.

#include "build.hpp"
#include "support.hpp"

#include <webcpp/bson.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <map>
#include <print>
#include <sstream>
#include <string>
#include <string_view>

namespace {

namespace bson = webcpp::bson;
namespace json = boost::json;
using namespace webcpp::test;

constexpr auto files = std::to_array<std::string_view>({
    "array.json",        "binary.json",       "boolean.json",      "code.json",
    "code_w_scope.json", "datetime.json",     "dbpointer.json",    "dbref.json",
    "decimal128-1.json", "decimal128-2.json", "decimal128-3.json", "decimal128-4.json",
    "decimal128-5.json", "document.json",     "double.json",       "int32.json",
    "int64.json",        "maxkey.json",       "minkey.json",       "multi-type-deprecated.json",
    "multi-type.json",   "null.json",         "oid.json",          "regex.json",
    "string.json",       "symbol.json",       "timestamp.json",    "top.json",
    "undefined.json",
});

struct tally {
    std::size_t valid{};
    std::size_t degenerate{};
    std::size_t converted{};
    std::size_t decode_errors{};
    std::size_t strict_refusals{};
    std::size_t unsorted_options{};
    std::map<std::string, std::size_t> codes;
};

std::string read_file(std::string const& path) {
    std::ifstream const in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::string text_of(json::object const& o, std::string_view key) {
    auto const* v = o.if_contains(key);
    if (v == nullptr) {
        return {};
    }
    auto const* s = v->if_string();
    return (s != nullptr) ? std::string(*s) : std::string{};
}

bool same(outcome const& a, outcome const& b) {
    return a.ok == b.ok && a.code == b.code && a.offset == b.offset && a.trace == b.trace;
}

void accepted(std::string const& where, bytes const& input, bson::parse_options const& o) {
    auto const p = via_parser(input, o);
    auto const c = via_cursor(input, o);
    auto const v = via_view(input, o);
    if (!BOOST_TEST(p.ok && c.ok && v.ok) || !BOOST_TEST(same(p, c) && same(c, v))) {
        std::println("  {}: parser {}@{}, cursor {}@{}, view {}@{}", where, p.code.message(),
                     p.offset, c.code.message(), c.offset, v.code.message(), v.offset);
    }
}

void valid_case(std::string const& where, json::object const& c, tally& t) {
    ++t.valid;
    auto const canonical = hex(text_of(c, "canonical_bson"));
    accepted(where, canonical, {});
    error_code ec;
    auto const again = reencode(canonical, ec);
    if (!BOOST_TEST(!ec) || !BOOST_TEST_EQ(to_hex(again), to_hex(canonical))) {
        std::println("  {}: round trip {}", where, ec.message());
    }
    if (auto const d = text_of(c, "degenerate_bson"); !d.empty()) {
        ++t.degenerate;
        auto const degenerate = hex(d);
        bson::parse_options lenient;
        lenient.array_keys = bson::array_key_policy::accept;
        accepted(where + " degenerate", degenerate, lenient);
        auto const canonical_again = reencode(degenerate, ec, lenient);
        if (!BOOST_TEST(!ec) || !BOOST_TEST_EQ(to_hex(canonical_again), to_hex(canonical))) {
            std::println("  {}: degenerate round trip {}", where, ec.message());
        }
        auto const strict = via_cursor(degenerate);
        if (!strict.ok) {
            BOOST_TEST(strict.code == bson::errc::invalid_array_key);
            ++t.strict_refusals;
        } else {
            // Accepted by default: only the regex options differ from the
            // canonical form, and the sorted policy says so.
            bson::parse_options sorted;
            sorted.regex_options = bson::regex_option_policy::sorted;
            auto const refused = via_cursor(degenerate, sorted);
            BOOST_TEST(!refused.ok);
            BOOST_TEST(refused.code == bson::errc::unsorted_regex_options);
            ++t.unsorted_options;
        }
    }
    if (auto const v = text_of(c, "converted_bson"); !v.empty()) {
        ++t.converted;
        accepted(where + " converted", hex(v), {});
    }
}

void error_case(std::string const& where, json::object const& c, tally& t) {
    ++t.decode_errors;
    auto const input = hex(text_of(c, "bson"));
    auto const p = via_parser(input);
    auto const k = via_cursor(input);
    auto const v = via_view(input);
    if (!BOOST_TEST(!p.ok && !k.ok && !v.ok) || !BOOST_TEST(p.code == k.code && k.code == v.code) ||
        !BOOST_TEST(p.offset == k.offset && k.offset == v.offset)) {
        std::println("  {}: parser {}@{}, cursor {}@{}, view {}@{}", where, p.code.message(),
                     p.offset, k.code.message(), k.offset, v.code.message(), v.offset);
    }
    ++t.codes[k.code.message()];
}

void run_file(std::string const& directory, std::string_view name, tally& t) {
    auto const path = directory + "/" + std::string(name);
    auto const text = read_file(path);
    error_code ec;
    auto const doc = json::parse(text, ec);
    if (!BOOST_TEST(!ec) || !BOOST_TEST(doc.is_object())) {
        std::println("cannot read {}", path);
        return;
    }
    auto const& top = doc.get_object();
    auto const each = [&](std::string_view key, auto&& f) {
        auto const* list = top.if_contains(key);
        if (!list || !list->is_array()) {
            return;
        }
        for (auto const& item : list->get_array()) {
            if (!item.is_object()) {
                continue;
            }
            auto const& c = item.get_object();
            f(std::string(name) + ": " + text_of(c, "description"), c);
        }
    };
    each("valid", [&](std::string const& w, json::object const& c) { valid_case(w, c, t); });
    each("decodeErrors", [&](std::string const& w, json::object const& c) { error_case(w, c, t); });
}

}  // namespace

int main(int argc, char* const* argv) {
    char const* directory = argc > 1 ? argv[1] : std::getenv("WEBCPP_BSON_CORPUS");
    if ((directory == nullptr) || ((*directory) == 0)) {
        std::println(
            "corpus: skipped (pass the bson-corpus/tests directory as the first argument or set "
            "WEBCPP_BSON_CORPUS)");
        return 0;
    }
    tally t;
    for (auto const name : files) {
        run_file(directory, name, t);
    }
    // The inventory of the corpus at 49d9ac2 without decimal128-6 and -7.
    BOOST_TEST_EQ(t.valid, 731u);
    BOOST_TEST_EQ(t.decode_errors, 75u);
    BOOST_TEST_EQ(t.degenerate, 4u);
    BOOST_TEST_EQ(t.converted, 11u);
    BOOST_TEST_EQ(t.strict_refusals, 3u);
    BOOST_TEST_EQ(t.unsorted_options, 1u);
    std::println(
        "corpus: {} valid, {} degenerate ({} array keys, {} unsorted regex options), {} converted, "
        "{} decode errors",
        t.valid, t.degenerate, t.strict_refusals, t.unsorted_options, t.converted, t.decode_errors);
    for (auto const& [code, n] : t.codes) {
        std::println("  {:32} {}", code, n);
    }
    return boost::report_errors();
}
