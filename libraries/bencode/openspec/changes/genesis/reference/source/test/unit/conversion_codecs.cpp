// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/codecs.hpp>

#include <boost/core/lightweight_test.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace bc = webcpp::bencode;
namespace codecs = webcpp::codecs;

struct field {
    std::int32_t count;
};

struct policy {
    std::string_view key;
};

template <>
struct bc::value_traits<field> {
    template <class Encoder>
    static bc::result<void> write(Encoder& encoder, field x, policy const& mapping) {
        auto open = encoder.begin_dictionary();
        if (!open)
            return open.error();
        auto key = encoder.key(mapping.key);
        if (!key)
            return key.error();
        auto number = encoder.integer(x.count);
        if (!number)
            return number.error();
        return encoder.end_dictionary();
    }
};

struct payload {
    std::int32_t number;
};

template <>
struct bc::value_traits<payload> {
    template <class Encoder>
    static bc::result<void> write(Encoder& encoder, payload p, bc::conversion_context const&) {
        return encoder.integer(p.number);
    }
};

static_assert(codecs::encodable<payload, bc::format>);
static_assert(!codecs::decodable<payload, bc::format>);
static_assert(codecs::encodable<bc::value, bc::format>);
static_assert(codecs::decodable<bc::value, bc::format>);
static_assert(!codecs::decodable<std::vector<std::string_view>, bc::format>);

int main() {
    // Size queries leave diagnostics alone. Entry into a conversion clears stale errors.
    std::optional<bc::diagnostic> note{bc::diagnostic{}};
    auto fmt = bc::adapters::with_diagnostics(bc::format{}, note);
    BOOST_TEST_EQ(codecs::encoded_size(fmt, payload{42}), 4U);
    BOOST_TEST(note.has_value());
    std::array<std::uint8_t, 3> short_buffer{255, 255, 255};
    auto small = codecs::encode(fmt, payload{42}, std::span<std::uint8_t>(short_buffer));
    BOOST_TEST(!small && !note && short_buffer.front() == 255);
    auto encoded = codecs::encode(fmt, payload{42});
    BOOST_TEST(encoded && encoded->size() == 4);
    if (encoded) {
        auto decoded = codecs::decode<bc::value>(fmt, *encoded);
        BOOST_TEST(decoded && *decoded == bc::value(42));
        if (decoded) {
            auto copy = codecs::encode(fmt, *decoded);
            BOOST_TEST(copy && *copy == *encoded);
        }
    }
    std::array<std::uint8_t, 4> bad{'i', '4', 'e', 'e'};
    auto invalid = codecs::decode<bc::value>(fmt, bad);
    BOOST_TEST(!invalid && note && note->code == bc::errc::trailing_data);
    std::array<std::uint8_t, 3> good{'i', '0', 'e'};
    auto valid = codecs::decode<std::int32_t>(fmt, good);
    BOOST_TEST(valid && *valid == 0 && !note);

    // A caller-provided key span is reused in counting and in emission.
    policy naming{"key"};
    auto bound = bc::adapters::with_context(fmt, naming);
    std::array<std::byte, 3> key_storage{};
    bound.workspace = bc::encoder_workspace{std::span(key_storage).first(2)};
    auto insufficient = codecs::encode(bound, field{1});
    BOOST_TEST(!insufficient && note && note->code == bc::errc::workspace_exhausted);
    bound.workspace = bc::encoder_workspace{key_storage};
    auto direct = codecs::encode(bound, field{1});
    BOOST_TEST(direct && !note && bc::as_text(std::as_bytes(std::span(*direct))) == "d3:keyi1ee");

    // B17. The DOM facades and Codecs agree on a nested value with binary data.
    constexpr std::string_view document{"d1:xl2:\0\xffi-7eee", 15};
    auto tree = bc::parse(bc::as_bytes(document));
    BOOST_TEST(tree.has_value());
    if (tree) {
        auto native = bc::serialize(*tree);
        auto via_codecs = codecs::encode(fmt, *tree);
        BOOST_TEST(native && via_codecs &&
                   std::ranges::equal(*native, std::as_bytes(std::span(*via_codecs))));
        if (via_codecs) {
            auto restored = codecs::decode<bc::value>(fmt, *via_codecs);
            BOOST_TEST(restored && *restored == *tree);
        }
    }

    // List conversion uses the DOM fallback.
    auto fallback = codecs::encode(fmt, std::vector<std::int32_t>{-1, 4});
    BOOST_TEST(fallback && bc::as_text(std::as_bytes(std::span(*fallback))) == "li-1ei4ee");
    return boost::report_errors();
}
