// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_JSON_SCHEMA_DETAIL_JSON_HASH_HPP
#define WEBCPP_JSON_SCHEMA_DETAIL_JSON_HASH_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/json/reads.hpp>
#include <webcpp/json_schema/detail/memory/inline_stack.hpp>
#include <webcpp/json_schema/detail/numbers/arithmetic.hpp>
#include <webcpp/json_schema/detail/numbers/decompose.hpp>
#include <webcpp/json_schema/numbers/number.hpp>

#include <boost/json/value.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory_resource>
#include <optional>
#include <string_view>

namespace webcpp::json_schema::detail {

/** The hash of a JSON value, and what the value weighs. */
struct value_hash {
    /** The hash: the same for two values that @ref equal says are the same. */
    std::uint64_t bits = 0;

    /**
     One for each value in it, itself too, and one for each byte of its strings and of its members'
     names: the same for two equal values, and the most that comparing the value with another reads.
    */
    std::size_t weight = 0;
};

/** `x`, each bit of it spread over all of the result's: the finalizer of splitmix64. */
constexpr std::uint64_t spread(std::uint64_t x) noexcept {
    x = (x ^ (x >> 30U)) * 0xBF58'476D'1CE4'E5B9U;
    x = (x ^ (x >> 27U)) * 0x94D0'49BB'1331'11EBU;
    return x ^ (x >> 31U);
}

/** The hash of what `next` tells after `sofar`: the order counts. */
constexpr std::uint64_t followed_by(std::uint64_t sofar, std::uint64_t next) noexcept {
    return spread(sofar + 0x9E37'79B9'7F4A'7C15U + spread(next));
}

/** What a hash tells first of a value, so that an empty array and an empty object differ. */
enum class hashed_kind : std::uint8_t {
    /** The null. */
    null,

    /** A boolean, then its value. */
    boolean,

    /** A finite number, then the decimal it denotes. */
    number,

    /** An infinity or a NaN, then which of the two, and its sign. */
    non_finite,

    /** A string, then its text. */
    string,

    /** An array, then its elements in their order. */
    array,

    /** An object, then its members in any order. */
    object,
};

/** The hash of a number, by the decimal it denotes: one for `1` and `1.0`, and for either zero. */
inline std::uint64_t hash_number(std::uint64_t at, const decomposed& d) noexcept {
    const magnitude m = normalize(d);
    const uint128 coefficient = from_u128(m.coefficient);
    const bool negative = d.negative && m.coefficient != 0U;
    at = followed_by(at, coefficient.low);
    at = followed_by(at, coefficient.high);
    at = followed_by(at, static_cast<std::uint64_t>(m.exponent));
    return followed_by(at, negative ? 1 : 0);
}

/** A value still to hash. */
struct hash_step {
    /** The value. */
    const boost::json::value* value;

    /** The hash of where it is: the indexes and the names from the root to it. */
    std::uint64_t place;
};

/** The values still to hash, the first 32 inline. */
using hash_stack = inline_stack<hash_step, 32>;

/** The hash of the text `s`. */
inline std::uint64_t hash_text(std::string_view s) noexcept {
    return std::hash<std::string_view>()(s);
}

/** Takes `n` from `left`, unless it holds less. */
inline bool take(std::size_t& left, std::size_t n) noexcept {
    if (n > left) {
        return false;
    }
    left -= n;
    return true;
}

/** Pushes the items of `items`, each at its index in what is at `place`. */
template <class Reads>
bool push_items(const boost::json::array& items, std::uint64_t place, std::size_t left,
                hash_stack& work, Reads& reads) {
    if (items.size() > left) {
        return false;  // each weighs one at least
    }
    reads.items(items.size());
    std::uint64_t i = 0;
    for (const boost::json::value& item : items) {
        work.push_back({.value = &item, .place = followed_by(place, i++)});
    }
    return true;
}

/** Pushes the members of `members`, each at its name in what is at `place`. */
template <class Reads>
bool push_members(const boost::json::object& members, std::uint64_t place, std::size_t& left,
                  hash_stack& work, Reads& reads) {
    if (members.size() > left) {
        return false;
    }
    for (const auto& member : members) {
        const std::string_view name = member.key();
        if (!take(left, name.size())) {
            return false;
        }
        reads.name(name);
        work.push_back({.value = &member.value(), .place = followed_by(place, hash_text(name))});
    }
    return true;
}

/**
 The hash of a value without its items or members, which it pushes; nothing when what it holds
 weighs more than `left`, from which it takes the text's bytes. `number_of` gives the decimal a
 number denotes, and nothing for any other value.
*/
template <class NumberOf, class Reads>
std::optional<std::uint64_t> hash_one(const hash_step& s, std::size_t& left, hash_stack& work,
                                      NumberOf& number_of, Reads& reads) {
    const auto at = [&](hashed_kind kind) {
        return followed_by(s.place, static_cast<std::uint64_t>(kind));
    };
    const boost::json::value& v = *s.value;
    reads.value(v);
    if (const auto number = number_of(v)) {
        return hash_number(at(hashed_kind::number), *number);
    }
    switch (v.kind()) {
        case boost::json::kind::bool_:
            return followed_by(at(hashed_kind::boolean), v.get_bool() ? 1 : 0);
        case boost::json::kind::string: {
            const std::string_view text = v.get_string();
            if (!take(left, text.size())) {
                return std::nullopt;
            }
            return followed_by(at(hashed_kind::string), hash_text(text));
        }
        case boost::json::kind::array: {
            const std::uint64_t place = at(hashed_kind::array);
            return push_items(v.get_array(), place, left, work, reads) ? std::optional(place)
                                                                       : std::nullopt;
        }
        case boost::json::kind::object: {
            const std::uint64_t place = at(hashed_kind::object);
            return push_members(v.get_object(), place, left, work, reads) ? std::optional(place)
                                                                          : std::nullopt;
        }
        case boost::json::kind::double_: {  // an infinity or a NaN: every other was decomposed
            const double d = v.get_double();
            const std::uint64_t kind =
                followed_by(at(hashed_kind::non_finite), std::isnan(d) ? 1 : 0);
            return followed_by(kind, d < 0 ? 1 : 0);
        }
        default: return at(hashed_kind::null);
    }
}

/**
 The hash of `v` as a JSON value, consistent with @ref equal. A number's is its decimal's, whatever
 its form, and an object's does not depend on the order of its members.

 It is the sum of the hashes of the values in it, each with the hash of its place, so that the walk
 is iterative and needs no value's hash before another's. It stops as soon as the value weighs more
 than `most`: a value heavier than every one of a set is in none of it, and reading it whole would
 cost what comparing it never did.

 @param v The value.
 @param scratch The resource of the walk's stack, past its first 32 values.
 @param most The most that `v` may weigh.
 @param number_of The decimal that a number denotes, and nothing for any other value.
 @param reads What is told of each value, name and array read (reads.hpp).
 @return The hash, or nothing when `v` weighs more than `most`.
 @throws std::bad_alloc When the resource throws it; without exceptions, the program ends.
*/
template <class NumberOf, class Reads = uncounted_reads>
std::optional<value_hash> hash(const boost::json::value& v, std::pmr::memory_resource& scratch,
                               std::size_t most, NumberOf number_of, Reads reads = {}) {
    hash_stack work{std::pmr::polymorphic_allocator<hash_step>(&scratch)};
    work.push_back({.value = &v, .place = 0});
    std::size_t left = most;
    std::uint64_t bits = 0;
    while (!work.empty()) {
        const hash_step s = work.back();
        work.pop_back();
        if (!take(left, 1)) {
            return std::nullopt;
        }
        const auto one = hash_one(s, left, work, number_of, reads);
        if (!one) {
            return std::nullopt;
        }
        bits += *one;
    }
    return value_hash{.bits = bits, .weight = most - left};
}

/** The hash of `v`, of the numbers its Boost.JSON values hold. */
inline std::optional<value_hash> hash(const boost::json::value& v,
                                      std::pmr::memory_resource& scratch,
                                      std::size_t most = std::numeric_limits<std::size_t>::max()) {
    return hash(v, scratch, most, [](const boost::json::value& n) { return decompose_value(n); });
}

}  // namespace webcpp::json_schema::detail

#endif  // WEBCPP_JSON_SCHEMA_DETAIL_JSON_HASH_HPP
