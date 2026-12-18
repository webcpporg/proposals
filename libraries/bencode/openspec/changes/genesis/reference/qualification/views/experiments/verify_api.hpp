// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_STUDY_VERIFY_API_HPP
#define WEBCPP_BENCODE_STUDY_VERIFY_API_HPP

#include <iostream>
#include "cases.hpp"

namespace study {
inline void check(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error(std::string(what));
}

struct facts {
    size tokens, containers;
    u64 hash;
};

inline facts audit(input const& c, std::vector<operation> const& ops) {
    trace expected;
    auto const p = c.wire.data();
    auto const n = c.wire.size();
    auto hash = ops.front().inspect(p, n, expected);
    check(hash && !expected.empty(), c.name);
    size containers = 0;
    for (auto [t, a, b, body, len, children] : expected) {
        check(b > a && b <= n && body + len <= b, "offset");
        if (t == unsigned(tag::object) || t == unsigned(tag::array))
            ++containers;
    }
    for (auto op : ops) {
        trace actual;
        auto got = op.inspect(p, n, actual);
        if (got != hash || actual != expected) {
            std::cerr << c.name << " " << op.name << ": trace lengths " << expected.size() << " "
                      << actual.size() << "\n";
            for (size i = 0; i < actual.size() && i < expected.size(); ++i) {
                if (expected[i] == actual[i])
                    continue;
                for (auto x : expected[i])
                    std::cerr << x << ' ';
                std::cerr << "vs ";
                for (auto x : actual[i])
                    std::cerr << x << ' ';
                std::cerr << '\n';
                break;
            }
            throw std::runtime_error("navigation mismatch");
        }
        check(op.build(p, n) == n && op.total(p, n) == hash && op.prepare(p, n) == n &&
                  op.walk(p, n) == hash,
              op.name);
        op.clear();
    }
    return {expected.size(), containers, hash};
}

inline void acceptance(std::vector<operation> const& ops) {
    std::cout << "check,expected_signed";
    for (auto op : ops)
        std::cout << ',' << op.name;
    std::cout << '\n';
    auto test = [&](std::string label, std::string s, bool wanted, bool soft_only = false) {
        std::cout << label << ',' << wanted;
        for (auto op : ops) {
            bool got = op.build(s.data(), s.size()) != 0;
            std::cout << ',' << got;
            if (got != (wanted || (op.name == "lt_soft" && soft_only))) {
                std::cerr << label << " " << op.name << '\n';
                throw std::runtime_error("unexpected acceptance");
            }
        }
        std::cout << '\n';
    };
    test("empty_input", "", false);
    test("zero", "i0e", true);
    test("negative", "i-1e", true);
    test("negative_zero", "i-0e", false, true);
    test("leading_zero", "i01e", false);
    test("negative_leading_zero", "i-01e", false, true);
    test("nested_negative_zero", "d1:ali-0eee", false, true);
    test("binary_decoy", "d3:i-04:i-0ee", true);
    test("nonminimal_length", "03:abc", false);
    test("unordered", "d1:bi1e1:ai2ee", false);
    test("duplicate", "d1:ai1e1:ai2ee", false);
    test("binary_keys", std::string("d1:\0i1e1:\xffi2ee", 14), true);
    test("prefix_keys", "d1:ai1e2:aai2ee", true);
    test("truncated", "4:abc", false);
    test("trailing", "i1ejunk", false);
    test("malformed_dictionary", "d1:ae", false);
    test("nested_empty", "ldeledelee", true);
    test("digits20", "i18446744073709551616e", true);
    test("digits21", "i123456789012345678901e", false);
    test("depth64", std::string(64, 'l') + std::string(64, 'e'), true);
    test("depth65", std::string(65, 'l') + std::string(65, 'e'), false);
    test("wire_limit", "524281:" + std::string(524281, 'x'), true);
    test("wire_limit_plus_one", "524282:" + std::string(524282, 'x'), false);
}
}  // namespace study

#endif  // WEBCPP_BENCODE_STUDY_VERIFY_API_HPP
