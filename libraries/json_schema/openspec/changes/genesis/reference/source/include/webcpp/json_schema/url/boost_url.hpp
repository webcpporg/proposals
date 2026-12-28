// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The default URL policy, over Boost.URL.

 Boost.URL reads the URIs. RFC 3986's pseudocode joins them. In Boost 1.92
 `boost::urls::resolve` merges the path of a reference that
 has the base's scheme, keeps a `..` that leads a path, and fails an assertion for a base such as
 `x:%7e` and a reference with an authority: a schema's text must not reach that.

 @see "Customization", in the guide.
*/
#ifndef WEBCPP_JSON_SCHEMA_URL_BOOST_URL_HPP
#define WEBCPP_JSON_SCHEMA_URL_BOOST_URL_HPP

#include <webcpp/json_schema/config.hpp>

#include <webcpp/json_schema/detail/uri/dot_segments.hpp>
#include <webcpp/json_schema/detail/uri/rfc3986.hpp>

#include <boost/static_string/static_string.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/result.hpp>
#include <boost/url/authority_view.hpp>
#include <boost/url/grammar/ci_string.hpp>
#include <boost/url/grammar/error.hpp>
#include <boost/url/grammar/hexdig_chars.hpp>
#include <boost/url/parse.hpp>
#include <boost/url/url_view.hpp>
#include <boost/url/url_view_base.hpp>

#include <cstddef>
#include <string_view>

namespace webcpp::json_schema {

/**
 The default URL policy: a URI read by Boost.URL, resolved and normalized as RFC 3986 specifies.

 A reference is RFC 3986's, without the extensions Boost.URL reads too: no `[` in a query, no
 second `#`, no zone identifier. Resolution does all its work in `out` without allocation.
 A program that uses it links Boost.URL's compiled part through `/webcpp/json_schema//json_schema`.

 @tparam Capacity The longest URI, in bytes.
 @see "Customization", in the guide.
*/
template <std::size_t Capacity = 4096>
struct boost_url {
    /** The longest URI, in bytes. */
    static constexpr std::size_t capacity = Capacity;

    /**
     Resolves `ref` against `base` and normalizes the result: its scheme and its host in lower
     case, its escapes in upper case, unreserved octets decoded, and dot segments removed.

     The fragment is the reference's; the base's is ignored.

     @param base An absolute URI, a fragment allowed. It must not be a view into `out`.
     @param ref The reference. It must not be a view into `out`.
     @param out The resolved URI; empty after an error.
     @return Nothing, or an error: `boost::system::errc::value_too_large` when the URI, before its
     dot segments are removed, is longer than `Capacity`; another one when `base` is no URI or `ref`
     no URI reference.
    */
    static boost::system::result<void> resolve(
        std::string_view base, std::string_view ref,
        boost::static_strings::static_string<Capacity>& out) {
        out.clear();
        if (!is_absolute(base) || !detail::is_uri_reference(ref)) {
            return make_error_code(boost::urls::grammar::error::mismatch);
        }
        const auto b = boost::urls::parse_uri(base);
        const auto r = boost::urls::parse_uri_reference(ref);
        if (!b || !r) {
            return make_error_code(boost::urls::grammar::error::mismatch);
        }
        if (!write(joined(*b, *r), out)) {
            return make_error_code(boost::system::errc::value_too_large);
        }
        return {};
    }

    /**
     Whether `ref` is a URI, one with a scheme; its fragment is allowed.

     @param ref The reference.
     @return Whether it is one.
    */
    static bool is_absolute(std::string_view ref) noexcept {
        return detail::rfc3986::reference(ref, false, true);
    }

private:
    using buffer = boost::static_strings::static_string<Capacity>;

    /** A URI's components, views into what they were read from. */
    struct components {
        /** The components of `u`. */
        explicit components(const boost::urls::url_view_base& u) noexcept
            : scheme(u.scheme()),
              authority(u.authority()),
              path(u.encoded_path()),
              query(u.encoded_query()),
              fragment(u.encoded_fragment()),
              has_authority(u.has_authority()),
              has_query(u.has_query()),
              has_fragment(u.has_fragment()) {}

        std::string_view scheme;
        boost::urls::authority_view authority;
        /** What a merge puts before `path` (5.2.3): the base's path up to its last `/`. */
        std::string_view directory;
        std::string_view path;
        std::string_view query;
        std::string_view fragment;
        bool has_authority;
        bool has_query;
        bool has_fragment;
    };

    /** RFC 3986 5.2.2, strict: the target's components, its dot segments still there. */
    static components joined(const boost::urls::url_view& base, const boost::urls::url_view& ref) {
        components t(ref);
        if (ref.has_scheme()) {
            return t;
        }
        const components b(base);
        t.scheme = b.scheme;
        if (t.has_authority) {
            return t;
        }
        t.has_authority = b.has_authority;
        t.authority = b.authority;
        if (t.path.empty()) {
            t.path = b.path;
            if (!t.has_query) {
                t.has_query = b.has_query;
                t.query = b.query;
            }
        } else if (!t.path.starts_with('/')) {
            t.directory = b.has_authority && b.path.empty()
                              ? std::string_view("/")
                              : b.path.substr(0, b.path.rfind('/') + 1);
        }
        return t;
    }

    /**
     Writes `u` to the empty `out` with syntax-based normalization (6.2.2).

     @return False, and `out` empty, when `u` with its dot segments is longer than `Capacity`.
    */
    static bool write(const components& u, buffer& out) {
        const std::size_t size =
            u.scheme.size() + 1 + (u.has_authority ? 2 + u.authority.buffer().size() : 0) +
            u.directory.size() + u.path.size() + (u.has_query ? 1 + u.query.size() : 0) +
            (u.has_fragment ? 1 + u.fragment.size() : 0);
        if (size > Capacity) {
            return false;
        }
        append_normalized(out, u.scheme, true);
        out.append(":");
        if (u.has_authority) {
            out.append("//");
            if (u.authority.has_userinfo()) {
                append_normalized(out, u.authority.encoded_userinfo());
                out.append("@");
            }
            append_normalized(out, u.authority.encoded_host(), true);
            if (u.authority.has_port()) {
                out.append(":");
                out.append(u.authority.port());
            }
        }
        const std::size_t start = out.size();
        out.append(u.directory);
        out.append(u.path);
        // Decode unreserved octets first so a dot and its escape take part in the same removal.
        normalize_octets(out, start);
        out.resize(start + detail::remove_dot_segments(out.data() + start, out.size() - start));
        if (!u.has_authority && std::string_view(out).substr(start).starts_with("//")) {
            // Without it the path would read as an authority. It fits: such a path lost a dot
            // segment of two bytes or more.
            out.insert(start, "/.");
        }
        if (u.has_query) {
            out.append("?");
            append_normalized(out, u.query);
        }
        if (u.has_fragment) {
            out.append("#");
            append_normalized(out, u.fragment);
        }
        return true;
    }

    /** Appends a parsed component, then normalizes it in place. */
    static void append_normalized(buffer& out, std::string_view part, bool lowercase = false) {
        const std::size_t start = out.size();
        out.append(part);
        normalize_octets(out, start, lowercase);
    }

    /**
     Normalizes a component at the end of `out`. Its percent escapes were checked by the parser.

     Only unreserved octets decode: even a reserved character allowed in this component can
     delimit parts of its scheme's syntax (RFC 3986 2.2).
    */
    static void normalize_octets(buffer& out, std::size_t start, bool lowercase = false) {
        using boost::urls::grammar::hexdig_value;
        using boost::urls::grammar::to_lower;
        using boost::urls::grammar::to_upper;
        std::size_t write = start;
        const char* const end = out.data() + out.size();
        for (const char* read = out.data() + start; read != end; ++read) {
            char c = *read;
            if (c == '%') {
                const char high = read[1];
                const char low = read[2];
                read += 2;
                c = static_cast<char>((16 * hexdig_value(high)) + hexdig_value(low));
                if (!detail::rfc3986::unreserved(c)) {
                    out[write++] = '%';
                    out[write++] = to_upper(high);
                    out[write++] = to_upper(low);
                    continue;
                }
            }
            out[write++] = lowercase ? to_lower(c) : c;
        }
        out.resize(write);
    }
};

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_URL_BOOST_URL_HPP
