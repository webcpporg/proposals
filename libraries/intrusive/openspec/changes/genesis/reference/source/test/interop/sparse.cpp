// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/sparse.hpp>

#include <intrusive/examples/mssmt/tree.hpp>

#include <algorithm>
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {
using namespace webcpp::intrusive::examples::mssmt;
namespace wi = webcpp::intrusive;

bool parse(std::string const& text, std::span<std::uint8_t> bytes) {
    if (text.size() != bytes.size() * 2) {
        return false;
    }
    auto const* ptr = text.data();
    for (auto& byte : bytes) {
        auto [stop, ec] = std::from_chars(ptr, ptr + 2, byte, 16);
        if (ec != std::errc{} || stop != ptr + 2) {
            return false;
        }
        ptr += 2;
    }
    return true;
}

bool read_anchor(std::string const& where, std::string const& payload, sum& trusted) {
    auto [tail, ec] =
        std::from_chars(payload.data(), payload.data() + payload.size(), trusted.total);
    return parse(where, trusted.digest) && ec == std::errc{} &&
           tail == payload.data() + payload.size();
}

template <class Model>
bool check_proof(Model const& model, key const& address, sum const& trusted,
                 std::string const& payload, bool member, zero_table const& empty,
                 branch const& combine) {
    std::vector<std::uint8_t> packet(payload.size() / 2);
    proof external{};
    proof generated{};
    if (!parse(payload, packet) || !decode(packet, external, empty)) {
        return false;
    }
    if (!(model.prove(address, generated) == member) || generated != external) {
        return false;
    }
    auto canonical = encode(generated, empty);
    if (!canonical || !std::ranges::equal(canonical->bytes(), packet)) {
        return false;
    }
    auto stored = model.at(address);
    if (!stored) {
        return false;
    }
    wi::lsb_path<256> const bits;
    auto const verified =
        member ? wi::verify_sparse_inclusion<256>(trusted, address, *stored, external, bits, empty,
                                                  combine)
               : wi::verify_sparse_absence<256>(trusted, address, external, bits, empty, combine);
    if (!verified || !*verified) {
        return false;
    }
    if (!member) {
        auto unexpected = leaf("occupied", 1);
        if (!unexpected) {
            return false;
        }
        auto rejected = wi::verify_sparse_inclusion<256>(trusted, address, *unexpected, external,
                                                         bits, empty, combine);
        return rejected && !*rejected;
    }
    return true;
}

template <class Model>
bool apply_change(Model& model, std::span<typename Model::frame_type> scratch, key const& address,
                  std::string_view action, std::string const& payload, sum const& empty_leaf) {
    std::uint64_t amount{};
    if (!(std::cin >> amount)) {
        return false;
    }
    if (action == "delete") {
        return model.erase(address, scratch) && model.at(address) == empty_leaf;
    }
    std::vector<std::uint8_t> raw(payload.size() / 2);
    if (payload != "-" && !parse(payload, raw)) {
        return false;
    }
    auto entry = leaf_bytes(raw, amount);
    if (!entry) {
        return false;
    }
    auto before = model.root();
    auto const changed = model.insert_or_assign(address, *entry, scratch);
    if (action == "overflow") {
        return changed.error() == wi::error::overflow && before && model.root() == *before;
    }
    return action == "put" && changed;
}

bool run_case(empty_chain const& table) {
    std::size_t count{};
    std::size_t steps{};
    if (!(std::cin >> count >> steps) || steps == 0 || count > 10000) {
        return false;
    }
    auto limit = wi::sparse_storage_size<256>(count);
    if (!limit) {
        return false;
    }
    std::vector<wi::sparse_slot<sum>> slots(*limit);
    wi::sparse_aos<sum> arena{slots};
    zero_table const empty{&table};
    branch const combine{.values = &table, .version_one = false};
    tree model{arena, empty, combine};
    std::array<tree::frame_type, 257> scratch{};
    sum trusted{};
    bool anchored = false;
    for (std::size_t i = 0; i < steps; ++i) {
        std::string action;
        std::string where;
        std::string payload;
        if (!(std::cin >> action >> where >> payload)) {
            return false;
        }
        if (action == "root") {
            if (!read_anchor(where, payload, trusted) || !(model.root() == trusted)) {
                return false;
            }
            anchored = true;
            continue;
        }
        key address{};
        if (!parse(where, address)) {
            return false;
        }
        if (action == "member" || action == "absent") {
            if (!anchored || !check_proof(model, address, trusted, payload, action == "member",
                                          empty, combine)) {
                return false;
            }
        } else {
            anchored = false;
            if (!apply_change(model, scratch, address, action, payload, table[0])) {
                return false;
            }
        }
    }
    return true;
}

int run_tests() {
    empty_chain table{};
    std::size_t count = 0;
    if (!BOOST_TEST(fill(table).has_value() && (std::cin >> count) && count == 8)) {
        return boost::report_errors();
    }
    for (std::size_t i = 0; i < count; ++i) {
        if (!BOOST_TEST(run_case(table))) {
            return boost::report_errors();
        }
    }
    std::string extra;
    BOOST_TEST(!(std::cin >> extra));
    return boost::report_errors();
}
}  // namespace

int main() {
#ifdef WEBCPP_HAS_EXCEPTIONS
    try {
        return run_tests();
    } catch (...) {
        return std::fputs("Unexpected exception in sparse interoperability test\n", stderr) == EOF
                   ? 3
                   : 1;
    }
#else
    return run_tests();
#endif
}
