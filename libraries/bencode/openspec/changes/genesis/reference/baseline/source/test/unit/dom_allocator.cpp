// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/value.hpp>

#include <boost/core/lightweight_test.hpp>

#include <array>
#include <concepts>
#include <memory>
#include <memory_resource>

namespace bc = webcpp::bencode;

namespace {

template <class T>
struct supplied_allocator : std::allocator<T> {
    supplied_allocator() = delete;

    explicit supplied_allocator(int) noexcept {}

    template <class U>
    supplied_allocator(supplied_allocator<U> const&) noexcept {}
};

template <class A>
constexpr bool allocator_contract = !std::default_initializable<bc::basic_byte_string<A>> &&
                                    !std::default_initializable<bc::basic_integer<A>> &&
                                    !std::default_initializable<bc::basic_array<A>> &&
                                    !std::default_initializable<bc::basic_object<A>> &&
                                    !std::default_initializable<bc::basic_value<A>> &&
                                    std::constructible_from<bc::basic_byte_string<A>, A const&> &&
                                    std::constructible_from<bc::basic_integer<A>, A const&> &&
                                    std::constructible_from<bc::basic_array<A>, A const&> &&
                                    std::constructible_from<bc::basic_object<A>, A const&> &&
                                    std::constructible_from<bc::basic_value<A>, A const&>;

static_assert(allocator_contract<supplied_allocator<std::byte>>);

}  // namespace

#if defined(WEBCPP_TARGET_NATIVE) && !defined(WEBCPP_BENCODE_NO_EXCEPTIONS)
#include <boost/interprocess/allocators/allocator.hpp>
#include <boost/interprocess/managed_external_buffer.hpp>

#include <cstring>

static void remap() {
    namespace bip = boost::interprocess;
    using segment = bip::managed_external_buffer;
    using allocator = bip::allocator<std::byte, segment::segment_manager>;
    static_assert(allocator_contract<allocator>);
    using scalar = bc::basic_value<allocator>;
    using key = bc::basic_byte_string<allocator>;
    using map = bc::basic_object<allocator>;
    using array = bc::basic_array<allocator>;
    alignas(std::max_align_t) std::array<std::byte, 16384> pool{}, mirror{};
    constexpr auto digits = "1844674407370955161600000000000000000000000";
    {
        segment first(bip::create_only, pool.data(), pool.size());
        allocator a(first.get_segment_manager());
        auto* root = first.construct<map>("root")(a);
        array children(a);
        auto n = bc::basic_integer<allocator>::from_decimal(digits, a);
        BOOST_TEST(n.has_value());
        BOOST_TEST(children.push_back(scalar{std::move(*n)}));
        BOOST_TEST(children.push_back(scalar{"binary", a}));
        BOOST_TEST(root->insert(key{"k", a}, scalar{std::move(children)}));
        std::memcpy(mirror.data(), pool.data(), pool.size());
        BOOST_TEST(first.destroy<map>("root"));
    }
    pool.fill(std::byte{0});
    segment second(bip::open_only, mirror.data(), mirror.size());
    auto* root = second.find<map>("root").first;
    BOOST_TEST(root != nullptr);
    if (root) {
        auto const& children = *root->at("k")->if_array();
        BOOST_TEST(children.get_allocator().get_segment_manager() == second.get_segment_manager());
        BOOST_TEST(children.front().if_integer()->decimal() == digits);
        BOOST_TEST(bc::as_text(children.back().if_byte_string()->view()) == "binary");
        BOOST_TEST(second.destroy<map>("root"));
    }
}
#endif

int main() {
#if defined(WEBCPP_TARGET_NATIVE) && !defined(WEBCPP_BENCODE_NO_EXCEPTIONS)
    remap();
#endif
    using allocator = std::pmr::polymorphic_allocator<std::byte>;
    using scalar = bc::basic_value<allocator>;
    using key = bc::basic_byte_string<allocator>;
    using map = bc::basic_object<allocator>;
    using array = bc::basic_array<allocator>;
    std::array<std::byte, 8192> pool1{}, pool2{};
    std::pmr::monotonic_buffer_resource first(pool1.data(), pool1.size(),
                                              std::pmr::null_memory_resource());
    std::pmr::monotonic_buffer_resource second(pool2.data(), pool2.size(),
                                               std::pmr::null_memory_resource());
    allocator a(&first), b(&second);
    // Instantiate the PMR object before its recursive value is complete.
    // Boost.Container 1.93 exposed an eager allocator-traits query here.
    map m(a);
    constexpr auto text = "a string longer than a short string buffer";
    BOOST_TEST(m.insert(key{text, b}, scalar{text, b}));
    BOOST_TEST(m.begin()->first.get_allocator() == a);
    BOOST_TEST(m.begin()->second.get_allocator() == a);
    array values(a);
    BOOST_TEST(values.push_back(scalar{std::move(m)}));
    scalar source{std::move(values)};
    scalar copy(source, b);
    BOOST_TEST(copy == source);
    auto const& pair = *copy.if_array()->front().if_object()->begin();
    BOOST_TEST(pair.first.get_allocator() == b);
    BOOST_TEST(pair.second.get_allocator() == b);
    scalar dest(a);
    dest = std::move(copy);
    BOOST_TEST(dest.get_allocator() == a);
    BOOST_TEST(dest == source);
    BOOST_TEST(dest.if_array()->front().if_object()->begin()->first.get_allocator() == a);

#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    array full{allocator(std::pmr::null_memory_resource())};
    auto r = full.push_back(scalar{1, a});
    BOOST_TEST(!r && r.error().code == bc::errc::allocation_failure);
    BOOST_TEST(full.empty());
#endif
    return boost::report_errors();
}
