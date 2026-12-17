// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/conversion.hpp>
#include <webcpp/bencode/parse.hpp>
#include <webcpp/bencode/serialize.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

// tag::program[]
namespace bc = webcpp::bencode;

struct ping_request {
    std::array<std::byte, 20> node_id{};
    std::string transaction_id;
};

template <>
struct bc::value_traits<ping_request> {
    static bc::result<bc::value> from(ping_request const& ping, bc::conversion_context const&) {
        auto id = bc::value_from(ping.node_id);
        if (!id) {
            return id.error();
        }
        bc::dictionary args;
        auto inserted = args.insert(bc::byte_string{"id"}, std::move(*id));
        if (!inserted) {
            return inserted.error();
        }

        bc::dictionary fields;
        auto add = [&](std::string_view key, bc::value data) {
            return fields.insert(bc::byte_string{key}, std::move(data));
        };
        auto a = add("a", bc::value{std::move(args)});
        if (!a) {
            return a.error();
        }
        auto q = add("q", bc::value{"ping"});
        if (!q) {
            return q.error();
        }
        auto t = add("t", bc::value{std::string_view{ping.transaction_id}});
        if (!t) {
            return t.error();
        }
        auto y = add("y", bc::value{"q"});
        if (!y) {
            return y.error();
        }
        return bc::value{std::move(fields)};
    }

    static bc::result<ping_request> read(bc::value const& input, bc::conversion_context const&) {
        auto fields = input.try_as_dictionary();
        if (!fields) {
            return fields.error();
        }
        auto q = fields->at("q");
        auto y = fields->at("y");
        auto a = fields->at("a");
        auto t = fields->at("t");
        if (!q || *q != bc::value{"ping"} || !y || *y != bc::value{"q"} || !a ||
            !a->is_dictionary() || !t) {
            return bc::fail(bc::errc::conversion_failed, 0, bc::stage::convert);
        }
        auto node = a->if_dictionary()->at("id");
        if (!node) {
            return node.error();
        }

        // Reading into the fixed array also checks the protocol's ID length.
        auto id = bc::value_to<std::array<std::byte, 20>>(*node);
        if (!id) {
            return id.error();
        }
        auto transaction = bc::value_to<std::string>(*t);
        if (!transaction) {
            return transaction.error();
        }
        return ping_request{*id, std::move(*transaction)};
    }
};

int main() {
    ping_request ping{{}, std::string{"\0a", 2}};
    ping.node_id.back() = std::byte{0xff};
    auto document = bc::value_from(ping);
    if (!document) {
        return 1;
    }
    auto wire = bc::serialize(*document);
    if (!wire) {
        return 1;
    }
    auto decoded = bc::parse(*wire);
    if (!decoded) {
        return 1;
    }
    auto restored = bc::value_to<ping_request>(*decoded);
    if (!restored || restored->node_id != ping.node_id ||
        restored->transaction_id != ping.transaction_id) {
        return 1;
    }
    std::cout << "Restored ping with " << restored->transaction_id.size() << " transaction bytes\n";
    return 0;
}

// end::program[]
