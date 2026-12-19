// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The shared application schema of the Wire mission: a file entry whose
// `size` member is renamed `length` for every format with
// wire::field_name, and a manifest nesting a sequence of entries and a
// dynamic map of tags. Also helpers to read every input path of the
// mapping, so tests compare them with one call.

#ifndef WEBCPP_UBJSON_TEST_MODEL_HPP
#define WEBCPP_UBJSON_TEST_MODEL_HPP

#include "support.hpp"

#include <webcpp/ubjson.hpp>

#include <webcpp/wire/cursor.hpp>
#include <webcpp/wire/names.hpp>

#include <boost/describe.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace model {

struct file_entry {
    std::string name;
    std::uint64_t size{};
    bool operator==(file_entry const&) const = default;
};
BOOST_DESCRIBE_STRUCT(file_entry, (), (name, size))

struct manifest {
    std::vector<file_entry> files;
    std::unordered_map<std::string, std::string> tags;
    bool operator==(manifest const&) const = default;
};
BOOST_DESCRIBE_STRUCT(manifest, (), (files, tags))

}  // namespace model

template <>
inline constexpr std::string_view webcpp::wire::field_name<&model::file_entry::size> = "length";

namespace test {

/** The outcome of one typed read. */
template <class T>
struct typed {
    T value{};
    code error;
};

/** parse_into over the whole input. */
template <class T>
typed<T> read_parse(ub::byte_view in, ub::parse_options const& o = {},
                    webcpp::wire::project_options p = {}) {
    typed<T> r;
    ub::parse_into(r.value, in, r.error, o, p);
    return r;
}

/** parser_for with the input split once at k, final at the end. */
template <class T>
typed<T> read_split(ub::byte_view in, std::size_t k, ub::parse_options const& o = {},
                    webcpp::wire::project_options p = {}) {
    typed<T> r;
    ub::parser_for<T> parser(o, &r.value, p);
    auto n = parser.write_some(true, in.first(k), r.error);
    if (!r.error && !parser.done())
        n += parser.write_some(false, in.subspan(n), r.error);
    if (!r.error) {
        auto const rest = in.subspan(n);
        if (ub::detail::leading_noops(rest) != rest.size())
            r.error = ub::errc::trailing_data;
    }
    return r;
}

/** A cursor driving the typed reader through wire::drive. */
template <class T>
typed<T> read_cursor(ub::byte_view in, ub::parse_options const& o = {},
                     webcpp::wire::project_options p = {}) {
    typed<T> r;
    // wire::drive cannot see a failure while priming: a failed cursor is
    // simply done. The constructor overload with an error code reports it.
    ub::cursor c(in, r.error, o);
    if (r.error)
        return r;
    ub::adapters::typed_reader<T> reader(r.value, p);
    // The reader stops after its root's last event, which the pump consumes:
    // the single-root cursor then checks that only no-op bytes follow.
    webcpp::wire::drive(c, reader, r.error);
    if (!r.error && (!c.done() || !reader.done()))
        r.error = ub::errc::incomplete;
    return r;
}

/** parse_view then adapters::project. */
template <class T>
typed<T> read_view(ub::byte_view in, ub::parse_options const& o = {},
                   webcpp::wire::project_options p = {}) {
    typed<T> r;
    auto doc = ub::parse_view(in, o);
    if (!doc) {
        r.error = doc.error().code;
        return r;
    }
    ub::adapters::project(doc->root(), r.value, r.error, p);
    return r;
}

}  // namespace test

#endif  // WEBCPP_UBJSON_TEST_MODEL_HPP
