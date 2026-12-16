// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/**
 The default URL policy, over Boost.URL.

 Boost.URL reads the URIs and normalizes the result. What joins the two is RFC 3986's own
 pseudocode, not `boost::urls::resolve`, which in Boost 1.92 merges the path of a reference that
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
#include <boost/url/grammar/error.hpp>
#include <boost/url/parse.hpp>
#include <boost/url/static_url.hpp>
#include <boost/url/url_view.hpp>
#include <boost/url/url_view_base.hpp>

#include <cstddef>
#include <string_view>

namespace webcpp::json_schema {

/**
 The default URL policy: a URI read and normalized by Boost.URL, resolved as a strict parser does.

 A reference is RFC 3986's, without the extensions Boost.URL reads too: no `[` in a query, no
 second `#`, no zone identifier. Nothing is allocated: the work is done in `out` and in a buffer of
 `Capacity` bytes on the stack. A program that uses it links Boost.URL's compiled part, which
 `/webcpp/json_schema//json_schema` brings.

 @tparam Capacity The longest URI, in bytes.
 @see "Customization", in the guide.
*/
template <std::size_t Capacity = 4096>
struct boost_url {
    /** The longest URI, in bytes. */
    static constexpr std::size_t capacity = Capacity;

    /**
     Resolves `ref` against `base` and normalizes the result: its scheme and its host in lower
     case, its escapes in upper case, a needless escape decoded, and no dot segment.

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
        const auto whole = boost::urls::parse_uri(out);
        if (!whole) {
            out.clear();
            return whole.error();
        }
        // No longer than `out`, and normalizing never lengthens it, so static_url never raises.
        boost::urls::static_url<Capacity> normal(*whole);
        normal.normalize();
        // Written again for the dots that were escapes, whose leading ".." Boost.URL keeps.
        static_cast<void>(write(components(normal), out));
        return {};
    }

    /** Whether `ref` is a URI, one with a scheme; its fragment is allowed. */
    static bool is_absolute(std::string_view ref) noexcept {
        return detail::rfc3986::reference(ref, false, true);
    }

private:
    /** A URI's components, views into what they were read from. */
    struct components {
        /** The components of `u`. */
        explicit components(const boost::urls::url_view_base& u) noexcept
            : scheme(u.scheme()),
              authority(u.encoded_authority()),
              path(u.encoded_path()),
              query(u.encoded_query()),
              fragment(u.encoded_fragment()),
              has_authority(u.has_authority()),
              has_query(u.has_query()),
              has_fragment(u.has_fragment()) {}

        std::string_view scheme;
        std::string_view authority;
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
     Writes `u` to `out`, its dot segments removed (5.2.4 and 5.3).

     @return False, and `out` empty, when `u` with its dot segments is longer than `Capacity`.
    */
    static bool write(const components& u, boost::static_strings::static_string<Capacity>& out) {
        out.clear();
        const std::size_t size =
            u.scheme.size() + 1 + (u.has_authority ? 2 + u.authority.size() : 0) +
            u.directory.size() + u.path.size() + (u.has_query ? 1 + u.query.size() : 0) +
            (u.has_fragment ? 1 + u.fragment.size() : 0);
        if (size > Capacity) {
            return false;
        }
        out.append(u.scheme);
        out.append(":");
        if (u.has_authority) {
            out.append("//");
            out.append(u.authority);
        }
        const std::size_t start = out.size();
        out.append(u.directory);
        out.append(u.path);
        out.resize(start + detail::remove_dot_segments(out.data() + start, out.size() - start));
        if (!u.has_authority && std::string_view(out).substr(start).starts_with("//")) {
            // Without it the path would read as an authority. It fits: such a path lost a dot
            // segment of two bytes or more.
            out.insert(start, "/.");
        }
        if (u.has_query) {
            out.append("?");
            out.append(u.query);
        }
        if (u.has_fragment) {
            out.append("#");
            out.append(u.fragment);
        }
        return true;
    }
};

}  // namespace webcpp::json_schema

#endif  // WEBCPP_JSON_SCHEMA_URL_BOOST_URL_HPP
