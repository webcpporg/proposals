// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The regex-dependent tests of the JSON-Schema-Test-Suite against the Boost backend, as
// suite_queries.py writes them: each query answered, a search by the backend and a compile
// (`format: "regex"`) by lexical's walk, which judges validity before any backend; a test passes
// when its answers are among those that give the suite's verdict, is an error when one of its
// patterns is refused or a search ends at the step budget, and fails otherwise. Reported per
// draft, required and required plus optional, as fail % = (failed + errors) / (total - skipped).
//
// The gate (spec: "The conformance test of a regex backend"): any backend fails over 10% of
// refusals; the default backend passes at 100% but the committed list of refused patterns,
// boost_regex_refusals.txt, one JSON string a line, which must be exactly the measured one.

#include <webcpp/json_schema/regex/boost_regex.hpp>

#include <webcpp/lexical/regex/walk.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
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

constexpr std::string_view directory = WEBCPP_TEST_JSON_SCHEMA_REGEX_CONFORMANCE;

std::optional<std::string> slurp(std::string_view file) {
    const std::string path = std::string(directory) + "/" + std::string(file);
    const std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream all;
    all << in.rdbuf();
    return all.str();
}

/** A query's answer, or why there is none. */
struct answer {
    bool value = false;
    /** Empty for an answer; else the refusal, or "limit". */
    std::string error;
    /** The pattern refused, for the list. */
    std::string refused;
};

answer search(const std::string& pattern, const std::string& text) {
    std::pmr::monotonic_buffer_resource schema;
    auto re = js::boost_regex::compile(pattern, alloc(&schema), 0);
    if (!re) {
        return {.value = false, .error = re.error().message(), .refused = pattern};
    }
    std::pmr::monotonic_buffer_resource validation;
    const js::match_result got = js::boost_regex::search(*re, text, alloc(&validation));
    if (got == js::match_result::limit) {
        return {.value = false, .error = "limit", .refused = {}};
    }
    return {.value = got == js::match_result::found, .error = {}, .refused = {}};
}

answer compiles(const std::string& pattern) {
    return {.value = e::walk(pattern).verdict == e::verdict::valid, .error = {}, .refused = {}};
}

struct tally {
    std::size_t total = 0;
    std::size_t passed = 0;
    std::size_t failed = 0;
    std::size_t errors = 0;
    std::size_t skipped = 0;

    [[nodiscard]] double fail_percent() const {
        const std::size_t judged = total - skipped;
        return judged == 0
                   ? 0.0
                   : 100.0 * static_cast<double>(failed + errors) / static_cast<double>(judged);
    }
};

void add(tally& into, const tally& from) {
    into.total += from.total;
    into.passed += from.passed;
    into.failed += from.failed;
    into.errors += from.errors;
    into.skipped += from.skipped;
}

void row(const std::string& name, const tally& t) {
    std::printf("  %-28s %5zu %6zu %6zu %6zu %7zu %7.2f%%\n", name.c_str(), t.total, t.passed,
                t.failed, t.errors, t.skipped, t.fail_percent());
}

/** Each query's answer: a search by the backend, a compile by lexical's walk. */
std::vector<answer> answer_queries(const boost::json::array& queries) {
    std::vector<answer> answers;
    answers.reserve(queries.size());
    for (const boost::json::value& q : queries) {
        const boost::json::array& query = q.as_array();
        const std::string kind(query.at(0).as_string());
        const std::string pattern(query.at(1).as_string());
        answers.push_back(kind == "search" ? search(pattern, std::string(query.at(2).as_string()))
                                           : compiles(pattern));
    }
    return answers;
}

/** What the tests gave: per draft, required and all, and the patterns refused. */
struct verdicts {
    std::map<std::string, tally> required;
    std::map<std::string, tally> all;
    std::set<std::string> refused;
};

/** The verdict of one test: an error, a pass when its answers are accepted, else a failure. */
void judge(const boost::json::object& t, const std::vector<answer>& answers, verdicts& out) {
    std::uint64_t mask = 0;
    std::string error;
    const boost::json::array& indices = t.at("queries").as_array();
    for (std::size_t i = 0; i < indices.size(); ++i) {
        const answer& a = answers.at(indices[i].to_number<std::size_t>());
        if (!a.error.empty()) {
            error = a.error;
        }
        if (!a.refused.empty()) {
            out.refused.insert(a.refused);
        }
        if (a.value) {
            mask |= std::uint64_t{1} << i;
        }
    }
    bool accepted = false;
    for (const boost::json::value& m : t.at("accepted").as_array()) {
        accepted = accepted || m.to_number<std::uint64_t>() == mask;
    }
    const std::string draft(t.at("draft").as_string());
    for (tally* each :
         {&out.all[draft], t.at("required").as_bool() ? &out.required[draft] : nullptr}) {
        if (each != nullptr) {
            ++each->total;
            if (!error.empty()) {
                ++each->errors;
            } else if (accepted) {
                ++each->passed;
            } else {
                ++each->failed;
            }
        }
    }
    if (error.empty() && !accepted) {
        std::printf("FAILED %s/%s: %s / %s\n", draft.c_str(),
                    std::string(t.at("file").as_string()).c_str(),
                    std::string(t.at("group").as_string()).c_str(),
                    std::string(t.at("test").as_string()).c_str());
    }
}

/** The table per draft; the totals, required and all. */
std::pair<tally, tally> print(verdicts& v) {
    std::printf(
        "the regex-dependent tests of the JSON-Schema-Test-Suite, Boost backend\n"
        "  %-28s %5s %6s %6s %6s %7s %8s\n",
        "draft", "total", "passed", "failed", "errors", "skipped", "fail");
    tally required_total;
    tally all_total;
    for (const auto& [draft, t] : v.required) {
        row(draft + ", required", t);
        row(draft + ", all", v.all[draft]);
        add(required_total, t);
        add(all_total, v.all[draft]);
    }
    row("every draft, required", required_total);
    row("every draft, all", all_total);
    return {required_total, all_total};
}

}  // namespace

int main() {
    const auto text = slurp("suite_queries.json");
    if (!text) {
        BOOST_ERROR("cannot read suite_queries.json");
        return boost::report_errors();
    }
    const boost::json::object suite = boost::json::parse(*text).as_object();
    const std::vector<answer> answers = answer_queries(suite.at("queries").as_array());
    verdicts v;
    for (const boost::json::value& t : suite.at("tests").as_array()) {
        judge(t.as_object(), answers, v);
    }
    for (const boost::json::value& s : suite.at("skipped").as_array()) {
        const boost::json::object& skipped = s.as_object();
        const std::string draft(skipped.at("draft").as_string());
        for (tally* each : {&v.all[draft], &v.required[draft]}) {
            ++each->total;
            ++each->skipped;
        }
    }
    const tally all_total = print(v).second;
    // Any backend: over 10% of refusals fails. The default: no wrong answer, and the refusals
    // exactly the committed list.
    BOOST_TEST(all_total.fail_percent() <= 10.0);
    BOOST_TEST_EQ(all_total.failed, 0U);
    std::string measured;
    for (const std::string& p : v.refused) {
        measured += boost::json::serialize(boost::json::value(p)) + "\n";
    }
    const auto committed = slurp("boost_regex_refusals.txt");
    if (!BOOST_TEST(committed.has_value() && *committed == measured)) {
        std::printf("the refused patterns, which boost_regex_refusals.txt must hold:\n%s",
                    measured.c_str());
    }
    return boost::report_errors();
}
