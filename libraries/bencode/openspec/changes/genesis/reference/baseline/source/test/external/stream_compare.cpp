// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/basic_parser.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <new>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace bc = webcpp::bencode;

namespace {
using count = std::size_t;
using namespace std::string_literals;
std::ofstream sink;
std::string buffer;
std::uint64_t cases{}, writes{}, finishes{}, pauses{}, completed{}, errors{}, resets{};
std::array<std::uint64_t, 13> events{};
std::array<std::uint64_t, 30> reasons{};
std::array<std::uint64_t, 7> actions{};

void check(bool good) {
    if (!good) {
        std::cerr << "Invariant failed in scenario " << cases << '\n';
        std::exit(3);
    }
}

// Each trace is length-delimited. No hashing, pointers or object padding.
void number(std::uint64_t n) {
    while (n >= 128) {
        buffer.push_back(static_cast<char>(128 | (n & 127)));
        n >>= 7;
    }
    buffer.push_back(static_cast<char>(n));
}

template <class... T>
void record(T... v) {
    (number(static_cast<std::uint64_t>(v)), ...);
}

void bytes(bc::bytes_view v) {
    number(v.size());
    if (!v.empty())
        buffer.append(bc::as_text(v));
}

void error(bc::diagnostic const& d) {
    record(d.code, d.offset.value, d.where, d.consumed, d.total, d.item.value, d.state, d.path_size,
           d.path_truncated, d.cause.value());
    bytes(bc::as_bytes(d.cause.category().name()));
    for (count j = 0; j < d.path_size; ++j)
        number(d.path[j]);
}

struct receiver {
    unsigned style, trigger, calls = 0;

    bc::result<bc::flow> operator()(bc::event const& e) {
        ++events[static_cast<count>(e.type)];
        record(10, e.type, e.begin, e.end, e.payload, e.count, e.nonminimal);
        bytes(e.data);
        ++calls;
        const unsigned action = style == 1         ? 1
                                : style == 2       ? ((calls + trigger) % 3 == 0 ? 2 : 0)
                                : calls == trigger ? style
                                                   : 0;
        ++actions[action];
        number(action);
        switch (action) {
            case 1:
            case 2: return bc::flow::pause;
            case 3: return bc::flow::stop;
            case 4: {
                auto d = bc::fail(bc::errc::sink_error, e.end, bc::stage::handler);
                d.cause = bc::make_error_code(bc::errc::invalid_length);
                return d;
            }
            case 5: throw std::bad_alloc{};
            case 6: throw 1;
            default: return bc::flow::next;
        }
    }
};

void scenario(std::string_view input, bc::parse_options opts, unsigned style, unsigned trigger,
              std::vector<count> const& ends, count frame_count, count key_capacity, bool reset) {
    buffer.clear();
    ++cases;
    auto const original = bc::as_bytes(input);
    auto const& lim = opts.limits;
    record(cases, opts.policy, opts.mode, style, trigger, frame_count, key_capacity, lim.max_depth,
           lim.max_document_size, lim.max_integer_digits, lim.max_string_size,
           lim.max_length_digits, lim.max_tokens, lim.max_key_bytes, lim.max_array_elements,
           lim.max_dictionary_entries);
    bytes(original);
    number(ends.size());
    for (auto end : ends)
        number(end);
    receiver h{style, trigger};
    std::array<bc::parser_frame, 20> frames;
    std::array<std::byte, 256> keys;
    bc::parser_workspace workspace{std::span(frames).first(frame_count),
                                   std::span(keys).first(key_capacity)};
    bc::basic_parser parser(h, opts, workspace);
    count at = 0, steps = 0;
    bool failed = false, prefix_done = false;
    auto drive = [&](count end, bool final) {
        do {
            check(++steps < 32 * (input.size() + 32));
            auto available = end - at;
            record(final ? 11 : 12, at, available);
            if (final)
                ++finishes;
            else
                ++writes;
            auto part = original.subspan(at, available);
            auto r = final ? parser.finish() : parser.write(part);
            if (!r) {
                record(13);
                auto const& d = r.error();
                check(d.consumed <= available && d.total == at + d.consumed);
                error(d);
                ++reasons[static_cast<count>(d.code)];
                ++errors;
                failed = true;
                auto again = parser.finish();
                check(!again);
                record(14);
                error(again.error());
                return;
            }
            record(15, r->status, r->consumed);
            check(r->consumed <= available);
            at += r->consumed;
            if (r->status == bc::parse_status::paused) {
                ++pauses;
                continue;
            }
            if (opts.mode == bc::framing::prefix && r->status == bc::parse_status::item_complete)
                prefix_done = true;
            check(prefix_done || at == end);
            if (final)
                check(r->status == bc::parse_status::item_complete);
            return;
        } while (true);
    };
    for (count end : ends) {
        drive(end, false);
        if (failed || prefix_done)
            break;
    }
    if (!failed && !prefix_done)
        drive(at, true);
    if (!failed)
        ++completed;
    if (reset) {
        ++resets;
        record(16);
        parser.reset();
        h.style = 0;
        h.calls = 0;
        auto a = parser.write(bc::as_bytes("i0e"));
        record(17, bool(a));
        if (a)
            record(a->status, a->consumed);
        else
            error(a.error());
        auto b = parser.finish();
        record(18, bool(b));
        if (b)
            record(b->status, b->consumed);
        else
            error(b.error());
    }
    std::uint32_t size = static_cast<std::uint32_t>(buffer.size());
    sink.write(reinterpret_cast<char const*>(&size), sizeof(size));
    sink.write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
}

std::mt19937 gen(0xbed187u);

unsigned pick(unsigned n) {
    return gen() % n;
}

std::string generate(unsigned i) {
    unsigned n = pick(48);
    std::string digits;
    for (unsigned j = 0; j < n; ++j)
        digits += static_cast<char>('0' + pick(10));
    std::string binary(pick(110), ' ');
    for (char& c : binary)
        c = static_cast<char>(gen());
    std::string blob = std::to_string(binary.size()) + ':' + binary;
    std::string scalar = "i"s + (pick(2) ? "-" : "") + digits + "e";
    switch (i % 12) {
        case 0: return scalar;
        case 1:
            return "i"s + std::array{"-0", "--", "-", "+", "0", "00", "", "e"}[pick(8)] + digits +
                   "e";
        case 2: return "i" + digits + std::array{"-", "x", "+", ":", "0", "--"}[pick(6)] + "3e";
        case 3: return blob;
        case 4: return "0" + blob;
        case 5: return "d1:a" + scalar + "1:b" + blob + "e";
        case 6: return "l" + scalar + blob + "i0ee";
        case 7: return "d" + blob + "i42e1:zi8ee";
        case 8: return std::string(10, 'l') + scalar + std::string(10, 'e');
        case 9: return scalar + blob;
        case 10: return binary;
        default: return "d01:al" + blob + "i-0ee1:ai1ee";
    }
}

void seeded() {
    for (unsigned i = 0; i < 100000; ++i) {
        auto s = generate(i);
        switch (pick(10)) {
            case 0: s.resize(pick(s.size() + 1)); break;
            case 1:
                if (!s.empty())
                    s[pick(s.size())] = static_cast<char>(gen());
                break;
            case 2: s.push_back('e'); break;
            default: break;
        }
        bc::parse_options o{};
        auto& l = o.limits;
        if (pick(2))
            l.max_integer_digits = std::array{0u, 1u, 2u, 3u, 8u, 19u, 20u, 32u, 48u}[pick(9)];
        if (!pick(5))
            l.max_document_size = pick(s.size() + 1);
        if (!pick(7))
            l.max_string_size = pick(100);
        if (!pick(7))
            l.max_length_digits = pick(5);
        if (!pick(9))
            l.max_depth = pick(12);
        if (!pick(9))
            l.max_tokens = pick(9);
        if (!pick(9))
            l.max_key_bytes = pick(32);
        if (!pick(9))
            l.max_array_elements = pick(4);
        if (!pick(9))
            l.max_dictionary_entries = pick(4);
        const auto frames = pick(9) ? 20u : pick(8);
        const auto keys = pick(9) ? 256u : pick(24);
        std::vector<count> ends;
        count at = 0;
        unsigned width = pick(5) ? 1 + pick(23) : 1;
        do {
            if (!pick(5))
                ends.push_back(at);
            at += std::min<count>(s.size() - at, 1 + pick(width));
            ends.push_back(at);
        } while (at < s.size());
        unsigned style = std::array{0u, 1u, 1u, 2u, 2u, 3u, 4u, 5u, 6u}[pick(9)];
        unsigned trigger = 1 + pick(10);
        auto frame = pick(2) ? bc::framing::prefix : bc::framing::document;
        for (auto policy : {bc::parsing_mode::strict, bc::parsing_mode::inspect}) {
            o.policy = policy;
            o.mode = bc::framing::document;
            scenario(s, o, 0, 1, {s.size()}, frames, keys, false);
            o.mode = frame;
            scenario(s, o, style, trigger, ends, frames, keys, i % 32 == 0);
        }
    }
}

void splits() {
    std::vector<std::string> patterns{"",
                                      "i",
                                      "ie",
                                      "i-",
                                      "i-e",
                                      "i-0e",
                                      "i0e",
                                      "i01e",
                                      "i-01e",
                                      "i--1e",
                                      "i++2e",
                                      "i+3e",
                                      "i1-2e",
                                      "i-42e",
                                      "i12xe",
                                      "i1234e",
                                      "i12345678901234567890e",
                                      "i-18446744073709551616e",
                                      "i12\0ee"s,
                                      "li1ei-2ee",
                                      "i3ei4e",
                                      "03:abc",
                                      "d1:a03:abce",
                                      "d1:ai1e1:ai2ee",
                                      "d1:bi1e1:ai2ee",
                                      "5:a\0b\xffz"s,
                                      "4:abc"};
    for (auto const& s : patterns)
        for (count cut = 0; cut <= s.size(); ++cut)
            for (auto policy : {bc::parsing_mode::strict, bc::parsing_mode::inspect})
                for (auto mode : {bc::framing::document, bc::framing::prefix})
                    for (unsigned limit : {0u, 1u, 2u, 3u, 4u, 19u, 20u, 21u, 4096u})
                        for (unsigned style : {0u, 1u}) {
                            bc::parse_options o{};
                            o.mode = mode;
                            o.policy = policy;
                            o.limits.max_integer_digits = limit;
                            scenario(s, o, style, 1, {cut, cut, s.size()}, 20, 256, false);
                        }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    sink.open(argv[1], std::ios::binary);
    check(bool(sink));
    seeded();
    std::cout << "seeded_scenarios " << cases << '\n';
    splits();
    sink.close();
    check(bool(sink));
    std::cout << "scenarios " << cases << "\nwrites " << writes << "\nfinishes " << finishes
              << "\npauses " << pauses << "\ncompleted " << completed << "\nerrors " << errors
              << "\nresets " << resets << '\n';
    for (count i = 0; i < events.size(); ++i)
        std::cout << "event_" << i << ' ' << events[i] << '\n';
    for (count i = 0; i < actions.size(); ++i)
        std::cout << "action_" << i << ' ' << actions[i] << '\n';
    for (count i = 0; i < reasons.size(); ++i)
        if (reasons[i])
            std::cout << "errc_" << i << ' ' << reasons[i] << '\n';
}
