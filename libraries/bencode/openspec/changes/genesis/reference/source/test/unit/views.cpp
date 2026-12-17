// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/views.hpp>

#include <boost/core/lightweight_test.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory_resource>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bc = webcpp::bencode;
namespace bv = webcpp::bencode::views;

namespace {
void nested_source() {
    auto input = bc::as_bytes("d4:infod4:name1:xee");
    auto doc = bv::parse_view(input);
    if (!BOOST_TEST(doc.has_value()))
        return;
    auto info = doc->root().at("info");
    if (!BOOST_TEST(info.has_value()))
        return;
    BOOST_TEST(info->source_range().begin.value == 7);
    BOOST_TEST(info->source_range().end.value == 18);
    BOOST_TEST(info->source_offset().value == 7);
    BOOST_TEST(info->encoded_size() == 11);
    BOOST_TEST(info->encoded_bytes().data() == input.data() + 7);
    BOOST_TEST(bc::as_text(info->encoded_bytes()) == "d4:name1:xe");
    auto name = info->at("name");
    if (!BOOST_TEST(name.has_value()))
        return;
    BOOST_TEST(name->payload_bytes().data() == input.data() + 16);
    BOOST_TEST(bc::as_text(name->encoded_bytes()) == "1:x");
    BOOST_TEST(name->is_canonical());
    BOOST_TEST(!name->first_noncanonical());
    BOOST_TEST(!name->try_as_integer());
    BOOST_TEST(!info->at(0));
    BOOST_TEST(!info->at("missing"));
    auto held = name->payload_bytes();
    auto moved = std::move(*doc);
    auto moved_root = moved.root();
    BOOST_TEST(moved_root.at("info").has_value());
    BOOST_TEST(bc::as_text(held) == "x");
}

void inspect_subtrees() {
    auto input = bc::as_bytes("d01:ai0e1:bl03:abci2eee");
    bc::parse_options options;
    options.policy = bc::parsing_mode::inspect;
    auto contradictory = bv::parse_view(input, options);
    BOOST_TEST(!contradictory && contradictory.error().code == bc::errc::invalid_argument);
    auto doc = bv::inspect_view(input);
    if (!BOOST_TEST(doc.has_value()))
        return;
    auto root = doc->root();
    BOOST_TEST(!root.is_canonical());
    BOOST_TEST(root.first_noncanonical() == bc::byte_offset{1});
    auto dictionary = root.try_as_dictionary();
    if (!BOOST_TEST(dictionary.has_value()))
        return;
    auto [key, value] = *dictionary->begin();
    BOOST_TEST(!key.is_canonical());
    BOOST_TEST(bc::as_text(key.encoded_bytes()) == "01:a");
    BOOST_TEST(bc::as_text(key.view()) == "a");
    BOOST_TEST(value.is_canonical());
    auto list = root.at("b");
    if (!BOOST_TEST(list.has_value()))
        return;
    BOOST_TEST(list->first_noncanonical() == bc::byte_offset{12});
    auto first = list->at(0);
    if (!BOOST_TEST(first.has_value()))
        return;
    BOOST_TEST(first->first_noncanonical() == bc::byte_offset{12});
    BOOST_TEST(bc::as_text(first->encoded_bytes()) == "03:abc");
    BOOST_TEST(bc::as_text(first->payload_bytes()) == "abc");
    auto last = list->at(1);
    BOOST_TEST(last && last->is_canonical());
    BOOST_TEST(!list->at(2));
    BOOST_TEST(!bv::inspect_view(bc::as_bytes("d01:ai1e1:ai2ee")));
    BOOST_TEST(!bv::inspect_view(bc::as_bytes("d1:bi1e1:ai2ee")));
    BOOST_TEST(!bv::inspect_view(bc::as_bytes("i-0e")));
    options.mode = bc::framing::prefix;
    auto prefix = bv::inspect_view(bc::as_bytes("0:0:"), options);
    BOOST_TEST(!prefix && prefix.error().code == bc::errc::invalid_argument);
}

void exact_decimal() {
    auto doc = bv::parse_view(bc::as_bytes("li-9223372036854775808ei18446744073709551616ee"));
    if (!BOOST_TEST(doc.has_value()))
        return;
    auto a = doc->root().at(0);
    auto b = doc->root().at(1);
    if (!BOOST_TEST(a && b))
        return;
    auto low = a->try_as_integer();
    auto high = b->try_as_integer();
    if (!BOOST_TEST(low && high))
        return;
    BOOST_TEST(low->decimal() == "-9223372036854775808");
    auto number = low->to<std::int64_t>();
    BOOST_TEST(number && *number == (std::numeric_limits<std::int64_t>::min)());
    BOOST_TEST(!low->to<std::uint64_t>());
    BOOST_TEST(!high->to<std::uint64_t>());
    BOOST_TEST(high->decimal() == "18446744073709551616");
    BOOST_TEST(bc::as_text(b->encoded_bytes()) == "i18446744073709551616e");
}

void traversal() {
    auto doc = bv::parse_view(bc::as_bytes("li1ed1:ali2eee0:i3ee"));
    if (!BOOST_TEST(doc.has_value()))
        return;
    auto list = doc->root().try_as_list();
    if (!BOOST_TEST(list && list->size() == 4))
        return;
    auto cursor = doc->root().try_as_list()->begin();
    auto copy = cursor;
    BOOST_TEST((*copy++).is_integer());
    BOOST_TEST((*cursor).is_integer());
    auto dict = (*copy++).try_as_dictionary();
    if (!BOOST_TEST(dict.has_value()))
        return;
    BOOST_TEST((*copy).is_byte_string());
    auto keys = *dict | bv::keys;
    BOOST_TEST(bc::as_text((*keys.begin()).view()) == "a");
    auto values = *dict | bv::values;
    BOOST_TEST((*values.begin()).is_list());
    auto selected = *list | bv::integers | bv::encoded_values |
                    std::views::transform([](bc::bytes_view bytes) { return bc::as_text(bytes); });
    std::array<std::string_view, 2> expected{"i1e", "i3e"};
    BOOST_TEST(std::ranges::equal(selected, expected));
    BOOST_TEST(std::ranges::distance(*list | bv::dictionaries) == 1);
    BOOST_TEST(std::ranges::distance(*list | bv::byte_strings) == 1);
    BOOST_TEST(std::ranges::distance(*list | bv::lists) == 0);
    auto found = std::ranges::find_if(*list, [](auto node) { return node.is_dictionary(); });
    if (!BOOST_TEST(found != list->end()))
        return;
    auto descendants = bv::descendants(doc->root());
    BOOST_TEST(std::ranges::distance(descendants) == 6);
    BOOST_TEST(std::ranges::distance(bv::children(doc->root())) == 4);
    BOOST_TEST(std::ranges::distance(bv::children((*found))) == 1);
}

void fixed_storage() {
    auto input = bc::as_bytes("d0:lee");
    std::array<bv::index_record, 3> index;
    auto exhausted = bv::parse_view(input, std::span(index).first(2));
    BOOST_TEST(!exhausted && exhausted.error().code == bc::errc::workspace_exhausted);
    auto doc = bv::parse_view(input, index);
    if (!BOOST_TEST(doc.has_value()))
        return;
    auto empty = doc->root().at("");
    BOOST_TEST(empty && empty->is_list());
    bc::parse_options options;
    options.limits.max_tokens = 2;
    auto refused = bv::parse_view(input, options);
    BOOST_TEST(!refused && refused.error().code == bc::errc::token_limit_exceeded);
    std::array<std::byte, 2048> storage;
    std::pmr::monotonic_buffer_resource arena(storage.data(), storage.size(),
                                              std::pmr::null_memory_resource());
    auto dynamic = bv::parse_view(input, {}, &arena);
    BOOST_TEST(dynamic && dynamic->root().is_dictionary());
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    auto failed = bv::parse_view(input, {}, std::pmr::null_memory_resource());
    BOOST_TEST(!failed && failed.error().code == bc::errc::allocation_failure);
#endif
}

void deep_workspace() {
    std::string source(65, 'l');
    source += "00:";
    source.append(65, 'e');
    auto bytes = bc::as_bytes(source);
    std::array<bv::index_record, 66> index;
    std::array<bc::parser_frame, 65> frames;
    bc::parse_options options;
    options.limits.max_depth = 65;
    auto short_frame = bv::inspect_view(bytes, index, options);
    BOOST_TEST(!short_frame && short_frame.error().code == bc::errc::workspace_exhausted);
    auto doc = bv::inspect_view(bytes, index, options, bc::parser_workspace{frames, {}});
    if (!BOOST_TEST(doc.has_value()))
        return;
    BOOST_TEST(doc->token_count() == 66);
    auto path = bv::descendants(doc->root());
    BOOST_TEST(std::ranges::distance(path) == 65);
    for (auto node : path)
        BOOST_TEST(node.first_noncanonical() == bc::byte_offset{65});
    BOOST_TEST(std::ranges::distance(bv::children(doc->root())) == 1);
}

class counted_resource : public std::pmr::memory_resource {
    void* do_allocate(std::size_t size, std::size_t alignment) override {
        auto* address = std::pmr::new_delete_resource()->allocate(size, alignment);
        ++allocations;
        outstanding += size;
        return address;
    }

    void do_deallocate(void* p, std::size_t size, std::size_t alignment) override {
        std::pmr::new_delete_resource()->deallocate(p, size, alignment);
        outstanding -= size;
    }

    bool do_is_equal(std::pmr::memory_resource const& other) const noexcept override {
        return this == &other;
    }

public:
    std::size_t allocations{};
    std::size_t outstanding{};
};

void allocation_lifetime() {
    counted_resource memory;
    auto input = bc::as_bytes("d1:kli1e1:zee");
    {
        auto doc = bv::parse_view(input, {}, &memory);
        if (!BOOST_TEST(doc.has_value()))
            return;
        BOOST_TEST(memory.outstanding != 0);
        auto const count = memory.allocations;
        BOOST_TEST(count != 0);
        auto node = doc->root().at("k");
        if (!BOOST_TEST(node.has_value()))
            return;
        for (auto child : bv::children(*node))
            BOOST_TEST(child.is_canonical());
        BOOST_TEST(memory.allocations == count);
    }
    BOOST_TEST(memory.outstanding == 0);
    auto bad = bv::parse_view(bc::as_bytes("d1:kli1e1:ze"), {}, &memory);
    BOOST_TEST(!bad && memory.outstanding == 0);
}

void binary_keys() {
    using namespace std::literals;
    auto input = bc::as_bytes(
        "d1:\000"
        "0:1:\377"
        "1:\000e"sv);
    auto doc = bv::parse_view(input);
    if (!BOOST_TEST(doc.has_value()))
        return;
    auto item = doc->root().at("\377"sv);
    BOOST_TEST(item && item->payload_bytes().size() == 1 &&
               item->payload_bytes().front() == std::byte{});
    auto blank = doc->root().at("\000");
    BOOST_TEST(blank && blank->payload_bytes().empty());
    auto binary = bv::parse_view(bc::as_bytes("d3:a\000bi1ee"sv));
    if (!BOOST_TEST(binary.has_value()))
        return;
    auto dict = binary->root().try_as_dictionary();
    if (!BOOST_TEST(dict.has_value()))
        return;
    BOOST_TEST(dict->at("a\000b"));
    BOOST_TEST(!dict->at("a"));
    BOOST_TEST(dict->find("a\000b") != dict->end());
}

void strict_storage_parity() {
    // Exercise payload headers, count boundaries, parent links and a final sibling.
    for (std::size_t count : {0u, 63u, 64u, 2047u, 2048u, 4097u}) {
        std::string wire = "lld1:k10:0123456789e";
        for (std::size_t i = 0; i < count; ++i)
            wire += "0:";
        wire += "ei-42ee";
        auto source = bc::as_bytes(wire);
        std::vector<bv::index_record> records(count + 6);
        auto fixed = bv::parse_view(source, records);
        auto strict = bv::parse_view(source);
        auto inspect = bv::inspect_view(source);
        if (!BOOST_TEST(fixed && strict && inspect))
            return;
        auto moved = std::move(*strict);
        BOOST_TEST(moved.token_count() == records.size());
        auto root = moved.root();
        BOOST_TEST(root.is_canonical() && !root.first_noncanonical());
        auto list = root.at(0);
        if (!BOOST_TEST(list && list->is_list()))
            return;
        BOOST_TEST(list->try_as_list()->size() == count + 1);
        auto last = root.at(1);
        BOOST_TEST(last && bc::as_text(last->payload_bytes()) == "-42");
        auto same = [](auto a, auto b) {
            return a.kind() == b.kind() && a.source_range() == b.source_range() &&
                   a.first_noncanonical() == b.first_noncanonical() &&
                   std::ranges::equal(a.payload_bytes(), b.payload_bytes());
        };
        BOOST_TEST(std::ranges::equal(bv::descendants(root), bv::descendants(fixed->root()), same));
        BOOST_TEST(
            std::ranges::equal(bv::descendants(root), bv::descendants(inspect->root()), same));
    }
}

// The compact representation has a 19-bit container count. The next value
// must select wider storage while preserving the last sibling's position.
void count_boundary() {
    constexpr std::size_t limit = (1u << 19) - 1;
    for (auto count : {limit, limit + 1}) {
        std::string wire;
        wire.reserve(2 * count + 7);
        wire += "ll";
        for (std::size_t i = 0; i < count; ++i)
            wire += "0:";
        wire += "e1:ze";
        bc::parse_options opts;
        opts.limits.max_list_elements = count;
        auto doc = bv::parse_view(bc::as_bytes(wire), opts);
        if (!BOOST_TEST(doc.has_value()))
            return;
        auto list = doc->root().at(0);
        if (!BOOST_TEST(list && list->is_list()))
            return;
        BOOST_TEST(list->try_as_list()->size() == count);
        auto sibling = doc->root().at(1);
        BOOST_TEST(sibling && bc::as_text(sibling->encoded_bytes()) == "1:z");
    }
}

#ifndef WEBCPP_TARGET_EMSCRIPTEN
// Reuse one 64 MiB allocation. The last item's 26-bit start approaches
// the upper bound. The root's exclusive end needs its 27th bit exactly
// at the boundary. Raising the document limit permits the wider case.
void offset_boundary() {
    constexpr std::size_t limit = 1u << 26;
    std::string wire(limit + 1, 'x');
    for (auto size : {limit - 1, limit, limit + 1}) {
        auto const length = size - 13;
        wire.replace(0, 10, "l" + std::to_string(length) + ":");
        wire.replace(size - 3, 3, "0:e");
        auto data = bc::as_bytes(wire).first(size);
        bc::parse_options opts;
        opts.limits.max_document_size = size;
        auto doc = bv::parse_view(data, opts);
        if (!BOOST_TEST(doc.has_value()))
            return;
        auto root = doc->root();
        BOOST_TEST(root.encoded_size() == size);
        auto first = root.at(0);
        BOOST_TEST(first && first->payload_bytes().data() == data.data() + 10 &&
                   first->payload_bytes().size() == length);
        auto last = root.at(1);
        BOOST_TEST(last && last->source_offset() == bc::byte_offset{size - 3} &&
                   bc::as_text(last->encoded_bytes()) == "0:");
    }
}
#endif

void index_storage_parity() {
    // Compare caller slots and a growable table through their public handles.
    // Each sibling contributes a key, a list and two scalar tokens.
    std::string source = "d";
    for (int i = 1000; i < 1300; ++i)
        source += "4:" + std::to_string(i) + "li-7e03:cate";
    source += 'e';
    auto bytes = bc::as_bytes(source);
    std::vector<bv::index_record> records(1201);
    auto fixed = bv::inspect_view(bytes, records);
    auto dynamic = bv::inspect_view(bytes);
    if (!BOOST_TEST(fixed && dynamic))
        return;
    auto moved = std::move(*dynamic);
    BOOST_TEST(moved.token_count() == records.size());
    BOOST_TEST(moved.root().first_noncanonical() == fixed->root().first_noncanonical());
    auto left = bv::descendants(moved.root());
    auto right = bv::descendants(fixed->root());
    BOOST_TEST(std::ranges::distance(left) == 900);
    BOOST_TEST(std::ranges::equal(left, right, [](auto a, auto b) {
        return a.kind() == b.kind() && a.source_range() == b.source_range() &&
               a.first_noncanonical() == b.first_noncanonical() &&
               std::ranges::equal(a.payload_bytes(), b.payload_bytes());
    }));
    auto last = moved.root().at("1299");
    if (BOOST_TEST(last && last->is_list())) {
        BOOST_TEST(last->try_as_list()->size() == 2);
        BOOST_TEST(bc::as_text(last->at(1)->payload_bytes()) == "cat");
    }
    auto reused = bv::parse_view(bc::as_bytes("li42ee"), records);
    BOOST_TEST(reused && reused->root().is_canonical() && reused->token_count() == 2);
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    // A bounded PMR arena must fit the 11-token datagram even without reuse.
    alignas(std::max_align_t) std::array<std::byte, 192> space{};
    std::pmr::monotonic_buffer_resource arena(space.data(), space.size(),
                                              std::pmr::null_memory_resource());
    auto ping = bv::parse_view(
        bc::as_bytes("d1:ad2:id20:abcdefghij0123456789e1:q4:ping1:t2:aa1:y1:qe"), {}, &arena);
    BOOST_TEST(ping && ping->token_count() == 11);
#endif
}
}  // namespace

int main() {
    nested_source();
    inspect_subtrees();
    exact_decimal();
    traversal();
    fixed_storage();
    deep_workspace();
    allocation_lifetime();
    binary_keys();
    index_storage_parity();
    strict_storage_parity();
    count_boundary();
#ifndef WEBCPP_TARGET_EMSCRIPTEN
    offset_boundary();
#endif
    return boost::report_errors();
}
