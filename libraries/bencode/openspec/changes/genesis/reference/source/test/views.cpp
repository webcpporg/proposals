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
#include <limits>
#include <memory_resource>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace be = webcpp::bencode;
namespace v = be::views;
using namespace std::string_view_literals;

template <class R>
concept source = requires(R&& input) {
    v::parse_view(std::forward<R>(input));
    v::inspect_view(std::forward<R>(input));
    v::find_view(std::forward<R>(input), "info");
};

template <class R>
concept slots = requires(R&& records, be::byte_view input) {
    v::parse_view(input, std::forward<R>(records));
    v::inspect_view(input, std::forward<R>(records));
};

template <class D>
concept lends_root = requires(D&& doc) { std::forward<D>(doc).root(); };

static_assert(source<std::vector<std::byte>&> && !source<std::vector<std::byte>>);
static_assert(slots<std::vector<v::index_record>&> && !slots<std::vector<v::index_record>>);
static_assert(!slots<std::span<v::index_record const>>);
static_assert(lends_root<v::document_view const&> && !lends_root<v::document_view>);
static_assert(std::ranges::forward_range<v::array_view>);
static_assert(std::ranges::forward_range<v::object_view>);
static_assert(std::ranges::borrowed_range<v::array_view>);
static_assert(std::ranges::borrowed_range<v::object_view>);

constexpr auto wire =
    "d0:0:3:a\0bl0:delee4:infod4:name3:A\0\xff"
    "6:pieces4:\0\xff:ee"
    "1:\x80i-7e1:\xff"
    "0:e"sv;
constexpr auto info =
    "d4:name3:A\0\xff"
    "6:pieces4:\0\xff:ee"sv;
static_assert(wire.size() == 64 && wire.substr(24, 27) == info);
constexpr auto legacy = "d01:ali1e03:abce1:b00:e"sv;

template <class R>
void rejects(R const& r, be::errc why) {
    BOOST_TEST(!r && r.error().code == why);
}

void exact_info(auto const& field) {
    auto const range = field.source_range();
    BOOST_TEST(range.begin.value == 24 && range.end.value == 51);
    BOOST_TEST(field.encoded_bytes().data() == be::as_bytes(wire).data() + 24);
    BOOST_TEST(be::as_text(field.encoded_bytes()) == info);
}

void check_tree(v::document_view const& doc) {
    auto root = doc.root();
    BOOST_TEST(doc.token_count() == 18 && root.encoded_size() == wire.size());
    BOOST_TEST(root.is_canonical() && !root.first_noncanonical());
    auto object = root.try_as_object();
    if (!BOOST_TEST(object && object->size() == 5))
        return;

    auto field = object->at("info");
    if (!BOOST_TEST(field.has_value()))
        return;
    exact_info(*field);
    auto pieces = field->at("pieces");
    BOOST_TEST(pieces && be::as_text(pieces->payload_bytes()) == "\0\xff:e"sv);
    auto empty = root.at("");
    BOOST_TEST(empty && empty->is_byte_string() && empty->payload_bytes().empty());
    BOOST_TEST(empty && empty->encoded_size() == 2 && empty->source_offset().value == 3);
    auto binary = root.at("a\0b");
    if (!BOOST_TEST(binary && binary->is_array()))
        return;
    auto a = binary->try_as_array();
    if (!BOOST_TEST(a && a->size() == 3))
        return;
    auto it = a->begin();
    auto first = it++;
    BOOST_TEST((*first).payload_bytes().empty() && (*first).is_byte_string());
    BOOST_TEST((*it).try_as_object()->empty());
    BOOST_TEST((*++it).try_as_array()->empty());
    BOOST_TEST(++it == a->end());
    rejects(a->at(3), be::errc::index_out_of_range);
    rejects(root.at("a"), be::errc::key_not_found);
    rejects(root.at("a\0a"), be::errc::key_not_found);
    rejects(root.at(std::size_t{0}), be::errc::type_mismatch);
    auto number = root.at("\x80");
    BOOST_TEST(number && number->is_integer() && number->get_integer() == "-7");
    auto last = root.at("\xff");
    BOOST_TEST(last && last->is_byte_string() && last->payload_bytes().empty());
    auto names = *object | v::keys;
    constexpr std::array expected{""sv, "a\0b"sv, "info"sv, "\x80"sv, "\xff"sv};
    BOOST_TEST(std::ranges::equal(names, expected, {}, be::as_text));
    BOOST_TEST(std::ranges::equal(*object | v::values | v::encoded_values,
                                  v::children(root) | v::encoded_values, {}, be::as_text,
                                  be::as_text));
    // The object keys do not participate in preorder traversal.
    constexpr std::array<std::size_t, 10> offsets{3, 10, 11, 13, 15, 24, 31, 44, 54, 61};
    BOOST_TEST(std::ranges::equal(v::descendants(root), offsets, {},
                                  [](auto x) { return x.source_offset().value; }));
    BOOST_TEST(std::ranges::distance(v::descendants(*binary)) == 3);
    BOOST_TEST(std::ranges::distance(v::descendants(root) | v::integers) == 1);
    BOOST_TEST(std::ranges::distance(v::descendants(root) | v::byte_strings) == 5);
    BOOST_TEST(std::ranges::distance(v::descendants(root) | v::objects) == 2);
    BOOST_TEST(std::ranges::distance(v::descendants(root) | v::arrays) == 2);
    BOOST_TEST(pieces && v::children(*pieces).empty() && v::descendants(*pieces).empty());
}

void check_warnings(v::document_view const& doc) {
    auto root = doc.root();
    BOOST_TEST(!root.is_canonical() && root.first_noncanonical() == be::byte_offset{1});
    auto d = root.try_as_object();
    if (!BOOST_TEST(d && d->size() == 2))
        return;
    auto member = d->begin();
    BOOST_TEST(be::as_text(member.key_node().encoded_bytes()) == "01:a");
    BOOST_TEST(member.key_node().first_noncanonical() == be::byte_offset{1});
    auto child = (*member).second;
    BOOST_TEST(child.first_noncanonical() == be::byte_offset{9});
    BOOST_TEST(child.at(0)->is_canonical());
    BOOST_TEST(be::as_text(child.at(1)->payload_bytes()) == "abc");
    BOOST_TEST(be::as_text(child.at(1)->encoded_bytes()) == "03:abc");
    ++member;
    BOOST_TEST(member.key_node().is_canonical());
    BOOST_TEST((*member).second.first_noncanonical() == be::byte_offset{19});
    BOOST_TEST((*member).second.payload_bytes().empty());
}

void layouts() {
    auto const src = be::as_bytes(wire);
    auto const irregular = be::as_bytes(legacy);
    auto original = v::parse_view(src);
    if (!BOOST_TEST(original.has_value()))
        return;
    auto moved = std::move(*original);
    check_tree(moved);
    auto inspected = v::inspect_view(src);
    if (BOOST_TEST(inspected.has_value()))
        check_tree(*inspected);
    rejects(v::parse_view(irregular), be::errc::non_canonical_encoding);
    auto warning = v::inspect_view(irregular);
    if (BOOST_TEST(warning.has_value()))
        check_warnings(*warning);

    std::array<v::index_record, 18> storage{};
    std::array<be::parser_frame, 3> frames{};
    auto work = be::parser_workspace{frames};
    {
        auto fixed = v::inspect_view(irregular, storage, {}, work);
        if (BOOST_TEST(fixed.has_value()))
            check_warnings(*fixed);
    }
    {
        // Reusing a fixed table must clear earlier noncanonical markers.
        auto fixed = v::parse_view(src, storage, {}, work);
        if (BOOST_TEST(fixed.has_value()))
            check_tree(*fixed);
    }
    rejects(v::parse_view(src, std::span(storage).first(17)), be::errc::workspace_exhausted);
    rejects(v::parse_view(src, storage, {}, be::parser_workspace{std::span(frames).first(2)}),
            be::errc::workspace_exhausted);
    rejects(v::inspect_view(irregular, std::span<v::index_record>{}),
            be::errc::workspace_exhausted);
}

void lookup() {
    auto field = v::find_view(be::as_bytes(wire), "info");
    if (BOOST_TEST(field.has_value()))
        exact_info(*field);
    auto nested = v::find_view(be::as_bytes("d1:ad4:info0:e4:infoi42ee"), "info");
    BOOST_TEST(nested && be::as_text(nested->encoded_bytes()) == "i42e");
    auto empty = v::find_view(be::as_bytes(wire), "");
    BOOST_TEST(empty && be::as_text(empty->encoded_bytes()) == "0:");
    auto binary = v::find_view(be::as_bytes(wire), "a\0b");
    BOOST_TEST(binary && be::as_text(binary->encoded_bytes()) == "l0:delee");
    rejects(v::find_view(be::as_bytes("d1:ad4:info0:ee"), "info"), be::errc::key_not_found);
    rejects(v::find_view(be::as_bytes("le"), "info"), be::errc::type_mismatch);
    rejects(v::find_view(be::as_bytes("d4:info0:eX"), "info"), be::errc::trailing_data);
    rejects(v::find_view(be::as_bytes("d4:info0:4:info0:e"), "info"),
            be::errc::duplicate_dictionary_key);
    rejects(v::inspect_view(be::as_bytes("d01:bi0e1:ai0ee")), be::errc::unordered_dictionary_keys);
    rejects(v::inspect_view(be::as_bytes("d01:bi0e1:bi0ee")), be::errc::duplicate_dictionary_key);
}

// Observe individual vector requests separately from total PMR space.
struct meter final : std::pmr::memory_resource {
    std::size_t peak_request{}, live{};

    void* do_allocate(std::size_t n, std::size_t alignment) override {
        auto* p = std::pmr::new_delete_resource()->allocate(n, alignment);
        peak_request = (std::max)(peak_request, n);
        live += n;
        return p;
    }

    void do_deallocate(void* p, std::size_t n, std::size_t alignment) override {
        live -= n;
        std::pmr::new_delete_resource()->deallocate(p, n, alignment);
    }

    bool do_is_equal(std::pmr::memory_resource const& other) const noexcept override {
        return this == &other;
    }
};

void budgets() {
    std::string many = "l";
    for (int i = 0; i < 4095; ++i)
        many += "0:";
    many += 'e';
    auto const all = be::as_bytes(many);
    auto packed = v::parse_view(all);
    if (!BOOST_TEST(packed.has_value()))
        return;
    auto a = packed->root().try_as_array();
    BOOST_TEST(a && a->size() == 4095 && a->at(4094)->source_offset().value == 8189);
    BOOST_TEST(std::ranges::distance(v::children(packed->root())) == 4095);

    constexpr auto slot = sizeof(v::detail::strict_record);
    meter tokens;
    be::parse_options options;
    options.limits.max_tokens = 17;
    rejects(v::parse_view(all, options, &tokens), be::errc::token_limit_exceeded);
    BOOST_TEST(tokens.live == 0 && tokens.peak_request <= 17 * slot);

    meter bytes;
    options = {};
    options.limits.max_document_size = 2;
    rejects(v::parse_view(all, options, &bytes), be::errc::size_limit_exceeded);
    BOOST_TEST(bytes.live == 0 && bytes.peak_request <= slot);

    meter wide;
    options = {};
    options.limits.max_array_elements = (std::numeric_limits<std::size_t>::max)();
    auto tiny = v::parse_view(be::as_bytes("li1ee"), options, &wide);
    BOOST_TEST(tiny && tiny->token_count() == 2 && wide.peak_request <= 2 * slot);

    options = {};
    options.limits.max_array_elements = 4094;
    rejects(v::parse_view(all, options), be::errc::element_limit_exceeded);
    options = {};
    options.limits.max_document_size = wire.size() - 1;
    rejects(v::find_view(be::as_bytes(wire), "info", options.limits),
            be::errc::size_limit_exceeded);
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    auto failed = v::parse_view(all, std::pmr::null_memory_resource());
    BOOST_TEST(!failed && failed.error().code == be::errc::allocation_failure &&
               failed.error().where == be::stage::index);
#endif
}
}  // namespace

int main() {
    layouts();
    lookup();
    budgets();
    return boost::report_errors();
}
