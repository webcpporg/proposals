// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <webcpp/bencode/views.hpp>

namespace bc = webcpp::bencode;

bool agree(bc::result<bc::progress> const& event, bc::result<bc::views::document_view> const& index,
           bc::bytes_view source) {
    if (event.has_value() != index.has_value())
        return false;
    if (index) {
        auto root = index->root().encoded_bytes();
        return event->status == bc::parse_status::item_complete &&
               event->consumed == source.size() && root.size() == source.size() &&
               root.data() == source.data();
    }
    auto const& a = index.error();
    auto const& b = event.error();
    return a.code == b.code && a.offset == b.offset && a.where == b.where &&
           a.consumed == b.consumed && a.total == b.total && a.item == b.item &&
           a.state == b.state && a.cause == b.cause && a.path == b.path &&
           a.path_size == b.path_size && a.path_truncated == b.path_truncated;
}

int main() {
    std::mt19937 rng{12345};
    std::array<bc::views::index_record, 64> slots{};
    std::string base[] = {"i0e",
                          "i-1234567890123e",
                          "li4e3:x0:e",
                          "d1:ai-1e1:b0:e",
                          "d01:a03:abce",
                          "12:1234567890ee",
                          std::string(18, 'l') + "i2345e" + std::string(18, 'e')};
    std::string replacements = "0123456789:-idelxyz";
    std::size_t valid{}, inspections{};
    for (int trial = 0; trial < 200000; ++trial) {
        auto text = base[rng() % std::size(base)];
        auto mutation = rng() % 4;
        if (mutation == 1)
            text.resize(rng() % (text.size() + 1));
        if (mutation == 2)
            text[rng() % text.size()] = replacements[rng() % replacements.size()];
        if (mutation == 3)
            text.insert(text.begin() + rng() % (text.size() + 1),
                        replacements[rng() % replacements.size()]);
        auto in = bc::as_bytes(text);
        bc::parse_options opt;
        if (rng() % 2)
            opt.policy = bc::parsing_mode::inspect;
        if (rng() % 2)
            opt.limits.max_document_size = rng() % (text.size() + 1);
        if (rng() % 2)
            opt.limits.max_integer_digits = rng() % 10;
        if (rng() % 2)
            opt.limits.max_length_digits = rng() % 3;
        if (rng() % 2)
            opt.limits.max_string_size = rng() % 12;
        if (rng() % 2)
            opt.limits.max_tokens = rng() % 10;
        if (rng() % 2)
            opt.limits.max_depth = rng() % 22;
        auto discard = [](bc::event const&) -> bc::result<bc::flow> { return bc::flow::next; };
        auto evt = bc::read_all(discard, in, opt);
        bool inspect = opt.policy == bc::parsing_mode::inspect;
        auto fixed = inspect ? bc::views::inspect_view(in, slots, opt)
                             : bc::views::parse_view(in, slots, opt);
        auto grow = inspect ? bc::views::inspect_view(in, opt) : bc::views::parse_view(in, opt);
        if (!agree(evt, fixed, in) || !agree(evt, grow, in) ||
            (fixed && (fixed->token_count() != grow->token_count() ||
                       fixed->root().first_noncanonical() != grow->root().first_noncanonical()))) {
            std::cerr << "Mismatch at case " << trial << '\n';
            return EXIT_FAILURE;
        }
        valid += evt.has_value();
        inspections += inspect;
    }
    std::cout << "200000 paired fixed/dynamic checks passed, " << valid << " accepted, "
              << inspections << " inspection cases\n";
}
