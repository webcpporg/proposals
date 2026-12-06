// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)
#include <algorithm>
#include <boost/core/lightweight_test.hpp>
#include <optional>
#include <vector>
#include <webcpp/cbor/adapters/boost_json.hpp>
#include <webcpp/cbor/adapters/document.hpp>
#include <webcpp/cbor/config.hpp>
#include <webcpp/cbor/view.hpp>
#include "corpus_data.hpp"
#include "test_trace.hpp"

namespace cbor = webcpp::cbor;

/** Stores pending test traversal work outside the constrained WebAssembly call stack. */
struct view_step {
    std::optional<cbor::views::item_view> item;
    char close = 0;
};

/** Visits one public lazy descriptor without calling the event parser. */
bool view_trace_node(cbor::views::item_view const& item, corpus::trace& out,
                     std::vector<view_step>& pending) {
    for (auto tag : item.tags())
        out.value += "tag:" + std::to_string(tag) + ";";
    switch (item.type()) {
        case cbor::kind::unsigned_integer:
        case cbor::kind::negative_integer: {
            auto value = item.as_integer();
            if (!BOOST_TEST(value.has_value()))
                return false;
            out.value += (value->negative ? "n:" : "u:") + std::to_string(value->argument) + ";";
            return true;
        }
        case cbor::kind::floating_point: {
            auto value = item.as_float_bits();
            if (!BOOST_TEST(value.has_value()))
                return false;
            out(cbor::event_view(cbor::event_kind::floating_point, {}, *value));
            return true;
        }
        case cbor::kind::boolean: {
            auto value = item.as_bool();
            if (!BOOST_TEST(value.has_value()))
                return false;
            out.value += *value ? "true;" : "false;";
            return true;
        }
        case cbor::kind::null: out.value += "null;"; return true;
        case cbor::kind::undefined: out.value += "undefined;"; return true;
        case cbor::kind::simple: {
            auto value = item.as_simple();
            if (!BOOST_TEST(value.has_value()))
                return false;
            out.value += "simple:" + std::to_string(*value) + ";";
            return true;
        }
        case cbor::kind::text_string: {
            auto text = item.as_text();
            if (!BOOST_TEST(text.has_value()))
                return false;
            out.value += "s:";
            for (auto chunk : text->chunks()) {
                if (!BOOST_TEST(chunk.has_value()))
                    return false;
                out.hex({reinterpret_cast<std::uint8_t const*>(chunk->data()), chunk->size()});
            }
            out.value += ";";
            return true;
        }
        case cbor::kind::byte_string: {
            auto bytes = item.as_bytes();
            if (!BOOST_TEST(bytes.has_value()))
                return false;
            out.value += "b:";
            for (auto chunk : bytes->chunks()) {
                if (!BOOST_TEST(chunk.has_value()))
                    return false;
                out.hex(*chunk);
            }
            out.value += ";";
            return true;
        }
        case cbor::kind::array: {
            auto array = item.as_array();
            if (!BOOST_TEST(array.has_value()))
                return false;
            out.value += "a[";
            pending.push_back({{}, ']'});
            const auto first = pending.size();
            for (auto child : *array) {
                if (!BOOST_TEST(child.has_value()))
                    return false;
                pending.push_back({*child});
            }
            std::reverse(pending.begin() + static_cast<std::ptrdiff_t>(first), pending.end());
            return true;
        }
        case cbor::kind::map: {
            auto map = item.as_map();
            if (!BOOST_TEST(map.has_value()))
                return false;
            out.value += "m{";
            pending.push_back({{}, '}'});
            const auto first = pending.size();
            for (auto entry : *map) {
                if (!BOOST_TEST(entry.has_value()))
                    return false;
                pending.push_back({entry->key});
                pending.push_back({entry->value});
            }
            std::reverse(pending.begin() + static_cast<std::ptrdiff_t>(first), pending.end());
            return true;
        }
    }
    return false;
}

/** Walks descriptors iteratively with test-owned dynamic storage. */
bool view_trace(cbor::views::item_view const& item, corpus::trace& out) {
    std::vector<view_step> pending{{item}};
    while (!pending.empty()) {
        auto next = pending.back();
        pending.pop_back();
        if (next.item) {
            if (!view_trace_node(*next.item, out, pending))
                return false;
        } else {
            out.value += next.close;
        }
    }
    return true;
}

/** Visits common-domain JSON fields without re-encoding them through the CBOR writer. */
void json_trace(boost::json::value const& value, corpus::trace& out) {
    if (value.is_null())
        out.value += "null;";
    else if (value.is_bool())
        out.value += value.as_bool() ? "true;" : "false;";
    else if (value.is_uint64())
        out.value += "u:" + std::to_string(value.as_uint64()) + ";";
    else if (value.is_int64()) {
        const auto number = value.as_int64();
        out.value += number < 0
                         ? "n:" + std::to_string(static_cast<std::uint64_t>(-(number + 1))) + ";"
                         : "u:" + std::to_string(number) + ";";
    } else if (value.is_string()) {
        out.value += "s:";
        auto const& text = value.as_string();
        out.hex({reinterpret_cast<std::uint8_t const*>(text.data()), text.size()});
        out.value += ";";
    } else if (value.is_array()) {
        out.value += "a[";
        for (auto const& child : value.as_array())
            json_trace(child, out);
        out.value += "]";
    } else if (value.is_object()) {
        out.value += "m{";
        for (auto const& entry : value.as_object()) {
            auto key = entry.key();
            out.value += "s:";
            out.hex({reinterpret_cast<std::uint8_t const*>(key.data()), key.size()});
            out.value += ";";
            json_trace(entry.value(), out);
        }
        out.value += "}";
    } else
        BOOST_ERROR("Unexpected common-domain JSON value");
}

/** Visits common-domain document handles directly, without a serialization intermediary. */
bool document_trace(
    webcpp::document::basic_const_value<webcpp::document::default_traits, webcpp::document::owned>
        value,
    corpus::trace& out) {
    namespace doc = webcpp::document;
    switch (value.kind()) {
        case doc::kind::null: out.value += "null;"; return true;
        case doc::kind::boolean: {
            auto boolean = value.get<bool>();
            if (!BOOST_TEST(boolean.has_value()))
                return false;
            out.value += *boolean ? "true;" : "false;";
            return true;
        }
        case doc::kind::number: {
            auto number = value.get<std::int64_t>();
            if (number) {
                out.value +=
                    *number < 0
                        ? "n:" + std::to_string(static_cast<std::uint64_t>(-(*number + 1))) + ";"
                        : "u:" + std::to_string(*number) + ";";
            } else {
                auto argument = value.get<std::uint64_t>();
                if (!BOOST_TEST(argument.has_value()))
                    return false;
                out.value += "u:" + std::to_string(*argument) + ";";
            }
            return true;
        }
        case doc::kind::string: {
            auto string = value.get<std::string_view>();
            if (!BOOST_TEST(string.has_value()))
                return false;
            out.value += "s:";
            out.hex({reinterpret_cast<std::uint8_t const*>(string->data()), string->size()});
            out.value += ";";
            return true;
        }
        case doc::kind::array:
            out.value += "a[";
            for (auto child : value)
                if (!document_trace(child, out))
                    return false;
            out.value += "]";
            return true;
        case doc::kind::object:
            out.value += "m{";
            for (auto entry : value.entries()) {
                out.value += "s:";
                out.hex({reinterpret_cast<std::uint8_t const*>(entry.first.data()),
                         entry.first.size()});
                out.value += ";";
                if (!document_trace(entry.second, out))
                    return false;
            }
            out.value += "}";
            return true;
        default: BOOST_ERROR("Unexpected common-domain document value"); return false;
    }
}

int main() {
    std::size_t compared = 0;
    for (auto const& fixture : corpus::cases) {
        if (!fixture.accepted)
            continue;
        const auto input = corpus::unhex(fixture.hex);
        auto lazy = cbor::views::read(input);
        if (!BOOST_TEST(lazy.has_value()))
            continue;
        corpus::trace walked;
        if (view_trace(lazy->root(), walked))
            BOOST_TEST_EQ(walked.value, fixture.trace);
        if (!fixture.common)
            continue;
        auto json = webcpp::codecs::decode<boost::json::value>(cbor::format{}, input);
        if (!BOOST_TEST(json.has_value()))
            continue;
        corpus::trace json_result;
        json_trace(*json, json_result);
        BOOST_TEST_EQ(json_result.value, fixture.trace);
        std::array<std::uint8_t, 4096> scratch{};
        cbor::adapters::document_context<> context;
        context.string_workspace = scratch;
        auto document = webcpp::codecs::decode<webcpp::document::basic_document<>>(
            cbor::adapters::with_context(cbor::format{}, context), input);
        if (!BOOST_TEST(document.has_value()))
            continue;
        corpus::trace document_result;
        if (document_trace(document->root(), document_result))
            BOOST_TEST_EQ(document_result.value, fixture.trace);
        ++compared;
    }
    BOOST_TEST(compared >= 30U);
    return boost::report_errors();
}
