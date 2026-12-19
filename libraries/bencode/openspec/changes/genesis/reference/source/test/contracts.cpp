// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <boost/multi_index/member.hpp>
#include <boost/multi_index/ordered_index.hpp>
#include <boost/multi_index/sequenced_index.hpp>
#include <boost/multi_index_container.hpp>
#include <cstdint>
#include <span>
#include <vector>
#include <webcpp/bencode/adapters.hpp>

namespace be = webcpp::bencode;
namespace mi = boost::multi_index;
using boost::system::error_code;
using namespace std::string_view_literals;

namespace {

struct file {
    std::string name{"default"};
    std::uint64_t length{1};
    bool operator==(file const&) const = default;
};
BOOST_DESCRIBE_STRUCT(file, (), (name, length))

struct unsupported {
    bool enabled{};
};
BOOST_DESCRIBE_STRUCT(unsupported, (), (enabled))

struct duplicate {
    int key{};
};
BOOST_DESCRIBE_STRUCT(duplicate, (), (key, key))

template <class T>
concept adapted = requires(T t, std::string_view input, error_code& ec) {
    be::parse_into(t, input, ec);
    be::serialize(t, ec);
};

static_assert(adapted<file>);
static_assert(!adapted<unsupported>);
static_assert(!adapted<duplicate>);
static_assert(!adapted<double>);
static_assert(!adapted<std::vector<bool>>);
static_assert(std::same_as<be::byte_view, std::span<std::byte const>>);
static_assert(std::same_as<be::views::object_view::key_type, be::byte_view>);

using unique_names = mi::multi_index_container<
    file, mi::indexed_by<mi::sequenced<>,
                         mi::ordered_unique<mi::member<file, std::string, &file::name>>>>;

void check_single() {
    constexpr auto wire = "d6:lengthi42e4:name1:xe"sv;
    file single;
    error_code ec = be::errc::handler_error;
    be::parse_into(single, be::as_bytes(wire), ec);
    BOOST_TEST(!ec && single.name == "x" && single.length == 42);
    BOOST_TEST(be::serialize(single, ec) == wire && !ec);
    file copy;
    {
        auto d = be::views::parse_view(be::as_bytes("d4:infod6:lengthi42e4:name1:xee"));
        if (!BOOST_TEST(d.has_value())) {
            return;
        }
        auto info = d->root().at("info");
        if (!BOOST_TEST(info.has_value())) {
            return;
        }
        be::adapters::project(*info, copy, ec);
        BOOST_TEST(!ec && copy == single);
        auto entries = info->try_as_object();
        if (!BOOST_TEST(entries.has_value())) {
            return;
        }
        auto const it = entries->find("name");
        if (!BOOST_TEST(it != entries->end())) {
            return;
        }
        BOOST_TEST(be::as_text((*it).first) == "name");
        BOOST_TEST(be::as_text(it.key_node().encoded_bytes()) == "4:name");
        BOOST_TEST(it.key_node().source_offset().value == 20);
    }
    BOOST_TEST(copy == single);
    be::parse_into(copy, "d6:lengthi0e4:name0:e", ec);
    BOOST_TEST(!ec && copy.name.empty() && copy.length == 0);
    be::parse_into(copy, "d6:lengthi-1e4:name0:e", ec);
    BOOST_TEST(ec == be::errc::integer_overflow);
    be::parse_into(copy, "d6:lengthi1e4:name0:ex", ec);
    BOOST_TEST(ec == be::errc::trailing_data);
    be::serialize_options opt;
    opt.limits.max_output_size = 2;
    BOOST_TEST(be::serialize(single, ec, opt).empty() && ec == be::errc::output_limit_exceeded);
}

void check_views() {
    constexpr auto wire =
        "d03:key3:a\0\xff"
        "e"sv;
    BOOST_TEST(!be::views::parse_view(be::as_bytes(wire)));
    be::byte_view extracted;
    {
        auto doc = be::views::inspect_view(be::as_bytes(wire));
        if (!BOOST_TEST(doc.has_value())) {
            return;
        }
        auto obj = doc->root().try_as_object();
        if (!BOOST_TEST(obj.has_value())) {
            return;
        }
        auto const it = obj->begin();
        BOOST_TEST(!it.key_node().is_canonical());
        BOOST_TEST(be::as_text(it.key_node().encoded_bytes()) == "03:key");
        BOOST_TEST(be::as_text((*it).first) == "key");
        auto const node = (*it).second;
        auto payload = node.try_as_byte_string();
        static_assert(std::same_as<decltype(payload), be::result<be::byte_view>>);
        if (!BOOST_TEST(payload.has_value())) {
            return;
        }
        extracted = *payload;
        BOOST_TEST(be::as_text(node.encoded_bytes()) == "3:a\0\xff"sv);
        file a;
        error_code ec;
        be::adapters::project(doc->root(), a, ec);
        BOOST_TEST(ec == be::errc::non_canonical_encoding);
    }
    BOOST_TEST(be::as_text(extracted) == "a\0\xff"sv);
    BOOST_TEST(extracted.data() == be::as_bytes(wire).data() + 9);
}

void check_insert_and_reset() {
    constexpr auto conflict = "ld6:lengthi1e4:name1:xed6:lengthi2e4:name1:xee"sv;
    error_code ec;
    unique_names out;
    be::parse_into(out, conflict, ec);
    BOOST_TEST(ec == be::errc::sink_error && out.size() == 1 && out.begin()->length == 1);
    auto doc = be::views::parse_view(be::as_bytes(conflict));
    if (!BOOST_TEST(doc.has_value())) {
        return;
    }
    be::adapters::project(doc->root(), out, ec);
    BOOST_TEST(ec == be::errc::sink_error && out.size() == 1);
    std::vector<file> vector;
    be::adapters::project(doc->root(), vector, ec);
    BOOST_TEST(!ec && vector.size() == 2);
    BOOST_TEST(be::serialize(vector, ec) == conflict && !ec);

    be::parser_for<unique_names> p(be::parse_options(), &out);
    auto const used = p.write_some(false, conflict.data(), conflict.size(), ec);
    BOOST_TEST(used < conflict.size() && ec == be::errc::sink_error && !p.done());
    BOOST_TEST(p.write_some(false, "le", 2, ec) == 0 && ec == be::errc::sink_error);
    p.reset();
    BOOST_TEST(p.write_some(false, "leXYZ", 5, ec) == 2 && !ec && p.done() && out.empty());
    p.reset();
    BOOST_TEST(p.write_some(true, "ld6:len", 7, ec) == 7 && !ec);
    p.reset();
    BOOST_TEST(p.write_some(false, "le", 2, ec) == 2 && p.done() && !ec);

    be::serializer sr;
    // NOLINTNEXTLINE(modernize-avoid-c-arrays): read() takes the array's capacity from its type
    char buf[1];
    sr.reset(&vector);

    BOOST_TEST(sr.read(buf, ec) == "l" && !ec);
    sr.reset(&out);
    BOOST_TEST(sr.read(buf, ec) == "l" && !ec);
    BOOST_TEST(sr.read(buf, ec) == "e" && !ec && sr.done());
}

void check_workspace() {
    constexpr auto wire = "ld6:lengthi42e4:name1:xee"sv;
    std::vector<file> out;
    error_code ec;
    std::array<be::parser_frame, 2> frames{};
    {
        be::parser_for<decltype(out)> parser(be::parser_workspace{std::span(frames).first(1)},
                                             be::parse_options(), &out);
        auto const n = parser.write_some(false, wire.data(), wire.size(), ec);
        BOOST_TEST(n < wire.size() && ec == be::errc::workspace_exhausted);
    }
    be::parser_for<decltype(out)> parser(be::parser_workspace{frames}, be::parse_options(), &out);
    for (int i = 0; i < 2; ++i) {
        auto const n = parser.write_some(false, wire.data(), wire.size(), ec);
        BOOST_TEST(n == wire.size() && !ec && parser.done() && out.size() == 1);
        parser.reset();
    }
    std::error_code std_ec;
    be::parse_into(out, wire, std_ec);
    BOOST_TEST(!std_ec && out.size() == 1);
    be::parse_into(out, "l", std_ec);
    BOOST_TEST(!!std_ec);
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    be::parse_into(out, wire);
    BOOST_TEST(be::serialize(out) == wire);
    bool thrown = false;
    try {
        be::parse_into(out, "l");
    } catch (boost::system::system_error const&) {
        thrown = true;
    }
    BOOST_TEST(thrown);
#endif
}

}  // namespace

int main() {
    check_workspace();
    check_single();
    check_views();
    check_insert_and_reset();
    return boost::report_errors();
}
