// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The Boost backend's conformance test, over the corvus-dotnet corpus of V8's answers
// (third_party/libs/ecma262-regex-test-data), the study's fuzz and the spike's cases with V8's
// answers (fuzz/expected, which oracle/v8.mjs writes): whether lexical judges each pattern as V8
// does, how the emitter and Boost take the valid ones, whether each search answers as V8 does, and
// the feature table that follows from it.
//
// Each pattern is asked as JSON Schema asks it: in u mode, a record's flags i, m and s as a
// modifier group, `(?ims:pattern)`, which means the same, and only texts that are well-formed
// UTF-8. The records the corpus marks `v8_deviation` are left out, and so are the files JSON
// Schema cannot ask (captures.jsonl and exec/, which ask for positions; ill-formed-utf8.jsonl,
// lone-surrogates.jsonl and test262-lone-surrogates.jsonl, whose texts are not UTF-8).
//
// The table (the owner's rule, 2026-12-07): a pattern is wrong when any of its answers is wrong
// or ends at the step budget, and it counts against every feature it has. A feature is
// `verified` when at least 95% of the compiled patterns that have it are right, a provisional
// threshold; `wrong` below it; `refused` when every valid pattern that has it is refused;
// `not_measured` when fewer than 30 of them compile. The report adds, for each feature, the
// fail rate of the patterns with it and without it, which points at the likely culprit; it
// decides nothing.
//
// The test fails when lexical and V8 disagree on a pattern, when Boost refuses what the emitter
// wrote, or when the measured table or its report is not the committed one.
//
//   regex_corpus [--data <corpus>] [--conformance <test/regex_conformance>] [--examples <n>]
//                [--write-json <path>] [--write-header <path>]

#include <webcpp/json_schema/regex/boost_regex.hpp>

#include <webcpp/lexical/regex/features.hpp>
#include <webcpp/lexical/regex/walk.hpp>

#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory_resource>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;
namespace e = webcpp::lexical::ecma262;
using alloc = std::pmr::polymorphic_allocator<std::byte>;

namespace {

/** The share of a feature's compiled patterns that must be right for `verified`: provisional. */
constexpr double threshold = 0.95;
/** The fewest compiled patterns that measure a feature. */
constexpr std::size_t minimum_patterns = 30;

/** U+FFFD, which a lone surrogate of the corpus becomes when Boost.JSON reads it. */
constexpr std::string_view replacement = "\xEF\xBF\xBD";

/** `s` on one line, cut at `n` bytes. */
std::string shown(std::string_view s, std::size_t n = 70) {
    std::string out;
    for (const char c : s.substr(0, n)) {
        if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else {
            out += c;
        }
    }
    return s.size() > n ? out + "..." : out;
}

/** `x` with three decimals, as the report writes every share. */
std::string fixed3(double x) {
    std::array<char, 32> text{};
    const int n = std::snprintf(text.data(), text.size(), "%.3f", x);
    return {text.data(), static_cast<std::size_t>(n)};
}

std::string_view status_name(js::feature_status s) {
    switch (s) {
        case js::feature_status::not_measured: return "not_measured";
        case js::feature_status::verified: return "verified";
        case js::feature_status::wrong: return "wrong";
        case js::feature_status::refused: return "refused";
    }
    return "not_measured";
}

struct family_counts {
    std::size_t patterns = 0;
    std::size_t valid = 0;
    std::size_t invalid = 0;
    std::size_t accepted_invalid = 0;
    std::size_t refused_valid = 0;
    std::size_t beyond = 0;
    std::size_t compiled = 0;
    std::map<std::string, std::size_t> refusals;
    std::size_t tests = 0;
    std::size_t right = 0;
    std::size_t wrong = 0;
    std::size_t limit = 0;

    [[nodiscard]] std::size_t refused() const {
        std::size_t n = 0;
        for (const auto& [why, count] : refusals) {
            n += count;
        }
        return n;
    }

    void add(const family_counts& c) {
        patterns += c.patterns;
        valid += c.valid;
        invalid += c.invalid;
        accepted_invalid += c.accepted_invalid;
        refused_valid += c.refused_valid;
        beyond += c.beyond;
        compiled += c.compiled;
        for (const auto& [why, n] : c.refusals) {
            refusals[why] += n;
        }
        tests += c.tests;
        right += c.right;
        wrong += c.wrong;
        limit += c.limit;
    }
};

struct feature_counts {
    /** Valid patterns that have the feature. */
    std::size_t patterns = 0;
    std::size_t refused = 0;
    std::size_t compiled = 0;
    /** Compiled patterns with a wrong answer or a limit. */
    std::size_t failed = 0;
    std::size_t tests = 0;
    std::size_t wrong = 0;
    std::size_t limit = 0;

    [[nodiscard]] js::feature_status status() const noexcept {
        if (patterns == 0) {
            return js::feature_status::not_measured;
        }
        if (compiled == 0) {
            return js::feature_status::refused;
        }
        if (compiled < minimum_patterns) {
            return js::feature_status::not_measured;
        }
        return compliance() >= threshold ? js::feature_status::verified : js::feature_status::wrong;
    }

    [[nodiscard]] double compliance() const noexcept {
        return compiled == 0 ? 0.0
                             : 1.0 - (static_cast<double>(failed) / static_cast<double>(compiled));
    }
};

/** One record of the corpus, as JSON Schema asks it. */
struct record {
    std::string pattern;
    bool valid = false;
    std::vector<std::pair<std::string, bool>> tests;
};

/**
 The record of one line, or nothing when it is left out: a V8 deviation, or a pattern that holds
 a lone surrogate. A line with a lone surrogate somewhere is read again with each one as U+FFFD,
 and the texts that then hold U+FFFD are left out with it.
*/
std::optional<record> read_record(std::string_view line) {
    boost::system::error_code ec;
    boost::json::value v = boost::json::parse(line, ec);
    bool lone = false;
    if (ec) {
        boost::json::parse_options loose;
        loose.allow_invalid_utf16 = true;
        v = boost::json::parse(line, ec, {}, loose);
        if (ec) {
            return std::nullopt;
        }
        lone = true;
    }
    const boost::json::object& r = v.as_object();
    if (const auto* d = r.if_contains("v8_deviation");
        d != nullptr && d->is_bool() && d->as_bool()) {
        return std::nullopt;
    }
    record out;
    out.pattern = std::string(r.at("pattern").as_string());
    if (lone && out.pattern.find(replacement) != std::string::npos) {
        return std::nullopt;
    }
    if (const auto* flags = r.if_contains("flags");
        flags != nullptr && !flags->as_string().empty()) {
        out.pattern = "(?" + std::string(flags->as_string()) + ":" + out.pattern + ")";
    }
    const boost::json::object& valid = r.at("valid").as_object();
    out.valid = valid.at("unicode").as_bool();
    const auto* tests = r.if_contains("tests");
    if (tests == nullptr || !out.valid) {
        return out;
    }
    for (const boost::json::value& t : tests->as_array()) {
        const boost::json::object& test = t.as_object();
        const auto* answer = test.if_contains("unicode");
        const auto* deviation = test.if_contains("v8_deviation");
        if (answer == nullptr || (deviation != nullptr && deviation->as_bool())) {
            continue;
        }
        std::string text(test.at("text").as_string());
        if (lone && text.find(replacement) != std::string::npos) {
            continue;
        }
        out.tests.emplace_back(std::move(text), answer->as_bool());
    }
    return out;
}

class run {
public:
    explicit run(std::size_t examples) : examples_(examples) {}

    void pattern(const std::string& family, std::size_t line, const record& r) {
        family_counts& fam = families_[family];
        const std::string where = family + ":" + std::to_string(line);
        const std::string at = where + " /" + shown(r.pattern) + "/";
        ++fam.patterns;
        e::feature_report report;
        std::vector<e::group_facts> scratch(e::capturing_groups(r.pattern));
        const e::walk_result walked = e::walk(
            r.pattern, report, scratch, e::limits{.max_length = 1U << 20U, .max_nesting = 64});
        const e::features found = report.found;
        if (walked.verdict == e::verdict::too_long || walked.verdict == e::verdict::beyond_bounds) {
            ++fam.beyond;
            example("lexical: beyond bounds", at);
            return;
        }
        const bool valid = walked.verdict == e::verdict::valid;
        if (valid != r.valid) {
            ++(valid ? fam.accepted_invalid : fam.refused_valid);
            example(valid ? "lexical: accepts what V8 refuses" : "lexical: refuses what V8 accepts",
                    at);
            return;
        }
        ++(valid ? fam.valid : fam.invalid);
        if (!valid) {
            return;
        }
        each_feature(found, &feature_counts::patterns);
        std::pmr::monotonic_buffer_resource schema;
        auto compiled = js::boost_regex::compile(r.pattern, alloc(&schema), 0);
        if (!compiled) {
            const std::string why = compiled.error().message();
            ++fam.refusals[why];
            each_feature(found, &feature_counts::refused);
            example("refused: " + why, at);
            return;
        }
        ++fam.compiled;
        ++compiled_;
        each_feature(found, &feature_counts::compiled);
        const auto started = std::chrono::steady_clock::now();
        bool failed = false;
        for (const auto& [text, v8] : r.tests) {
            std::pmr::monotonic_buffer_resource validation;
            const js::match_result got =
                js::boost_regex::search(*compiled, text, alloc(&validation));
            ++fam.tests;
            each_feature(found, &feature_counts::tests);
            const std::string on = at + " on \"" + shown(text, 40) + "\"";
            if (got == js::match_result::limit) {
                ++fam.limit;
                each_feature(found, &feature_counts::limit);
                failed = true;
                example("search: limit", on);
            } else if ((got == js::match_result::found) == v8) {
                ++fam.right;
            } else {
                ++fam.wrong;
                each_feature(found, &feature_counts::wrong);
                failed = true;
                ++wrong_by_pattern_[where + " /" + shown(r.pattern, 90) + "/"];
                example("search: wrong", on + " V8=" + (v8 ? "match" : "no match"));
            }
        }
        if (failed) {
            ++failed_;
            each_feature(found, &feature_counts::failed);
        }
        const double ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
                .count();
        slowest_.emplace_back(ms, at);
    }

    /** The measured status of each feature. */
    [[nodiscard]] js::feature_table table() const {
        js::feature_table t;
        for (std::size_t n = 0; n < e::feature_count; ++n) {
            t.status.at(n) = features_.at(n).status();
        }
        return t;
    }

    /** The report of the table, as committed: deterministic, one feature a line. */
    [[nodiscard]] std::string json(const boost::json::object& manifest) const {
        family_counts total;
        for (const auto& [name, c] : families_) {
            total.add(c);
        }
        const auto text = [&](std::string_view key) {
            const auto* v = manifest.if_contains(key);
            return v != nullptr && v->is_string() ? std::string(v->as_string()) : std::string();
        };
        boost::json::object corpus;
        corpus["node"] = text("node");
        corpus["v8"] = text("v8");
        corpus["unicode"] = text("unicode");
        boost::json::object rule;
        rule["threshold"] = fixed3(threshold);
        rule["minimum_patterns"] = minimum_patterns;
        rule["attribution"] =
            "every feature of a pattern; a pattern fails on any wrong answer or limit";
        boost::json::object totals;
        totals["patterns"] = total.patterns;
        totals["valid"] = total.valid;
        totals["compiled"] = total.compiled;
        totals["failed"] = failed_;
        totals["tests"] = total.tests;
        totals["wrong"] = total.wrong;
        totals["limit"] = total.limit;
        // One member a line, and one feature a line, so that a change reads as a diff.
        std::string out = "{\n";
        const auto member = [&](std::string_view key, const boost::json::value& v) {
            out += "    " + boost::json::serialize(boost::json::value(key)) + ": " +
                   boost::json::serialize(v) + ",\n";
        };
        member("backend", "boost_regex");
        member("corpus", corpus);
        member("rule", rule);
        member("totals", totals);
        out += "    \"features\": [\n";
        for (std::size_t n = 0; n < e::feature_count; ++n) {
            const feature_counts& c = features_.at(n);
            boost::json::object f;
            f["feature"] = e::feature_name(static_cast<e::feature>(n));
            f["status"] = status_name(c.status());
            f["patterns"] = c.patterns;
            f["refused"] = c.refused;
            f["compiled"] = c.compiled;
            f["failed"] = c.failed;
            f["right_percent"] = fixed3(100.0 * c.compliance());
            f["fail_percent_with"] = fixed3(fail_with(c));
            f["fail_percent_without"] = fixed3(fail_without(c));
            out +=
                "        " + boost::json::serialize(f) + (n + 1 < e::feature_count ? ",\n" : "\n");
        }
        out += "    ]\n}\n";
        return out;
    }

    /** The generated header of the table. */
    [[nodiscard]] std::string header(const boost::json::object& manifest) const {
        const js::feature_table t = table();
        const auto* v8 = manifest.if_contains("v8");
        std::ostringstream out;
        out << "// Copyright (c) 2026 WebCpp.org\n"
               "//\n"
               "// Distributed under the Boost Software License, Version 1.0. (See\n"
               "// accompanying file LICENSE_1_0.txt or copy at\n"
               "// https://www.boost.org/LICENSE_1_0.txt)\n"
               "\n"
               "/**\n"
               " The Boost backend's feature table, which its conformance test measured over\n"
               " corvus-dotnet's corpus of V8's answers (V8 "
            << (v8 != nullptr && v8->is_string() ? std::string(v8->as_string()) : std::string())
            << "):\n"
               " a feature is verified when 95% of the compiled patterns that have it are\n"
               " right, a provisional threshold. test/regex_conformance/boost_regex.json\n"
               " holds the figures. Written by `regex_corpus --write-header`, whose rule\n"
               " this is: never edited by hand.\n"
               "*/\n"
               "#ifndef WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_REGEX_TABLE_HPP\n"
               "#define WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_REGEX_TABLE_HPP\n"
               "\n"
               "#include <webcpp/json_schema/config.hpp>\n"
               "\n"
               "#include <webcpp/json_schema/regex/regex_policy.hpp>\n"
               "\n"
               "#include <webcpp/lexical/regex/features.hpp>\n"
               "\n"
               "#include <cstddef>\n"
               "\n"
               "namespace webcpp::json_schema::detail::regex {\n"
               "\n"
               "/** The Boost backend's table: each feature's measured status. */\n"
               "inline constexpr feature_table boost_regex_table = [] {\n"
               "    feature_table t;\n"
               "    using f = lexical::ecma262::feature;\n"
               "    using enum feature_status;\n";
        for (std::size_t n = 0; n < e::feature_count; ++n) {
            const js::feature_status s = t.status.at(n);
            if (s == js::feature_status::not_measured) {
                continue;
            }
            out << "    t.status[static_cast<std::size_t>(f::"
                << e::feature_name(static_cast<e::feature>(n)) << ")] = " << status_name(s)
                << ";\n";
        }
        out << "    return t;\n"
               "}();\n"
               "\n"
               "}  // namespace webcpp::json_schema::detail::regex\n"
               "\n"
               "#endif  // WEBCPP_JSON_SCHEMA_DETAIL_REGEX_BOOST_REGEX_TABLE_HPP\n";
        return out.str();
    }

    /** The report on the standard output; whether lexical and Boost passed. */
    bool report() {
        std::printf("%-17s %8s %8s %8s %6s %6s %6s | %8s %8s | %9s %9s %7s %7s\n", "family",
                    "patterns", "valid", "invalid", "acc-iv", "ref-v", "beyond", "compiled",
                    "refused", "tests", "right", "wrong", "limit");
        family_counts total;
        for (const auto& [name, c] : families_) {
            row(name, c);
            total.add(c);
        }
        row("TOTAL", total);
        std::printf("\nrefusals of valid patterns:\n");
        for (const auto& [why, n] : total.refusals) {
            std::printf("  %7zu  %s\n", n, why.c_str());
        }
        print_features();
        print_slowest();
        print_worst();
        for (const auto& [kind, list] : examples_of_) {
            std::printf("\n%s:\n", kind.c_str());
            for (const auto& s : list) {
                std::printf("  %s\n", s.c_str());
            }
        }
        const std::string boost_refused =
            make_error_code(js::detail::regex::boost_refusal::boost_refused).message();
        const std::size_t written =
            total.refusals.contains(boost_refused) ? total.refusals.at(boost_refused) : 0;
        std::printf("\nlexical and V8 disagree on %zu patterns; Boost refuses %zu written\n",
                    total.accepted_invalid + total.refused_valid, written);
        return total.accepted_invalid == 0 && total.refused_valid == 0 && written == 0;
    }

private:
    void each_feature(e::features found, std::size_t feature_counts::* member) {
        for (std::size_t n = 0; n < e::feature_count; ++n) {
            if (found.has(static_cast<e::feature>(n))) {
                ++(features_.at(n).*member);
            }
        }
    }

    void example(const std::string& kind, const std::string& text) {
        auto& list = examples_of_[kind];
        if (list.size() < examples_) {
            list.push_back(text);
        }
    }

    [[nodiscard]] static double fail_with(const feature_counts& c) noexcept {
        return c.compiled == 0
                   ? 0.0
                   : 100.0 * static_cast<double>(c.failed) / static_cast<double>(c.compiled);
    }

    [[nodiscard]] double fail_without(const feature_counts& c) const noexcept {
        const std::size_t others = compiled_ - c.compiled;
        return others == 0
                   ? 0.0
                   : 100.0 * static_cast<double>(failed_ - c.failed) / static_cast<double>(others);
    }

    static void row(const std::string& name, const family_counts& c) {
        std::printf("%-17s %8zu %8zu %8zu %6zu %6zu %6zu | %8zu %8zu | %9zu %9zu %7zu %7zu\n",
                    name.c_str(), c.patterns, c.valid, c.invalid, c.accepted_invalid,
                    c.refused_valid, c.beyond, c.compiled, c.refused(), c.tests, c.right, c.wrong,
                    c.limit);
    }

    void print_features() const {
        std::printf(
            "\nper feature (a pattern fails on any wrong answer or limit; threshold "
            "%.0f%%, at least %zu compiled patterns):\n",
            100.0 * threshold, minimum_patterns);
        std::printf("%-32s %-12s %8s %8s %8s %7s %8s | %8s %8s\n", "feature", "status", "patterns",
                    "refused", "compiled", "failed", "right%", "fail%+", "fail%-");
        for (std::size_t n = 0; n < e::feature_count; ++n) {
            const feature_counts& c = features_.at(n);
            std::printf("%-32s %-12s %8zu %8zu %8zu %7zu %8.3f | %8.3f %8.3f\n",
                        std::string(e::feature_name(static_cast<e::feature>(n))).c_str(),
                        std::string(status_name(c.status())).c_str(), c.patterns, c.refused,
                        c.compiled, c.failed, 100.0 * c.compliance(), fail_with(c),
                        fail_without(c));
        }
    }

    void print_slowest() {
        std::ranges::sort(slowest_, std::greater<>());
        std::printf("\nslowest patterns (all their texts):\n");
        for (std::size_t n = 0; n < std::min<std::size_t>(8, slowest_.size()); ++n) {
            std::printf("  %9.1f ms  %s\n", slowest_[n].first, slowest_[n].second.c_str());
        }
    }

    void print_worst() const {
        std::vector<std::pair<std::size_t, std::string>> worst;
        worst.reserve(wrong_by_pattern_.size());
        for (const auto& [p, n] : wrong_by_pattern_) {
            worst.emplace_back(n, p);
        }
        std::ranges::sort(worst, std::greater<>());
        std::printf("\npatterns with wrong answers: %zu; the most:\n", worst.size());
        for (std::size_t n = 0; n < std::min<std::size_t>(40, worst.size()); ++n) {
            std::printf("  %6zu  %s\n", worst[n].first, worst[n].second.c_str());
        }
    }

    std::size_t examples_;
    std::map<std::string, family_counts> families_;
    std::array<feature_counts, e::feature_count> features_{};
    std::size_t compiled_ = 0;
    std::size_t failed_ = 0;
    std::map<std::string, std::vector<std::string>> examples_of_;
    std::map<std::string, std::size_t> wrong_by_pattern_;
    std::vector<std::pair<double, std::string>> slowest_;
};

std::optional<std::string> slurp(const std::string& path) {
    const std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream all;
    all << in.rdbuf();
    return all.str();
}

bool write(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
    return static_cast<bool>(out);
}

struct arguments {
    std::string data;
    /** test/regex_conformance: the fuzz's answers, and the committed report. */
    std::string conformance;
    std::size_t examples = 6;
    std::string write_json;
    std::string write_header;
};

std::optional<arguments> parse_arguments(const std::vector<std::string_view>& args) {
    arguments a;
#ifdef WEBCPP_TEST_ECMA262_REGEX_TEST_DATA
    a.data = WEBCPP_TEST_ECMA262_REGEX_TEST_DATA;
#endif
#ifdef WEBCPP_TEST_JSON_SCHEMA_REGEX_CONFORMANCE
    a.conformance = WEBCPP_TEST_JSON_SCHEMA_REGEX_CONFORMANCE;
#endif
    for (std::size_t i = 1; i < args.size(); i += 2) {
        if (i + 1 == args.size()) {
            return std::nullopt;
        }
        const std::string value(args[i + 1]);
        if (args[i] == "--data") {
            a.data = value;
        } else if (args[i] == "--conformance") {
            a.conformance = value;
        } else if (args[i] == "--examples") {
            a.examples = std::stoul(value);
        } else if (args[i] == "--write-json") {
            a.write_json = value;
        } else if (args[i] == "--write-header") {
            a.write_header = value;
        } else {
            return std::nullopt;
        }
    }
    if (a.data.empty()) {
        return std::nullopt;
    }
    return a;
}

/** The families JSON Schema can ask, in the manifest's order. */
std::vector<std::string> families_of(const boost::json::object& manifest) {
    const std::set<std::string_view> skipped{
        "captures.jsonl",
        "ill-formed-utf8.jsonl",
        "lone-surrogates.jsonl",
        "test262-lone-surrogates.jsonl",
    };
    std::vector<std::string> out;
    for (const boost::json::value& f : manifest.at("files").as_array()) {
        const boost::json::object& entry = f.as_object();
        const std::string file(entry.at("file").as_string());
        if (file.find('/') == std::string::npos && !skipped.contains(file)) {
            out.push_back(file);
        }
    }
    return out;
}

/** The files to read: the corpus's families, then the fuzz and the spike's cases. */
std::vector<std::pair<std::string, std::string>> sources_of(const arguments& a,
                                                            const boost::json::object& manifest) {
    std::vector<std::pair<std::string, std::string>> sources;
    for (const std::string& file : families_of(manifest)) {
        sources.emplace_back(file.substr(0, file.size() - 6), a.data + "/data/" + file);
    }
    if (!a.conformance.empty()) {
        for (const char* name : {"fuzz", "spike"}) {
            sources.emplace_back(name, a.conformance + "/fuzz/expected/" + name + ".jsonl");
        }
    }
    return sources;
}

/** Every record of every source through `r`; false when a file cannot be read. */
bool read_sources(const std::vector<std::pair<std::string, std::string>>& sources, run& r) {
    for (const auto& [family, path] : sources) {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            std::cerr << "regex_corpus: cannot read " << path << '\n';
            return false;
        }
        std::string line;
        for (std::size_t n = 1; std::getline(in, line); ++n) {
            if (line.empty()) {
                continue;
            }
            if (const auto rec = read_record(line)) {
                r.pattern(family, n, *rec);
            }
        }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const auto a = parse_arguments(std::vector<std::string_view>(argv, argv + argc));
    if (!a) {
        std::cerr << "usage: regex_corpus [--data <corpus>] [--conformance <dir>] "
                     "[--examples <n>] [--write-json <path>] [--write-header <path>]\n";
        return 2;
    }
    const auto manifest_text = slurp(a->data + "/data/manifest.json");
    if (!manifest_text) {
        std::cerr << "regex_corpus: cannot read " << a->data << "/data/manifest.json\n";
        return 2;
    }
    const boost::json::object manifest = boost::json::parse(*manifest_text).as_object();
    run r(a->examples);
    if (!read_sources(sources_of(*a, manifest), r)) {
        return 2;
    }
    bool passed = r.report();
    const std::string json = r.json(manifest);
    const std::string header = r.header(manifest);
    if (!a->write_json.empty() && !write(a->write_json, json)) {
        std::cerr << "regex_corpus: cannot write " << a->write_json << '\n';
        return 2;
    }
    if (!a->write_header.empty() && !write(a->write_header, header)) {
        std::cerr << "regex_corpus: cannot write " << a->write_header << '\n';
        return 2;
    }
    // The committed table: the backend's, and its report.
    const js::feature_table measured = r.table();
    for (std::size_t n = 0; n < e::feature_count; ++n) {
        const auto f = static_cast<e::feature>(n);
        if (measured.of(f) != js::boost_regex::features.of(f)) {
            std::printf("table: %s is %s, the committed table says %s\n",
                        std::string(e::feature_name(f)).c_str(),
                        std::string(status_name(measured.of(f))).c_str(),
                        std::string(status_name(js::boost_regex::features.of(f))).c_str());
            passed = false;
        }
    }
    if (!a->conformance.empty()) {
        const auto committed = slurp(a->conformance + "/boost_regex.json");
        if (!committed || *committed != json) {
            std::printf(
                "table: regex_conformance/boost_regex.json is not the measured report; "
                "write it again with --write-json\n");
            passed = false;
        }
    }
    std::printf("%s\n", passed ? "passed" : "FAILED");
    return passed ? 0 : 1;
}
