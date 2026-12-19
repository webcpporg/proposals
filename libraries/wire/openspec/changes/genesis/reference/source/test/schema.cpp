// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// Schema discovery, name precedence, collisions and precomputed orders.

#include <webcpp/wire.hpp>

#include <boost/core/lightweight_test.hpp>
#include <boost/describe.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace wire = webcpp::wire;
using namespace std::string_view_literals;

namespace model {
struct file_entry {
    std::string name;
    std::uint64_t size{};
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

struct collides {
    int a{};
    int b{};
};
BOOST_DESCRIBE_STRUCT(collides, (), (a, b))

struct keys {
    int zero{};
    int empty{};
    int high{};
};
BOOST_DESCRIBE_STRUCT(keys, (), (zero, empty, high))

struct hidden {
    int visible{};

private:
    int secret_{};
    BOOST_DESCRIBE_CLASS(hidden, (), (visible), (), (secret_))
};

struct cycle {
    std::vector<cycle> children;
};
BOOST_DESCRIBE_STRUCT(cycle, (), (children))
}  // namespace model

template <>
inline constexpr std::string_view webcpp::wire::field_name<&model::file_entry::size> = "length";
template <>
inline constexpr std::string_view webcpp::wire::field_name<&model::collides::b> = "a";
template <>
inline constexpr std::string_view webcpp::wire::field_name<&model::keys::zero> = "a\0b"sv;
template <>
inline constexpr std::string_view webcpp::wire::field_name<&model::keys::empty> = ""sv;
template <>
inline constexpr std::string_view webcpp::wire::field_name<&model::keys::high> = "\xff"sv;

namespace {

/** A binding with integer and string leaves and no format override. */
struct plain {
    template <class T>
    static constexpr bool leaf = std::same_as<T, std::string> || std::same_as<T, std::uint64_t> ||
                                 std::same_as<T, int>;
    template <class K>
    static constexpr bool map_key = std::same_as<K, std::string>;
};

/** A binding whose own override wins over the shared name. */
struct renaming : plain {
    template <auto Member>
    static constexpr std::string_view override_name = {};
};
}  // namespace

template <>
constexpr std::string_view renaming::override_name<&model::file_entry::size> = "len";

int main() {
    using S = wire::record_schema<model::file_entry, plain>;
    static_assert(S::count == 2);
    static_assert(S::declared[0] == "name" && S::declared[1] == "length");
    static_assert(S::unique);
    // Bencode order: "length" < "name". Deterministic CBOR order: "name" (4) < "length" (6).
    static_assert(S::permutation(wire::key_order::bytewise)[0] == 1);
    static_assert(S::permutation(wire::key_order::length_first)[0] == 0);
    static_assert(S::permutation(wire::key_order::declaration)[0] == 0);
    static_assert(S::find("length") == 1 && S::find("name") == 0 && S::find("size") == S::npos);

    // Precedence: a format override, then the shared name, then the identifier.
    using R = wire::record_schema<model::file_entry, renaming>;
    static_assert(R::declared[1] == "len");

    // A post-rename collision makes the schema ineligible.
    static_assert(!wire::record_schema<model::collides, plain>::unique);
    static_assert(!wire::source_for<model::collides, plain>);
    static_assert(wire::source_for<model::file_entry, plain>);
    static_assert(wire::destination_for<std::vector<model::file_entry>, plain>);
    static_assert(wire::destination_for<std::map<std::string, model::file_entry>, plain>);

    // Embedded zeroes, an explicit empty name and high bytes keep their meaning.
    using K = wire::record_schema<model::keys, plain>;
    static_assert(K::declared[0].size() == 3 && K::declared[1].empty() && K::declared[1].data());
    constexpr auto& bytewise = K::permutation(wire::key_order::bytewise);
    static_assert(K::declared[bytewise[0]].empty());
    static_assert(K::declared[bytewise[2]] == "\xff"sv);
    static_assert(K::find(""sv) == 1 && K::find("a\0b"sv) == 0 && K::find("a"sv) == K::npos);

    // Private described members, cycles and unsupported leaves are rejected.
    static_assert(!wire::source_for<model::hidden, plain>);
    static_assert(!wire::source_for<model::cycle, plain>);
    static_assert(!wire::source_for<std::vector<double>, plain>);
    static_assert(!wire::source_for<std::map<int, int>, plain>);

    BOOST_TEST_EQ(S::find("length"), 1u);
    return boost::report_errors();
}
