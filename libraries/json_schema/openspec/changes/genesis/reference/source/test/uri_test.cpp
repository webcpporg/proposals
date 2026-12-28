// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// RFC 3986's syntax, json_schema's own checker, against webcpp::lexical's: Boost.URL's rules with
// the guard that makes them RFC 3986's. Every string below gets the same answer from both, so the
// two grammars cannot drift apart: a string lexical calls a URI-reference is one here, and a
// string lexical calls a URI without a "#" is an absolute URI here.

#include <webcpp/json_schema/detail/uri/rfc3986.hpp>

#include <webcpp/lexical/uri.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace js = webcpp::json_schema;

namespace {

// Answers both checkers for `s`, and reports the string when they differ.
void agrees(std::string_view s) {
    const bool reference = webcpp::lexical::is_uri_reference(s);
    const bool absolute = webcpp::lexical::is_uri(s) && s.find('#') == std::string_view::npos;
    if (js::detail::is_uri_reference(s) != reference) {
        BOOST_ERROR(
            ("is_uri_reference differs from lexical on \"" + std::string(s) + "\"").c_str());
    }
    if (js::detail::is_absolute_uri(s) != absolute) {
        BOOST_ERROR(("is_absolute_uri differs from lexical on \"" + std::string(s) + "\"").c_str());
    }
}

// Written by hand: each part of the grammar, valid and not.
constexpr auto written = std::to_array<std::string_view>({
    "",
    "https://example.test/a",
    "https://example.test/a b",
    "https://example.test/a%20b",
    "http://x/%zz",
    "http://x/%2",
    "http://x/%",
    "http://[::1",
    "http://[::1]",
    "http://[::1]:8080/a?b#c",
    "http://[::]",
    "http://[1:2:3:4:5:6:7:8]",
    "http://[1:2:3:4:5:6:7:8:9]",
    "http://[1:2:3:4:5:6:7]",
    "http://[1::2::3]",
    "http://[1:2:3:4:5:6:1.2.3.4]",
    "http://[::ffff:192.168.0.1]",
    "http://[::ffff:192.168.0.256]",
    "http://[::ffff:192.168.00.1]",
    "http://[::1.2.3.4:5]",
    "http://[1:]",
    "http://[:1]",
    "http://[::1%25eth0]",
    "http://[12345::]",
    "http://[v1.a]",
    "http://[V1.a]",
    "http://[v.a]",
    "http://[v1.]",
    "http://[vg.a]",
    "http://[v1.a:b!$&'()*+,;=]",
    "http://[v1.a/]",
    "http://x:8080",
    "http://x:",
    "http://x:8a/",
    "http://x::80",
    "http://u@x",
    "http://u:p@x",
    "http://u@v@x",
    "http://@x",
    "http://u%41@x",
    "http://u%4@x",
    "http://1.2.3.4",
    "http://1.2.3.04",
    "http://256.1.1.1",
    "http://ex%41mple.test",
    "http://ex ample.test",
    "http://",
    "http:///a",
    "http:",
    "http:a",
    "http:/a",
    "http:/a//b",
    "urn:example:weather?=op=map&lat=39.56&lon=-104.85&datetime=1969-07-21T02:56:15Z",
    "urn:example:foo-bar-baz-qux?+CCResolve:cc=uk",
    "urn:webcpp:root",
    "mailto:a@b.test",
    "a+b-c.d:x",
    "1a:x",
    "a_b:x",
    ":x",
    "a:b:c",
    "a:?q",
    "a:#f",
    "a:b?q?r/s#f?/",
    "a:b?[q]",
    "a:b#[f]",
    "a:b#f#g",
    "a:b#f g",
    "a:b?q g",
    "a:b\\c",
    "a:b\"c",
    "a:b<c>",
    "a:b{c}",
    "a:b|c",
    "a:b^c",
    "a:b`c",
    "a:b~c",
    "a:!$&'()*+,;=",
    "a:b@c:d",
    "#",
    "#f",
    "#f#",
    "?",
    "?q",
    "/",
    "//",
    "//x",
    "//x/a",
    "//x:1",
    "//[::1]",
    "///",
    "a",
    "a/b",
    "a:b/c",
    "./a:b",
    "a/b:c",
    "@a",
    "a b",
    "%41",
    "%4g",
    "root.json",
    "nested/a.json#",
    "https://example.test/\xC3\xA9",
    "https://example.test/a\tb",
    "https://example.test/a\nb",
    "https://example.test/\x7F",
});

// One byte, every one, in each place of a URI: what each part takes.
std::vector<std::string> byte_sweep() {
    // The text before the byte and the text after it.
    constexpr auto places = std::to_array<std::pair<std::string_view, std::string_view>>({
        {"s", ":x"},
        {"http://h/a", "b"},
        {"http://h?", ""},
        {"http://h#", ""},
        {"http://", "h/"},
        {"http://[v1.", "]"},
        {"http://u", "@h"},
        {"a", "/b"},
        {"/", ""},
    });
    std::vector<std::string> out;
    for (const auto& [before, after] : places) {
        for (int b = 0; b < 256; ++b) {
            std::string s(before);
            s.push_back(static_cast<char>(b));
            s.append(after);
            out.push_back(std::move(s));
        }
    }
    return out;
}

// Parts joined in every order: schemes, authorities, paths, queries and fragments.
std::vector<std::string> combinations() {
    constexpr std::array<std::string_view, 5> schemes{"", "http:", "a1+.-:", "1:", "a b:"};
    constexpr std::array<std::string_view, 9> authorities{
        // None, an empty one, a host, every part.
        "",
        "//",
        "//h",
        "//u@h:1",
        // IP literals, an empty port, a bad port, a future IP and a short escape.
        "//[::1]",
        "//[::1]:",
        "//h:x",
        "//[v1.x]",
        "//a%2",
    };
    constexpr std::array<std::string_view, 9> paths{
        // Empty, absolute, rootless.
        "",
        "/",
        "/a/b",
        "a",
        "a/b",
        // A colon, two slashes, a space and an escape.
        "a:b",
        "//a",
        "/a b",
        "/%41",
    };
    constexpr std::array<std::string_view, 5> queries{"", "?", "?a=b/?", "?[", "? "};
    constexpr std::array<std::string_view, 5> fragments{"", "#", "#a/?", "##", "#%zz"};
    std::vector<std::string> out;
    for (const auto s : schemes) {
        for (const auto a : authorities) {
            for (const auto p : paths) {
                for (const auto q : queries) {
                    for (const auto f : fragments) {
                        out.push_back(std::string(s) + std::string(a) + std::string(p) +
                                      std::string(q) + std::string(f));
                    }
                }
            }
        }
    }
    return out;
}

void the_written_cases_agree() {
    for (const std::string_view s : written) {
        agrees(s);
    }
}

void every_byte_in_every_place_agrees() {
    for (const std::string& s : byte_sweep()) {
        agrees(s);
    }
}

void every_combination_agrees() {
    for (const std::string& s : combinations()) {
        agrees(s);
    }
}

// The cases the finding names, by their answers, so that a wrong oracle cannot hide them.
void the_finding_by_its_answers() {
    BOOST_TEST(!js::detail::is_uri_reference("https://example.test/a b"));
    BOOST_TEST(!js::detail::is_absolute_uri("https://example.test/a b"));
    BOOST_TEST(!js::detail::is_uri_reference("http://x/%zz"));
    BOOST_TEST(!js::detail::is_uri_reference("http://[::1"));
    BOOST_TEST(js::detail::is_absolute_uri("https://example.test/a%20b"));
    BOOST_TEST(js::detail::is_uri_reference("root.json"));
    BOOST_TEST(!js::detail::is_absolute_uri("root.json"));
    BOOST_TEST(!js::detail::is_absolute_uri("urn:x#"));
    BOOST_TEST(js::detail::is_uri_reference("urn:x#"));
}

}  // namespace

int main() {
    the_written_cases_agree();
    every_byte_in_every_place_agrees();
    every_combination_agrees();
    the_finding_by_its_answers();
    return boost::report_errors();
}
