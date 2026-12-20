// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The URL policy: a reference resolved as RFC 3986 section 5.2 says, strictly, and normalized as
// section 6.2.2 says, in a fixed buffer. The combinations below are checked against a resolver
// written from the RFC's pseudocode, and hold what Boost.URL 1.92's own resolve gets wrong or
// stops the program at.

#include <webcpp/json_schema/url/boost_url.hpp>

#include <webcpp/json_schema/detail/uri/dot_segments.hpp>
#include <webcpp/json_schema/detail/uri/rfc3986.hpp>

#include <webcpp/json_schema/traits.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/static_string/static_string.hpp>
#include <boost/system/errc.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;
using url = js::boost_url<>;

static_assert(js::url_policy<url>);
static_assert(js::url_policy<js::boost_url<64>>);
static_assert(url::capacity == 4096);
static_assert(std::same_as<js::default_traits::url_policy, url>);
static_assert(js::traits<js::default_traits>);

namespace {

struct not_a_url_policy {
    static constexpr std::size_t capacity = 16;
};

struct without_urls : js::default_traits {
    using url_policy = not_a_url_policy;
};

static_assert(!js::url_policy<not_a_url_policy>);
static_assert(!js::traits<without_urls>);

template <class Policy = url>
std::string resolved(std::string_view base, std::string_view ref) {
    boost::static_strings::static_string<Policy::capacity> out;
    const auto r = Policy::resolve(base, ref, out);
    if (!r) {
        BOOST_TEST(out.empty());
        return "error";
    }
    return {out.data(), out.size()};
}

// RFC 3986 5.4.1, the normal examples.
void the_rfc_s_normal_examples() {
    const std::string_view base = "http://a/b/c/d;p?q";
    BOOST_TEST_EQ(resolved(base, "g:h"), "g:h");
    BOOST_TEST_EQ(resolved(base, "g"), "http://a/b/c/g");
    BOOST_TEST_EQ(resolved(base, "./g"), "http://a/b/c/g");
    BOOST_TEST_EQ(resolved(base, "g/"), "http://a/b/c/g/");
    BOOST_TEST_EQ(resolved(base, "/g"), "http://a/g");
    BOOST_TEST_EQ(resolved(base, "//g"), "http://g");
    BOOST_TEST_EQ(resolved(base, "?y"), "http://a/b/c/d;p?y");
    BOOST_TEST_EQ(resolved(base, "g?y"), "http://a/b/c/g?y");
    BOOST_TEST_EQ(resolved(base, "#s"), "http://a/b/c/d;p?q#s");
    BOOST_TEST_EQ(resolved(base, "g#s"), "http://a/b/c/g#s");
    BOOST_TEST_EQ(resolved(base, "g?y#s"), "http://a/b/c/g?y#s");
    BOOST_TEST_EQ(resolved(base, ";x"), "http://a/b/c/;x");
    BOOST_TEST_EQ(resolved(base, "g;x?y#s"), "http://a/b/c/g;x?y#s");
    BOOST_TEST_EQ(resolved(base, ""), "http://a/b/c/d;p?q");
    BOOST_TEST_EQ(resolved(base, "."), "http://a/b/c/");
    BOOST_TEST_EQ(resolved(base, "./"), "http://a/b/c/");
    BOOST_TEST_EQ(resolved(base, ".."), "http://a/b/");
    BOOST_TEST_EQ(resolved(base, "../g"), "http://a/b/g");
    BOOST_TEST_EQ(resolved(base, "../.."), "http://a/");
    BOOST_TEST_EQ(resolved(base, "../../g"), "http://a/g");
}

// RFC 3986 5.4.2, the abnormal ones, the last with a strict parser's answer.
void the_rfc_s_abnormal_examples() {
    const std::string_view base = "http://a/b/c/d;p?q";
    BOOST_TEST_EQ(resolved(base, "../../../g"), "http://a/g");
    BOOST_TEST_EQ(resolved(base, "../../../../g"), "http://a/g");
    BOOST_TEST_EQ(resolved(base, "/./g"), "http://a/g");
    BOOST_TEST_EQ(resolved(base, "/../g"), "http://a/g");
    BOOST_TEST_EQ(resolved(base, "g."), "http://a/b/c/g.");
    BOOST_TEST_EQ(resolved(base, "..g"), "http://a/b/c/..g");
    BOOST_TEST_EQ(resolved(base, "./../g"), "http://a/b/g");
    BOOST_TEST_EQ(resolved(base, "./g/."), "http://a/b/c/g/");
    BOOST_TEST_EQ(resolved(base, "g/./h"), "http://a/b/c/g/h");
    BOOST_TEST_EQ(resolved(base, "g/../h"), "http://a/b/c/h");
    BOOST_TEST_EQ(resolved(base, "g;x=1/../y"), "http://a/b/c/y");
    BOOST_TEST_EQ(resolved(base, "g?y/../x"), "http://a/b/c/g?y/../x");
    BOOST_TEST_EQ(resolved(base, "g#s/../x"), "http://a/b/c/g#s/../x");
    BOOST_TEST_EQ(resolved(base, "http:g"), "http:g");
}

// What Boost.URL 1.92's resolve answers otherwise, or ends the program at.
void a_reference_with_a_scheme_stands_alone() {
    BOOST_TEST_EQ(resolved("urn:a/b/c", "urn:x"), "urn:x");
    BOOST_TEST_EQ(resolved("file://h/y", "file:/x"), "file:/x");
    BOOST_TEST_EQ(resolved("http://a/b", "http://h/../g"), "http://h/g");
    // Its assertion on the decoded size of a path, from a schema's text alone.
    BOOST_TEST_EQ(resolved("x:%7e", "//h"), "x://h");
    BOOST_TEST_EQ(resolved("x:%7e", "//h/%41"), "x://h/A");
}

void normalized() {
    BOOST_TEST_EQ(resolved("HTTP://Example.COM/a/", "%7euser"), "http://example.com/a/~user");
    BOOST_TEST_EQ(resolved("http://a/", "%c3%a9%2f"), "http://a/%C3%A9%2F");
    BOOST_TEST_EQ(resolved("http://a/", "?%c3%41#%c3%41"), "http://a/?%C3A#%C3A");
    BOOST_TEST_EQ(resolved("http://EX%41mple/", ""), "http://example/");
    // An encoded dot is a dot, so its segment goes too.
    BOOST_TEST_EQ(resolved("http://a/b/", "%2e%2E/%2e%2e/g"), "http://a/g");
    BOOST_TEST_EQ(resolved("http://a/b/", "%2e%2e/%2e%2e"), "http://a/");
    BOOST_TEST_EQ(resolved("urn:webcpp:root", "#a"), "urn:webcpp:root#a");
    BOOST_TEST_EQ(resolved("urn:webcpp:root", "http://x/y.json"), "http://x/y.json");
    BOOST_TEST_EQ(resolved("http://example.com/root.json", "nested/a.json"),
                  "http://example.com/nested/a.json");
    // The base's fragment is no part of a base (5.1); the reference's is kept.
    BOOST_TEST_EQ(resolved("http://a/b#old", ""), "http://a/b");
    BOOST_TEST_EQ(resolved("http://a/b#old", "#"), "http://a/b#");
    // A path that starts with "//" and no authority keeps "/." before it, or it would read as one.
    BOOST_TEST_EQ(resolved("x:/a", "/b/..//c"), "x:/.//c");
}

void reserved_escapes_keep_their_meaning() {
    BOOST_TEST_EQ(resolved("http://a/", "p%3aq"), "http://a/p%3Aq");
    BOOST_TEST_EQ(resolved("http://a/", "./p:q"), "http://a/p:q");
    BOOST_TEST_EQ(resolved("http://a/", "?x=%2f#%2f"), "http://a/?x=%2F#%2F");
    BOOST_TEST_EQ(resolved("http://a/", "?x=/#/"), "http://a/?x=/#/");
    BOOST_TEST_EQ(resolved("http://a/", "//%41%21:Pa%2ass@EX%41MPLE%2a:/"),
                  "http://A%21:Pa%2Ass@example%2A:/");
}

void encoded_and_literal_dot_segments_are_equivalent() {
    BOOST_TEST_EQ(resolved("http://a/b/", "%2e/../x"), "http://a/x");
    BOOST_TEST_EQ(resolved("http://a/b/", "./../x"), "http://a/x");
    BOOST_TEST_EQ(resolved("http://a/", "http://a/b/%2e/../x"), "http://a/x");
    BOOST_TEST_EQ(resolved("http://a/", "http://a/b/./../x"), "http://a/x");
}

void refused() {
    for (const std::string_view ref : {
             "a b",
             "%zz",
             "http://[::1",
             "?[1]",
             "#a#b",
             "http://[fe80::1%25eth0]/",
             "1:x",
             "\xC3\xA9",
         }) {
        BOOST_TEST_EQ(resolved("http://a/", ref), "error");
        BOOST_TEST(!url::is_absolute(ref));
    }
    BOOST_TEST_EQ(resolved("a/b", "c"), "error");
    BOOST_TEST_EQ(resolved("", "c"), "error");
    BOOST_TEST_EQ(resolved("http://a b/", "c"), "error");
    // Refused with a base it would not use, too: the base is the caller's mistake.
    BOOST_TEST_EQ(resolved("a/b", "http://a/"), "error");
    BOOST_TEST(url::is_absolute("urn:x"));
    BOOST_TEST(url::is_absolute("http://a/b#c"));
    BOOST_TEST(!url::is_absolute("x.json#a"));
    BOOST_TEST(!url::is_absolute(""));
}

void bounded() {
    using small = js::boost_url<16>;
    boost::static_strings::static_string<16> out;
    BOOST_TEST_EQ(resolved<small>("http://a/", "1234567"), "http://a/1234567");
    BOOST_TEST(small::resolve("http://a/", "12345678", out).error() ==
               boost::system::errc::value_too_large);
    BOOST_TEST(out.empty());
    // Only what the result is made of counts: not a base the reference replaces.
    BOOST_TEST_EQ(resolved<small>("http://a/b/c/d/e", "http://b/1234567"), "http://b/1234567");
    const std::string tail(5000, 'x');
    boost::static_strings::static_string<url::capacity> large;
    BOOST_TEST(url::resolve("http://a/", tail, large).error() ==
               boost::system::errc::value_too_large);
    // The escaped dot and the parent segment count toward the merged size.
    constexpr std::string_view ref = "%2e/../x";
    constexpr std::string_view prefix = "http://a/";
    const std::string base = std::string(prefix) +
                             std::string(url::capacity - prefix.size() - ref.size() - 1, 'x') +
                             "/b";
    BOOST_TEST_EQ(resolved(base, ref), "http://a/x");
    BOOST_TEST(url::resolve(base, "%2e/../xx", large).error() ==
               boost::system::errc::value_too_large);
    BOOST_TEST(large.empty());
}

// RFC 3986 5.2.2 to 5.2.4 as its pseudocode reads, over strings.
struct parts {
    std::string scheme;
    std::string path;
    // Each with its delimiter, empty when undefined.
    std::string authority;
    std::string query;
    std::string fragment;
};

parts split(std::string s) {
    parts out;
    const auto cut = [&s](std::size_t at) {
        std::string tail;
        if (at != std::string::npos) {
            tail = s.substr(at);
            s.resize(at);
        }
        return tail;
    };
    out.fragment = cut(s.find('#'));
    out.query = cut(s.find('?'));
    const std::size_t colon = s.find_first_of(":/");
    if (colon != std::string::npos && s[colon] == ':') {
        out.scheme = s.substr(0, colon + 1);
        s.erase(0, colon + 1);
    }
    if (s.starts_with("//")) {
        out.path = cut(s.find('/', 2));
        out.authority = s;
    } else {
        out.path = s;
    }
    return out;
}

std::string without_dots(std::string in) {
    std::string out;
    const auto pop = [&out] {
        const std::size_t slash = out.rfind('/');
        out.resize(slash == std::string::npos ? 0 : slash);
    };
    while (!in.empty()) {
        if (in.starts_with("../")) {
            in.erase(0, 3);
        } else if (in.starts_with("./") || in.starts_with("/./")) {
            in.erase(0, 2);
        } else if (in == "/.") {
            in = "/";
        } else if (in.starts_with("/../")) {
            in.erase(0, 3);
            pop();
        } else if (in == "/..") {
            in = "/";
            pop();
        } else if (in == "." || in == "..") {
            in.clear();
        } else {
            const std::size_t next = std::min(in.find('/', 1), in.size());
            out += in.substr(0, next);
            in.erase(0, next);
        }
    }
    return out;
}

std::string merged(const parts& base, const std::string& path) {
    if (path.starts_with('/')) {
        return path;
    }
    if (!base.authority.empty() && base.path.empty()) {
        return "/" + path;
    }
    const std::size_t slash = base.path.rfind('/');
    return (slash == std::string::npos ? std::string() : base.path.substr(0, slash + 1)) + path;
}

std::string expected(const std::string& base_text, const std::string& ref_text) {
    const parts base = split(base_text);
    parts t = split(ref_text);
    if (t.scheme.empty()) {
        t.scheme = base.scheme;
        if (t.authority.empty()) {
            t.authority = base.authority;
            if (t.path.empty()) {
                t.path = base.path;
                t.query = t.query.empty() ? base.query : t.query;
            } else {
                t.path = merged(base, t.path);
            }
        }
    }
    t.path = without_dots(t.path);
    if (t.authority.empty() && t.path.starts_with("//")) {
        t.path.insert(0, "/.");
    }
    return t.scheme + t.authority + t.path + t.query + t.fragment;
}

std::vector<std::string> references() {
    constexpr std::array<std::string_view, 4> schemes{"", "x:", "urn:", "http:"};
    constexpr std::array<std::string_view, 4> authorities{"", "//", "//h", "//u@h:1"};
    constexpr auto paths = std::to_array<std::string_view>({
        "",      "/",          "a",     "a/b",   "/a/b",  "/a/",        ".",    "..",
        "../..", "../g",       "./",    "/.",    "/..",   "/../g",      "a/..", "/a/../../g",
        "x:y",   "a/../b:c",   "//x",   "./b:c", "/.//x", "/a/..//x",   "a//b", "..//x",
        "...",   "a/./b/../c", "/a/b/", "//",    "///",   "a/../..//x",
    });
    constexpr std::array<std::string_view, 3> queries{"", "?", "?q/../r"};
    constexpr std::array<std::string_view, 3> fragments{"", "#", "#f/../g"};
    // The authority and the path, then the query and the fragment.
    std::vector<std::string> fronts;
    for (const std::string_view authority : authorities) {
        for (const std::string_view path : paths) {
            fronts.emplace_back(authority);
            fronts.back() += path;
        }
    }
    std::vector<std::string> tails;
    for (const std::string_view query : queries) {
        for (const std::string_view fragment : fragments) {
            tails.emplace_back(query);
            tails.back() += fragment;
        }
    }
    std::vector<std::string> out;
    for (const std::string_view scheme : schemes) {
        for (const std::string& front : fronts) {
            for (const std::string& tail : tails) {
                std::string text(scheme);
                text += front;
                text += tail;
                if (js::detail::is_uri_reference(text)) {
                    out.push_back(std::move(text));
                }
            }
        }
    }
    return out;
}

void every_combination_agrees_with_the_rfc() {
    const std::vector<std::string> refs = references();
    std::size_t checked = 0;
    for (const std::string& base : refs) {
        // One query and no fragment is enough of a base.
        if (!js::detail::is_absolute_uri(base) || base.ends_with('?')) {
            continue;
        }
        for (const std::string& ref : refs) {
            const std::string want = expected(base, ref);
            const std::string got = resolved(base, ref);
            ++checked;
            if (got != want) {
                BOOST_TEST_EQ(got, want);
                BOOST_TEST_EQ("base " + base, "reference " + ref);  // says which pair it was
                return;
            }
        }
    }
    BOOST_TEST(checked > 500'000);
}

// With escapes too: the result is a URI, resolving it again changes nothing, and it fits in no
// more than the text it was made of.
void every_result_is_normal_and_fits() {
    constexpr auto paths = std::to_array<std::string_view>({
        "",
        "/",
        "%7e",
        "%2e",
        "/%2e%2E",
        "/%2e%2e/a",
        "%2E%2e/%2e%2E/%41",
        "a/%2e%2e//b",
        "/%2e//b",
        "/a/%2e%2e//b",
        "%3a:b",
        "a%3Ab/%2e%2e/c:d",
        "%2e/c:d",
        "%c3%a9/..",
        "/%2e%2e//b",
        "%2e%2e//b",
    });
    std::vector<std::string> texts;
    for (const std::string_view front : {"", "//", "//%41b", "x:", "x://", "x://H%7e"}) {
        for (const std::string_view path : paths) {
            for (const std::string_view tail : {"", "?%41%zz", "?%41%c3", "#%41"}) {
                std::string text(front);
                text += path;
                text += tail;
                if (js::detail::is_uri_reference(text)) {
                    texts.push_back(std::move(text));
                }
            }
        }
    }
    for (const std::string& base : texts) {
        for (const std::string& ref : texts) {
            if (!url::is_absolute(base)) {
                continue;
            }
            const std::string once = resolved(base, ref);
            BOOST_TEST(js::detail::is_uri_reference(once));
            BOOST_TEST(url::is_absolute(once));
            BOOST_TEST_EQ(resolved("y:", once), once);
            BOOST_TEST_EQ(once.find("%2e"), std::string::npos);
            BOOST_TEST_EQ(once.find("%2E"), std::string::npos);
            BOOST_TEST_LE(once.size(), base.size() + ref.size() + 1);
        }
    }
}

// At every capacity the answer is the whole URI or value_too_large.
template <std::size_t... Capacities>
void at_every_capacity(std::index_sequence<Capacities...> /*capacities*/) {
    for (const std::string_view base : {"x:/a", "x:a", "x://h", "x://h/a/b?q"}) {
        for (const std::string_view ref : {
                 "",
                 "b",
                 "//",
                 "/%2e//b",
                 "/b/..//c",
                 "%2e%2e//b",
                 "x:/%2e//b",
                 "x:a/%2e%2e//b",
                 "../../%2e%2e/c",
                 "y:%2e/c:d",
                 "?%41",
                 "#%7e",
             }) {
            const std::string whole = resolved(base, ref);
            const auto fits = [&]<std::size_t Capacity> {
                const std::string got = resolved<js::boost_url<Capacity>>(base, ref);
                BOOST_TEST(got == whole || got == "error");
                BOOST_TEST(got != "error" || Capacity < base.size() + ref.size() + 3);
            };
            (fits.template operator()<Capacities + 1>(), ...);
        }
    }
}

// 5.2.4's own examples, in a constant expression.
constexpr bool removes_to(std::string_view path, std::string_view want) {
    std::array<char, 32> buffer{};
    std::ranges::copy(path, buffer.begin());
    const std::size_t size = js::detail::remove_dot_segments(buffer.data(), path.size());
    return std::string_view(buffer.data(), size) == want;
}

static_assert(removes_to("/a/b/c/./../../g", "/a/g"));
static_assert(removes_to("mid/content=5/../6", "mid/6"));
static_assert(removes_to("", ""));

}  // namespace

int main() {
    the_rfc_s_normal_examples();
    the_rfc_s_abnormal_examples();
    a_reference_with_a_scheme_stands_alone();
    normalized();
    reserved_escapes_keep_their_meaning();
    encoded_and_literal_dot_segments_are_equivalent();
    refused();
    bounded();
    every_combination_agrees_with_the_rfc();
    every_result_is_normal_and_fits();
    at_every_capacity(std::make_index_sequence<40>());
    return boost::report_errors();
}
