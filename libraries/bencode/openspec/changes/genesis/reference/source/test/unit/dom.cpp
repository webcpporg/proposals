// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/value.hpp>

#include <boost/core/lightweight_test.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <memory_resource>
#include <ranges>
#include <utility>

namespace bc = webcpp::bencode;

namespace {

class counting_resource final : public std::pmr::memory_resource {
    void* do_allocate(std::size_t n, std::size_t align) override {
        ++calls;
        return std::pmr::new_delete_resource()->allocate(n, align);
    }

    void do_deallocate(void* p, std::size_t n, std::size_t align) override {
        std::pmr::new_delete_resource()->deallocate(p, n, align);
    }

    bool do_is_equal(std::pmr::memory_resource const& other) const noexcept override {
        return this == &other;
    }

public:
    std::size_t calls{};
};

template <class T>
struct tracked_allocator {
    using value_type = T;
    std::size_t* calls;

    T* allocate(std::size_t n) { return std::allocator<T>{}.allocate(n); }

    void deallocate(T* p, std::size_t n) { std::allocator<T>{}.deallocate(p, n); }

    void construct(T* p, T const& source) {
        ++*calls;
        std::construct_at(p, source);
    }

    bool operator==(tracked_allocator const&) const = default;
};

void binary_storage() {
    static_assert(std::ranges::contiguous_range<bc::byte_string const>);
    std::size_t counted = 0;
    using tracked = tracked_allocator<std::byte>;
    bc::basic_byte_string<tracked> hooked{"x\0y", tracked{&counted}};
    BOOST_TEST_EQ(counted, 3u);
    BOOST_TEST(hooked[1] == std::byte{0});
    using alloc = std::pmr::polymorphic_allocator<std::byte>;
    using bytes = bc::basic_byte_string<alloc>;
    counting_resource first, second;
    alloc a(&first), b(&second);
    bytes small{"a\0b", a};
    BOOST_TEST_EQ(first.calls, 0u);
    BOOST_TEST(small.size() == 3 && small[1] == std::byte{0});
    std::array<std::byte, 258> input{};
    for (std::size_t i = 0; i < 256; ++i)
        input[i + 1] = static_cast<std::byte>(i);
    for (std::size_t n = 0; n <= input.size(); ++n) {
        auto span = bc::bytes_view(input).first(n);
        bytes original(span, a);
        bytes copy(original, b);
        BOOST_TEST(copy == original);
        BOOST_TEST(copy.get_allocator() == b);
        bytes moved(std::move(copy), a);
        BOOST_TEST(moved.get_allocator() == a);
        auto& alias = moved;
        moved = std::move(alias);
        BOOST_TEST(std::ranges::equal(moved, span));
        BOOST_TEST(moved.view().size() == n);
        if (n) {
            BOOST_TEST(moved.view().data() != original.view().data());
            BOOST_TEST(moved.view().data() != input.data());
            BOOST_TEST(&moved[n - 1] == &moved.view()[n - 1]);
        }
    }
    BOOST_TEST(first.calls > 0 && second.calls > 0);
}

}  // namespace

int main() {
    binary_storage();
    bc::value zero;
    BOOST_TEST(zero.is_integer());
    BOOST_TEST(!zero.if_list());
    BOOST_TEST(!zero.try_as_byte_string());
    BOOST_TEST(zero.if_integer()->decimal() == "0");
    auto large = bc::integer::from_decimal("18446744073709551616");
    BOOST_TEST(large && large->decimal() == "18446744073709551616");
    BOOST_TEST(!large->to<std::uint64_t>());
    BOOST_TEST(!bc::integer{-1}.to<std::uint64_t>());
    BOOST_TEST(bc::integer{(std::numeric_limits<std::int64_t>::min)()}.decimal() ==
               "-9223372036854775808");
    BOOST_TEST(bc::integer{(std::numeric_limits<std::uint64_t>::max)()}.decimal() ==
               "18446744073709551615");
    for (auto input : {"", "-", "-0", "+1", "01", "-03", "1 ", "1.0"}) {
        BOOST_TEST(!bc::integer::from_decimal(input));
    }
    bc::byte_string nul{"a\0b"};
    BOOST_TEST(nul.size() == 3);
    BOOST_TEST(nul.view()[1] == std::byte{0});
    bc::dictionary dict;
    for (auto name : {"b", "aa", "\xff", "\x80", "a", ""}) {
        BOOST_TEST(dict.insert(bc::byte_string{std::string_view{name}}, bc::value{42}));
    }
    BOOST_TEST(!dict.insert(bc::byte_string{"a"}, bc::value{17}));
    BOOST_TEST(dict.size() == 6);
    BOOST_TEST(!dict.contains("missing"));
    BOOST_TEST(dict.find("a")->second == bc::value{42});
    std::array<std::string_view, 6> names{"", "a", "aa", "b", "\x80", "\xff"};
    BOOST_TEST(std::ranges::equal(dict | std::views::keys, names, {},
                                  [](auto const& key) { return bc::as_text(key.view()); }));
    bc::dictionary embedded;
    BOOST_TEST(embedded.insert(nul, bc::value{17}));
    BOOST_TEST(embedded.contains("a\0b"));
    BOOST_TEST(embedded.count("a\0b") == 1);
    BOOST_TEST(embedded.at("a\0b"));
    BOOST_TEST(embedded.find("a\0b") != embedded.end());
    BOOST_TEST(embedded.erase("a\0b") == 1);
    BOOST_TEST(embedded.empty());
    auto copy = dict;
    BOOST_TEST(dict.insert_or_assign(bc::byte_string{"a"}, bc::value{17}));
    BOOST_TEST(copy.find("a")->second == bc::value{42});
    BOOST_TEST(copy != dict);

    bc::list items;
    BOOST_TEST(items.reserve(4));
    BOOST_TEST(items.push_back(bc::value{dict}));
    BOOST_TEST(items.push_back(bc::value{nul}));
    BOOST_TEST(items.front().is_dictionary());
    BOOST_TEST(items.back().is_byte_string());
    BOOST_TEST(items.rbegin()->is_byte_string());
    BOOST_TEST(!items.at(2));
    BOOST_TEST(std::ranges::find(items, bc::value{nul}) == items.begin() + 1);

    bc::value nested;
    for (std::size_t level = 0; level != 256; ++level) {
        bc::list wrapper;
        BOOST_TEST(wrapper.push_back(std::move(nested)));
        nested = bc::value{std::move(wrapper)};
    }
    bc::list rejected;
    BOOST_TEST(!rejected.push_back(nested));
    BOOST_TEST(rejected.empty());
    BOOST_TEST(nested.depth() == 256);
    // Exercise every whole-tree operation on a small target stack, including
    // replacement and teardown of a nonempty, deeply nested destination.
    auto duplicate = nested;
    BOOST_TEST(duplicate == nested);
    bc::value mixed{12};
    for (unsigned i = 0; i != 128; ++i) {
        bc::dictionary inner;
        BOOST_TEST(inner.insert(bc::byte_string{"a"}, bc::value{i}));
        BOOST_TEST(inner.insert(bc::byte_string{"b"}, std::move(mixed)));
        bc::list outer;
        BOOST_TEST(outer.push_back(bc::value{std::move(inner)}));
        BOOST_TEST(outer.push_back(bc::value{i}));
        mixed = bc::value{std::move(outer)};
    }
    BOOST_TEST(mixed != duplicate);
    duplicate = mixed;
    BOOST_TEST(duplicate.depth() == bc::dom_max_depth);
    BOOST_TEST(duplicate == mixed);
    mixed = bc::value{1};
    BOOST_TEST(duplicate.depth() == bc::dom_max_depth);
    BOOST_TEST(duplicate != mixed);
    return boost::report_errors();
}
