// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <array>
#include <boost/core/lightweight_test.hpp>
#include <forward_list>
#include <string>
#include <string_view>
#include <webcpp/bencode.hpp>

namespace bc = webcpp::bencode;
using namespace std::literals;

static_assert(bc::value_like<bc::value>);
static_assert(bc::value_like<bc::views::value_view>);
static_assert(!bc::encoded_bytes_provider<bc::value>);
static_assert(bc::encoded_bytes_provider<bc::views::value_view>);

namespace {
struct sample {
    std::string_view wire;
    bool valid;
};

constexpr sample vectors[]{{"i0e", true},
                           {"i42e", true},
                           {"i-42e", true},
                           {"0:", true},
                           {"5:hello", true},
                           {"le", true},
                           {"de", true},
                           {"li1ei2ei3ee", true},
                           {"d1:ai1e1:bi2ee", true},
                           {"i18446744073709551616e", true},
                           {"i-9223372036854775809e", true},
                           {"d4:infod4:name1:xee", true},
                           {"lll0:eee", true},
                           {"d0:de1:xlee", true},
                           {"3:a\0b"sv, true},
                           {"10:0123456789", true},
                           {"d1:\x80"
                            "i0e1:\xff"
                            "0:e",
                            true},
                           {"", false},
                           {"d", false},
                           {"l", false},
                           {"di1ei0ee", false},
                           {"d1:ae", false},
                           {"d1:ai1e1:ai2ee", false},
                           {"d1:bi1e1:ai2ee", false},
                           {"03:abc", false},
                           {"i-0e", false},
                           {"ie", false},
                           {"i03e", false},
                           {"i+42e", false},
                           {"i42", false},
                           {"i1ei2e", false},
                           {"1a", false},
                           {"4:abc", false},
                           {"18446744073709551616:", false},
                           {"-1:x", false},
                           {"i0eX", false}};

void check(bc::bytes_view input, bool valid) {
    auto tree = bc::parse(input);
    auto index = bc::views::parse_view(input);
    auto check_only = bc::validate_canonical(input);
    BOOST_TEST(bool(tree) == valid);
    BOOST_TEST(bool(index) == valid);
    BOOST_TEST(bool(check_only) == valid);
    if (tree && index) {
        auto encoded = bc::serialize(*tree);
        BOOST_TEST(encoded && std::ranges::equal(input, *encoded));
        auto root = index->root();
        BOOST_TEST(root.encoded_bytes().data() == input.data());
        auto copy = bc::views::materialize(root);
        BOOST_TEST(copy && *copy == *tree);
    }
    for (std::size_t cut = 0; cut <= input.size(); ++cut) {
        bc::stream_parser parser;
        auto status = parser.write(input.first(cut));
        if (status)
            status = parser.write({});
        if (status)
            status = parser.write(input.subspan(cut));
        if (status)
            status = parser.finish();
        BOOST_TEST(bool(status) == valid);
        if (!status && !tree) {
            BOOST_TEST(status.error().code == tree.error().code);
            BOOST_TEST(status.error().offset == tree.error().offset);
        }
        auto item = parser.release();
        BOOST_TEST(bool(item) == valid);
        if (item && tree)
            BOOST_TEST(*item == *tree);
        BOOST_TEST(!parser.release());
        parser.reset();
        BOOST_TEST(parser.write(bc::as_bytes("i0e")));
        BOOST_TEST(!parser.release());
        BOOST_TEST(parser.finish());
        BOOST_TEST(parser.release());
    }
    for (std::size_t width : {1u, 7u}) {
        bc::stream_parser parser;
        auto status = parser.write({});
        for (std::size_t i = 0; status && i < input.size();) {
            auto n = (std::min)(input.size() - i, width == 1 ? width : i % width + 1);
            status = parser.write(input.subspan(i, n));
            i += n;
        }
        if (status)
            status = parser.finish();
        BOOST_TEST(bool(status) == valid);
        if (tree && status) {
            auto v = parser.release();
            BOOST_TEST(v && *tree == *v);
        }
    }
}
}  // namespace

int main() {
    for (auto const& [wire, valid] : vectors)
        check(bc::as_bytes(wire), valid);
    std::string binary = "256:";
    for (int i = 0; i < 256; ++i)
        binary += static_cast<char>(i);
    check(bc::as_bytes(binary), true);

    auto zero = bc::serialize(bc::value{});
    BOOST_TEST(zero && bc::as_text(*zero) == "i0e");
    auto inspected = bc::views::inspect_view(bc::as_bytes("03:abc"));
    BOOST_TEST(inspected && !inspected->root().is_canonical());
    if (inspected) {
        auto root = inspected->root();
        auto dom = bc::views::materialize(root);
        BOOST_TEST(dom);
        if (dom) {
            auto out = bc::serialize(*dom);
            BOOST_TEST(out && bc::as_text(*out) == "3:abc");
            BOOST_TEST(bc::as_text(root.encoded_bytes()) == "03:abc");
        }
    }
    auto prefix = bc::parse_prefix(bc::as_bytes("i0eX"));
    BOOST_TEST(prefix && prefix->consumed == 3 && prefix->value == bc::value{});
    auto wire = bc::as_bytes("li-1e0:e");
    std::forward_list<std::byte> range(wire.begin(), wire.end());
    auto generic = bc::parse(range);
    BOOST_TEST(generic && generic->is_array());
    bc::parse_options opts;
    opts.limits.max_depth = 1;
    auto deep = bc::parse(bc::as_bytes("llee"), opts);
    BOOST_TEST(!deep && deep.error().code == bc::errc::depth_limit_exceeded);
    return boost::report_errors();
}
