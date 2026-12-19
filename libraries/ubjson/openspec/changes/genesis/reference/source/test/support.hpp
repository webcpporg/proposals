// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Shared test helpers: hexadecimal inputs and one canonical trace of a
// document through the parser, the cursor and the views, so the three input
// paths can be compared with each other and with expected results.
//
// Trace tokens, separated by one space: Z T F; an integer as its marker and
// decimal value (U1, i-1, L5); a float as its marker and hexadecimal bits
// (d3f800000); C and the decimal code; S, K (key) and H with quoted text
// (\xNN for bytes outside printable ASCII, and for quote and backslash);
// a container as [ or { followed by $t when typed and #n when counted, and
// ] or } at its end.

#ifndef WEBCPP_UBJSON_TEST_SUPPORT_HPP
#define WEBCPP_UBJSON_TEST_SUPPORT_HPP

#include <webcpp/ubjson.hpp>

#include <boost/core/lightweight_test.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace test {

namespace ub = webcpp::ubjson;
using code = boost::system::error_code;
using bytes = std::vector<std::byte>;

/** Failures of the invariants checked inside these helpers. The helpers do
    not use the Boost test registry, so the fuzz entry can run without it;
    every test main checks support_ok(). */
inline std::size_t& support_failures() {
    static std::size_t n = 0;
    return n;
}

inline void expect(bool ok, char const* what) {
    if (!ok) {
        ++support_failures();
        std::fprintf(stderr, "support check failed: %s\n", what);
    }
}

inline bool support_ok() {
    return support_failures() == 0;
}

/** Parse "5b 24 55" into bytes. */
inline bytes hex(std::string_view text) {
    bytes out;
    int nibble = -1;
    for (char c : text) {
        int v;
        if (c >= '0' && c <= '9')
            v = c - '0';
        else if (c >= 'a' && c <= 'f')
            v = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            v = c - 'A' + 10;
        else
            continue;
        if (nibble < 0) {
            nibble = v;
        } else {
            out.push_back(static_cast<std::byte>(nibble * 16 + v));
            nibble = -1;
        }
    }
    return out;
}

/** Spell bytes as lowercase hexadecimal pairs. */
inline std::string to_hex(ub::byte_view b) {
    std::string out;
    char buf[4];
    for (auto x : b) {
        std::snprintf(buf, sizeof buf, out.empty() ? "%02x" : " %02x",
                      std::to_integer<unsigned>(x));
        out += buf;
    }
    return out;
}

inline std::string quote(std::string_view text) {
    std::string out = "\"";
    char buf[8];
    for (unsigned char c : text) {
        if (c >= 0x20 && c < 0x7f && c != '"' && c != '\\') {
            out += static_cast<char>(c);
        } else {
            std::snprintf(buf, sizeof buf, "\\x%02x", c);
            out += buf;
        }
    }
    return out + "\"";
}

inline char marker_char(ub::marker m) {
    return static_cast<char>(m);
}

inline std::string container(char open, std::optional<std::uint64_t> count, ub::marker type) {
    std::string s(1, open);
    if (type != ub::marker::none) {
        s += '$';
        s += marker_char(type);
    }
    if (count)
        s += "#" + std::to_string(*count);
    return s;
}

inline std::string bits_token(ub::marker m, std::uint64_t bits) {
    char buf[24];
    if (m == ub::marker::float32)
        std::snprintf(buf, sizeof buf, "d%08llx", static_cast<unsigned long long>(bits));
    else
        std::snprintf(buf, sizeof buf, "D%016llx", static_cast<unsigned long long>(bits));
    return buf;
}

class trace_builder {
    std::string out_;

public:
    void add(std::string const& token) {
        if (!out_.empty())
            out_ += ' ';
        out_ += token;
    }

    std::string const& str() const { return out_; }

    void clear() { out_.clear(); }
};

/** The outcome of one input path. */
struct outcome {
    std::string trace;
    code error;
    std::size_t offset{};
    std::size_t consumed{};
};

/** A handler that records the canonical trace and checks fragment bookkeeping. */
struct recorder {
    trace_builder t;
    std::string text;
    std::size_t declared{};
    bool sized{};
    std::size_t begins{}, ends{}, noops{};

    bool on_document_begin(code&) {
        ++begins;
        return true;
    }

    bool on_document_end(code&) {
        ++ends;
        return true;
    }

    bool on_null(code&) {
        t.add("Z");
        return true;
    }

    bool on_bool(bool b, code&) {
        t.add(b ? "T" : "F");
        return true;
    }

    bool on_integer(std::int64_t v, ub::marker m, code&) {
        t.add(std::string(1, marker_char(m)) + std::to_string(v));
        return true;
    }

    bool on_float32(float f, code&) {
        t.add(bits_token(ub::marker::float32, std::bit_cast<std::uint32_t>(f)));
        return true;
    }

    bool on_float64(double d, code&) {
        t.add(bits_token(ub::marker::float64, std::bit_cast<std::uint64_t>(d)));
        return true;
    }

    bool on_char(char c, code&) {
        t.add("C" + std::to_string(static_cast<unsigned char>(c)));
        return true;
    }

    bool size(std::size_t n) {
        expect(!sized, "one size callback per value");
        sized = true;
        declared = n;
        text.clear();
        return true;
    }

    bool part(std::string_view s, std::size_t n) {
        expect(sized, "size callback before fragments");
        expect(!s.empty(), "nonempty partial fragment");
        text.append(s);
        expect(n == text.size(), "fragment sizes accumulate");
        expect(n < declared, "partial fragment before the end");
        return true;
    }

    bool whole(char tag, std::string_view s, std::size_t n) {
        expect(sized, "size callback before fragments");
        text.append(s);
        expect(n == text.size(), "fragment sizes accumulate");
        expect(n == declared, "final fragment completes the length");
        t.add(std::string(1, tag) + quote(text));
        text.clear();
        sized = false;
        return true;
    }

    bool on_string_size(std::size_t n, code&) { return size(n); }

    bool on_string_part(std::string_view s, std::size_t n, code&) { return part(s, n); }

    bool on_string(std::string_view s, std::size_t n, code&) { return whole('S', s, n); }

    bool on_key_size(std::size_t n, code&) { return size(n); }

    bool on_key_part(std::string_view s, std::size_t n, code&) { return part(s, n); }

    bool on_key(std::string_view s, std::size_t n, code&) { return whole('K', s, n); }

    bool on_high_precision_size(std::size_t n, code&) { return size(n); }

    bool on_high_precision_part(std::string_view s, std::size_t n, code&) { return part(s, n); }

    bool on_high_precision(std::string_view s, std::size_t n, code&) { return whole('H', s, n); }

    bool on_array_begin(ub::container_header h, code&) {
        t.add(container('[', h.count, h.type));
        return true;
    }

    bool on_array_end(std::size_t, code&) {
        t.add("]");
        return true;
    }

    bool on_object_begin(ub::container_header h, code&) {
        t.add(container('{', h.count, h.type));
        return true;
    }

    bool on_object_end(std::size_t, code&) {
        t.add("}");
        return true;
    }

    bool on_noop(code&) {
        ++noops;
        return true;
    }
};

using parser = ub::basic_parser<recorder>;

/** Parse a whole input in one final write. */
inline outcome parse_whole(ub::byte_view in, ub::parse_options const& opt = {}) {
    parser p(opt);
    outcome o;
    o.consumed = p.write_some(false, in, o.error);
    o.trace = p.handler().t.str();
    o.offset = p.error_offset();
    return o;
}

/** Trace one native event of a cursor or machine (complete events only). */
inline std::string token(ub::event const& e) {
    switch (e.kind) {
        case ub::event_kind::null: return "Z";
        case ub::event_kind::boolean: return e.integer ? "T" : "F";
        case ub::event_kind::integer:
            return std::string(1, marker_char(e.type)) + std::to_string(e.integer);
        case ub::event_kind::floating: return bits_token(e.type, e.bits);
        case ub::event_kind::character: return "C" + std::to_string(e.integer);
        case ub::event_kind::string: return "S" + quote(ub::as_text(e.data));
        case ub::event_kind::key: return "K" + quote(ub::as_text(e.data));
        case ub::event_kind::high_precision: return "H" + quote(ub::as_text(e.data));
        case ub::event_kind::array_begin:
            return container('[', e.counted ? std::optional<std::uint64_t>(e.length) : std::nullopt,
                             e.element_type);
        case ub::event_kind::object_begin:
            return container('{', e.counted ? std::optional<std::uint64_t>(e.length) : std::nullopt,
                             e.element_type);
        case ub::event_kind::array_end: return "]";
        case ub::event_kind::object_end: return "}";
        case ub::event_kind::noop: return "N";
    }
    return "?";
}

/** Walk a single-root cursor. */
inline outcome cursor_whole(ub::byte_view in, ub::parse_options const& opt = {},
                            ub::framing mode = ub::framing::single) {
    outcome o;
    trace_builder t;
    ub::cursor c(in, opt, mode);
    while (!c.done()) {
        t.add(token(c.current()));
        c.next(o.error);
    }
    o.error = c.error();
    o.offset = c.error_offset();
    o.trace = t.str();
    return o;
}

inline void walk(ub::views::value_view v, trace_builder& t) {
    using ub::kind;
    switch (v.kind()) {
        case kind::null: t.add("Z"); return;
        case kind::boolean: t.add(*v.as_bool() ? "T" : "F"); return;
        case kind::integer:
            t.add(std::string(1, marker_char(v.type())) +
                  std::to_string(*v.as_integer<std::int64_t>()));
            return;
        case kind::floating: {
            std::uint64_t bits = 0;
            for (auto b : v.payload_bytes())
                bits = (bits << 8) | std::to_integer<std::uint64_t>(b);
            t.add(bits_token(v.type(), bits));
            return;
        }
        case kind::character:
            t.add("C" + std::to_string(static_cast<unsigned char>(*v.as_char())));
            return;
        case kind::string: t.add("S" + quote(*v.as_string())); return;
        case kind::high_precision: t.add("H" + quote(*v.as_high_precision())); return;
        case kind::array: {
            auto a = *v.as_array();
            t.add(container('[',
                            a.counted() ? std::optional<std::uint64_t>(a.size()) : std::nullopt,
                            a.element_type()));
            for (auto e : a)
                walk(e, t);
            t.add("]");
            return;
        }
        case kind::object: {
            auto o = *v.as_object();
            t.add(container('{',
                            o.counted() ? std::optional<std::uint64_t>(o.size()) : std::nullopt,
                            o.element_type()));
            for (auto [k, e] : o) {
                t.add("K" + quote(k));
                walk(e, t);
            }
            t.add("}");
            return;
        }
    }
}

/** Index a whole input and walk the views. */
inline outcome view_whole(ub::byte_view in, ub::parse_options const& opt = {}) {
    outcome o;
    auto doc = ub::parse_view(in, opt);
    if (!doc) {
        o.error = doc.error().code;
        o.offset = doc.error().offset;
        return o;
    }
    trace_builder t;
    walk(doc->root(), t);
    o.trace = t.str();
    return o;
}

}  // namespace test

#endif  // WEBCPP_UBJSON_TEST_SUPPORT_HPP
