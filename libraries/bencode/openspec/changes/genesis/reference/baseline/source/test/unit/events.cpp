// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/validate.hpp>
#include <webcpp/bencode/views.hpp>

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/throw_exception.hpp>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace bc = webcpp::bencode;
using ek = bc::event_kind;
using namespace std::literals;

namespace {

auto input(std::string_view text) {
    return std::as_bytes(std::span(text));
}

struct trace {
    std::vector<ek> actions;
    std::string integers;
    std::string payload;
    std::string keys;
    std::size_t irregular{};
    bool pause{};

    bc::result<bc::flow> operator()(bc::event const& e) {
        BOOST_TEST(e.begin <= e.end);
        if (e.type != ek::integer_part && e.type != ek::bytes_part)
            actions.push_back(e.type);
        if (e.nonminimal && (e.type == ek::bytes_begin || e.type == ek::key))
            ++irregular;
        if (!e.data.empty()) {
            auto& dst = e.type == ek::integer_part ? integers : e.type == ek::key ? keys : payload;
            dst.append(reinterpret_cast<char const*>(e.data.data()), e.data.size());
        }
        return pause ? bc::flow::pause : bc::flow::next;
    }
};

void canonical_cases() {
    for (std::string_view s :
         {"i0e", "i-1e", "i18446744073709551616e", "i-9223372036854775809e", "0:", "10:01234:67ee",
          "le", "de", "d0:i0ee", "ld1:xleee", "d2:aai0e1:bi0ee", "d1:ai1e2:aai2ee",
          "d1:\x7fi1e1:\x80i2e1:\xff"
          "i3ee"})
        BOOST_TEST(bc::validate_canonical(input(s)).has_value());
    BOOST_TEST(bc::validate_canonical(input("d1:\0i1e2:\0\xff"
                                            "i2ee"sv))
                   .has_value());

    for (std::string_view s : {"",
                               "e",
                               "e0:",
                               "l",
                               "d",
                               "di0e0:e",
                               "d1:ae",
                               "d1:a",
                               "d1:a0:1:a0:e",
                               "d1:b0:1:a0:e",
                               "d2:aa0:1:a0:e",
                               "i",
                               "i-",
                               "ie",
                               "i-e",
                               "i00e",
                               "i03e",
                               "i-0e",
                               "i-01e",
                               "i+42e",
                               "i1.2e",
                               "i 0e",
                               "i42",
                               "1",
                               "1:",
                               "0",
                               "03:abc",
                               "18446744073709551616:",
                               "2:x",
                               "-2:xx",
                               "i0e ",
                               "i0e0:",
                               "de\n",
                               " le"})
        BOOST_TEST(!bc::validate_canonical(input(s)));
}

void fragments() {
    auto wire = "d1:ali-12e0:10:e\0abcdefghdeee"sv;
    std::vector<ek> const expected{ek::document_begin, ek::dictionary_begin, ek::key,
                                   ek::array_begin,     ek::integer_begin,    ek::integer_end,
                                   ek::bytes_begin,    ek::bytes_end,        ek::bytes_begin,
                                   ek::bytes_end,      ek::dictionary_begin, ek::dictionary_end,
                                   ek::array_end,       ek::dictionary_end,   ek::document_end};
    for (bool pause : {false, true}) {
        for (std::size_t cut = 0; cut <= wire.size(); ++cut) {
            trace events;
            events.pause = pause;
            bc::basic_parser parser(events);
            auto feed = [&](std::string_view part) {
                for (std::size_t n = 0; n < 100; ++n) {
                    auto r = parser.write(input(part));
                    BOOST_TEST(r.has_value());
                    if (!r)
                        return;
                    BOOST_TEST(r->consumed <= part.size());
                    if (r->consumed > part.size())
                        return;
                    part.remove_prefix(r->consumed);
                    if (r->status != bc::parse_status::paused) {
                        BOOST_TEST(part.empty());
                        return;
                    }
                }
                BOOST_ERROR("No progress after resuming");
            };
            feed(wire.substr(0, cut));
            feed({});
            feed(wire.substr(cut));
            auto end = parser.finish();
            BOOST_TEST(end && end->status == bc::parse_status::item_complete);
            BOOST_TEST(events.actions == expected);
            BOOST_TEST(events.integers == "-12");
            BOOST_TEST(events.keys == "a");
            BOOST_TEST(events.payload == "e\0abcdefgh"sv);
        }
    }
}

void failures() {
    struct invalid {
        std::string_view text;
        bc::errc code;
        std::size_t offset;
    };
    using enum bc::errc;
    for (auto ex :
         {invalid{"", incomplete_document, 0}, invalid{"-2:xx", invalid_token, 0},
          invalid{"i-", incomplete_document, 2}, invalid{"li2e", incomplete_document, 4},
          invalid{"li2xe", invalid_integer, 3}, invalid{"3:xy", incomplete_string, 4},
          invalid{"dle", invalid_dictionary_key, 1}, invalid{"d1:ae", invalid_dictionary_key, 4},
          invalid{"d1:a0:1:a0:e", duplicate_dictionary_key, 6},
          invalid{"d1:b0:1:a0:e", unordered_dictionary_keys, 6}, invalid{"i0eX", trailing_data, 3},
          invalid{"i03e", invalid_integer, 2}, invalid{"i-0e", invalid_integer, 2},
          invalid{"i+3e", invalid_integer, 1}, invalid{"03:abc", non_canonical_encoding, 0},
          invalid{"3e", invalid_string_length, 1}}) {
        for (std::size_t cut = 0; cut <= ex.text.size(); ++cut) {
            trace events;
            bc::basic_parser reader(events);
            auto r = reader.write(input(ex.text.substr(0, cut)));
            if (r)
                r = reader.write(input(ex.text.substr(cut)));
            if (r)
                r = reader.finish();
            BOOST_TEST(!r);
            if (!r) {
                BOOST_TEST(r.error().code == ex.code);
                BOOST_TEST_EQ(r.error().offset.value, ex.offset);
                auto sticky = reader.write(input("de"));
                BOOST_TEST(!sticky && sticky.error().code == ex.code);
                BOOST_TEST(!sticky && sticky.error().total == r.error().total);
            }
            reader.reset();
            BOOST_TEST(reader.write(input("de")));
            BOOST_TEST(reader.finish());
        }
    }
}

void framing_and_policy() {
    using bc::parse_status::item_complete;
    trace events;
    auto doc = bc::read_all(events, input("li-12e3:aebeX"));
    BOOST_TEST(!doc && doc.error().code == bc::errc::trailing_data);
    BOOST_TEST(!doc && doc.error().offset.value == 12 && doc.error().consumed == 12);
    bc::parse_options opts;
    opts.mode = bc::framing::prefix;
    opts.limits.max_document_size = 12;
    auto prefix = bc::read_all(events, input("li-12e3:aebeX"), opts);
    BOOST_TEST(prefix && prefix->status == item_complete && prefix->consumed == 12);

    opts = {};
    opts.policy = bc::parsing_mode::inspect;
    BOOST_TEST(bc::read_all(events, input("d01:a00:e"), opts));
    BOOST_TEST_EQ(events.irregular, 2u);
    for (auto s : {"i03e", "i-0e", "d01:a0:1:a0:e", "d01:b0:1:a0:e"})
        BOOST_TEST(!bc::read_all(events, input(s), opts));

    trace paused;
    paused.pause = true;
    bc::basic_parser reader(paused);
    auto r = reader.write(input("0:"));
    BOOST_TEST(r && r->consumed == 0 && r->status == bc::parse_status::paused);
    r = reader.write(input("0:"));
    BOOST_TEST(r && r->consumed == 2 && r->status == bc::parse_status::paused);
    r = reader.finish();
    BOOST_TEST(r && r->consumed == 0 && r->status == bc::parse_status::paused);
    r = reader.finish();
    BOOST_TEST(r && r->consumed == 0 && r->status == bc::parse_status::paused);
    r = reader.finish();
    BOOST_TEST(r && r->status == item_complete);
    BOOST_TEST_EQ(paused.actions.size(), 4u);
}

void bounds() {
    bc::limits l;
    auto test = [&](std::string_view ok, std::string_view bad, bc::errc code) {
        BOOST_TEST(bc::validate_canonical(input(ok), l));
        auto r = bc::validate_canonical(input(bad), l);
        BOOST_TEST(!r && r.error().code == code);
        l = {};
    };
    using enum bc::errc;
    l.max_depth = 1;
    test("li1ee", "ldee", depth_limit_exceeded);
    l.max_document_size = 3;
    test("i1e", "i11e", size_limit_exceeded);
    l.max_string_size = 1;
    test("1:a", "2:ab", size_limit_exceeded);
    l.max_integer_digits = 2;
    test("i-99e", "i100e", digit_limit_exceeded);
    l.max_length_digits = 1;
    test("0:", "10:0123456789", digit_limit_exceeded);
    l.max_array_elements = 1;
    test("llee", "lledee", element_limit_exceeded);
    l.max_dictionary_entries = 1;
    test("d0:0:e", "d0:0:1:a0:e", element_limit_exceeded);
    l.max_tokens = 2;
    test("llee", "d0:0:e", token_limit_exceeded);
    l.max_string_size = (std::numeric_limits<std::size_t>::max)();
    BOOST_TEST(!bc::validate_canonical(input("18446744073709551616:"), l));

    std::array<bc::parser_frame, 2> frames{};
    std::array<std::byte, 3> keybuf{};
    trace t;
    bc::basic_parser reader(t, {}, {frames, keybuf});
    for (char c : "d1:ad1:x0:1:y0:e1:b0:e"sv) {
        auto p = reader.write(input({&c, 1}));
        BOOST_TEST(p && p->consumed == 1);
        c = 'Z';
    }
    BOOST_TEST(reader.finish());
    BOOST_TEST(t.keys == "axyb");
    reader.reset();
    auto full = reader.write(input("d2:aa0:2:ab0:e"));
    BOOST_TEST(!full && full.error().code == workspace_exhausted);
    reader.reset();
    auto stack = reader.write(input("llleee"));
    BOOST_TEST(!stack && stack.error().code == workspace_exhausted);
    BOOST_TEST(bc::read_all(t, input("d2:aa0:2:ab0:e"), {}, {frames, {}}));

    bc::parse_options opts;
    opts.limits.max_key_bytes = 2;
    bc::basic_parser limited(t, opts);
    auto too_many = limited.write(input("d1:ad1:x0:1:y0:ee"));
    BOOST_TEST(!too_many && too_many.error().code == size_limit_exceeded);
}

void source_coordinates() {
    auto source = input("d01:ali-42e03:xyeee"sv);
    bc::parse_options opts;
    opts.policy = bc::parsing_mode::inspect;
    std::size_t calls{};
    auto verify = [&](bc::event const& e) -> bc::result<bc::flow> {
        ++calls;
        if (e.type == ek::key) {
            BOOST_TEST(e.nonminimal && e.begin == 1 && e.payload == 4 && e.end == 5);
            BOOST_TEST(e.data.data() == source.data() + 4);
        } else if (e.type == ek::integer_part) {
            BOOST_TEST(e.begin == 6 && e.payload == 7 && e.end == 10);
            BOOST_TEST(e.data.data() == source.data() + 7);
        } else if (e.type == ek::bytes_part) {
            BOOST_TEST(e.begin == 11 && e.payload == 14 && e.end == 17);
            BOOST_TEST(e.data.data() == source.data() + 14);
            BOOST_TEST_EQ(e.count, 3u);
        } else if (e.type == ek::array_end) {
            BOOST_TEST(e.begin == 5 && e.end == 18 && e.count == 2);
        } else if (e.type == ek::dictionary_end) {
            BOOST_TEST(e.begin == 0 && e.end == 19 && e.count == 1);
        }
        return bc::flow::next;
    };
    auto complete = bc::read_all(verify, source, opts);
    BOOST_TEST(complete && complete->consumed == source.size());
    BOOST_TEST_EQ(calls, 13u);

    std::string const nested = std::string(80, 'l') + std::string(80, 'e');
    bc::limits lim;
    lim.max_depth = 80;
    auto depth = bc::validate_canonical(input(nested), lim);
    BOOST_TEST(!depth && depth.error().code == bc::errc::workspace_exhausted);
    BOOST_TEST(!depth && depth.error().offset.value == 64 && depth.error().path_truncated);
    std::array<bc::parser_frame, 80> frames{};
    BOOST_TEST(bc::validate_canonical(input(nested), lim, {frames, {}}));
}

void disposable_fragments() {
    std::string binary;
    for (std::size_t i = 0; i < 256; ++i)
        binary += static_cast<char>(i);
    auto const doc = "d0:256:" + binary + "1:ale3:abcdee";
    for (std::size_t width : {1u, 2u, 3u, 7u, 29u, 129u}) {
        trace t;
        bc::basic_parser p(t);
        for (std::size_t start = 0; start < doc.size(); start += width) {
            auto tmp = doc.substr(start, width);
            auto step = p.write(input(tmp));
            BOOST_TEST(step && step->consumed == tmp.size());
            tmp.assign(tmp.size(), '!');
            BOOST_TEST(p.write({}));
        }
        BOOST_TEST(p.finish());
        BOOST_TEST(t.keys == "aabc");
        BOOST_TEST(t.payload == binary);
    }
}

// Use the full event consumer as an independent observation of the same wire grammar.
void indexed_scalar_parity() {
    auto compare = [](std::string_view wire, bc::parse_options opts) {
        trace events;
        auto source = input(wire);
        auto read = bc::read_all(events, source, opts);
        auto view = opts.policy == bc::parsing_mode::strict ? bc::views::parse_view(source, opts)
                                                            : bc::views::inspect_view(source, opts);
        if (!BOOST_TEST(read.has_value() == view.has_value()))
            return;
        if (read) {
            BOOST_TEST(read->status == bc::parse_status::item_complete);
            BOOST_TEST_EQ(read->consumed, wire.size());
            BOOST_TEST(view->root().is_canonical() == (events.irregular == 0));
            BOOST_TEST(bc::as_text(view->root().encoded_bytes()) == wire);
            return;
        }
        auto const& a = read.error();
        auto const& b = view.error();
        BOOST_TEST(a.code == b.code && a.where == b.where && a.cause == b.cause);
        BOOST_TEST(a.offset == b.offset && a.item == b.item && a.state == b.state);
        BOOST_TEST(a.consumed == b.consumed && a.total == b.total);
        BOOST_TEST(a.path_size == b.path_size && a.path_truncated == b.path_truncated &&
                   a.path == b.path);
    };
    for (auto mode : {bc::parsing_mode::strict, bc::parsing_mode::inspect}) {
        bc::parse_options opts;
        opts.policy = mode;
        for (auto wire :
             {"d0:0:1:ali-42e10:e\0abcdefghee"sv, "d1:bi12e1:a0:e"sv, "d01:a00:1:a0:e"sv,
              "d01:al03:abci0eee"sv, "0:"sv, "ie"sv, "i--1e"sv, "i-0e"sv, "i-01e"sv, "i1ee"sv,
              "i1xe"sv, "i-12e"sv, "i03e"sv, "2:x"sv, "13x"sv, "1:xe"sv}) {
            for (std::size_t cut = 0; cut <= wire.size(); ++cut) {
                compare(wire.substr(0, cut), opts);
                auto limited = opts;
                limited.limits.max_document_size = cut;
                compare(wire, limited);
            }
        }
        for (std::size_t budget = 0; budget <= 5; ++budget) {
            auto limited = opts;
            limited.limits.max_integer_digits = budget;
            compare("li-1234ee", limited);
            limited.limits.max_length_digits = budget;
            compare("li1e0003:abce", limited);
            limited.limits.max_string_size = budget;
            compare("d1:a3:abce", limited);
            limited.limits.max_tokens = budget;
            compare("d1:a0:1:bi9ee", limited);
        }
        compare(std::string(64, 'l') + "i-12e" + std::string(64, 'e'), opts);
        compare(std::string(64, 'l') + "i-0e" + std::string(64, 'e'), opts);
        compare(std::string(65, 'l') + "0:" + std::string(65, 'e'), opts);
        for (std::size_t n : {0, 1, 9, 10, 11, 99, 100, 999, 1000}) {
            std::string const data = std::to_string(n) + ":" + std::string(n, '\0');
            compare(data, opts);
            compare("d" + data + "i-99ee", opts);
            compare("l" + data + "i0e0:e", opts);
            auto bounded = opts;
            bounded.limits.max_string_size = n;
            compare(data, bounded);
            if (n) {
                bounded.limits.max_string_size = n - 1;
                compare(data, bounded);
            }
            bounded = opts;
            bounded.limits.max_length_digits = std::to_string(n).size() - 1;
            compare(data, bounded);
        }
        for (auto wire :
             {"d1:\x7f"
              "0:1:\x80"
              "0:e"sv,
              "d0:0:0:i1ee"sv, "d1:b0:1:a0:e"sv, "i987654321012345678901234567890e"sv}) {
            compare(wire, opts);
            for (std::size_t i = 0; i <= wire.size(); ++i) {
                auto bounded = opts;
                bounded.limits.max_integer_digits = i;
                compare(wire, bounded);
            }
        }
        opts.limits.max_string_size = (std::numeric_limits<std::size_t>::max)();
        compare("18446744073709551616:", opts);
    }
}

void callbacks() {
    auto refuse = [](bc::event const& e) -> bc::result<bc::flow> {
        if (e.type == ek::key)
            return bc::fail(bc::errc::handler_error, e.begin, bc::stage::handler);
        return bc::flow::next;
    };
    bc::basic_parser reader(refuse);
    BOOST_TEST(reader.write(input("d1:")));
    auto r = reader.write(input("ai0ee"));
    BOOST_TEST(!r && r.error().code == bc::errc::handler_error);
    BOOST_TEST(!r && r.error().consumed == 1 && r.error().total == 4);
    BOOST_TEST(!reader.finish());
    auto cause = [](bc::event const& e) -> bc::result<bc::flow> {
        auto d = bc::fail(bc::errc::handler_error, e.begin, bc::stage::handler);
        d.cause = boost::system::errc::make_error_code(boost::system::errc::permission_denied);
        return d;
    };
    auto err = bc::read_all(cause, input("de"));
    BOOST_TEST(!err && err.error().cause == boost::system::errc::permission_denied);

    struct reenter {
        void* owner{};

        bc::result<bc::flow> operator()(bc::event const&) {
            auto* current = static_cast<bc::basic_parser<reenter>*>(owner);
            auto nested = current->write({});
            BOOST_TEST(!nested && nested.error().code == bc::errc::invalid_state);
            return bc::flow::next;
        }
    };

    reenter callback;
    bc::basic_parser outer(callback);
    callback.owner = &outer;
    BOOST_TEST(!outer.write(input("le")));
    BOOST_TEST(!outer.finish());
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    auto out_of_memory = [](bc::event const&) -> bc::result<bc::flow> {
        boost::throw_exception(std::bad_alloc{});
    };
    auto unknown = [](bc::event const&) -> bc::result<bc::flow> {
        boost::throw_exception(std::runtime_error("stop"));
    };
    auto failure = bc::read_all(out_of_memory, input("le"));
    BOOST_TEST(!failure && failure.error().code == bc::errc::allocation_failure);
    failure = bc::read_all(unknown, input("le"));
    BOOST_TEST(!failure && failure.error().code == bc::errc::handler_error);
#endif
    auto halt = [](bc::event const&) -> bc::result<bc::flow> { return bc::flow::stop; };
    BOOST_TEST(!bc::read_all(halt, input("le")));
}

}  // namespace

int main() {
    canonical_cases();
    fragments();
    failures();
    framing_and_policy();
    bounds();
    source_coordinates();
    disposable_fragments();
    indexed_scalar_parity();
    callbacks();
    return boost::report_errors();
}
