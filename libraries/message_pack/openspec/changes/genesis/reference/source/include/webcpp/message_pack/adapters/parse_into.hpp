// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_MESSAGE_PACK_ADAPTERS_PARSE_INTO_HPP
#define WEBCPP_MESSAGE_PACK_ADAPTERS_PARSE_INTO_HPP

#include <webcpp/message_pack/config.hpp>

#include <webcpp/message_pack/adapters/binding.hpp>
#include <webcpp/message_pack/basic_parser.hpp>
#include <webcpp/message_pack/error.hpp>
#include <webcpp/message_pack/events.hpp>
#include <webcpp/message_pack/options.hpp>
#include <webcpp/message_pack/types.hpp>

#include <webcpp/wire/project.hpp>

#include <boost/assert/source_location.hpp>
#include <boost/system/error_code.hpp>
#include <boost/system/system_error.hpp>

#include <concepts>
#include <cstddef>
#include <optional>
#include <string_view>

namespace webcpp::message_pack {

namespace adapters::detail {

/** A parser handler that fills a destination through wire::typed_reader.

    Each native event is projected onto the shared Wire model and offered
    to a typed reader, created afresh at the first event of every root, so
    a reset parser fills the destination again. No index is built and no
    payload is copied beyond the destination itself.
    @tparam T Destination type.
    @tparam Text How std::string treats the bytes of a str.
*/
template <wire_destination T, text_policy Text>
class into_handler {
    static_assert(names_fit<T, Text>,
                  "a record name is not UTF-8: use text_policy::opaque to match it as a str");

    T* out_;
    wire::project_options mapping_;
    std::optional<typed_reader<T, Text>> reader_;

public:
    /** Borrow a destination across parser resets.
        @param out Destination kept alive and disjoint from the input.
        @param mapping Policy for record keys the destination does not describe.
    */
    explicit into_handler(T* out, wire::project_options mapping = {}) noexcept
        : out_(out), mapping_(mapping) {}

    /** Offer one native event to the typed reader.
        @param e Event whose payload is valid during the call.
        @param ec Set to the mapping failure.
        @return False on failure.
    */
    bool on_event(event const& e, boost::system::error_code& ec) {
        if (out_ == nullptr) {
            ec = make_error_code(errc::invalid_argument);
            return false;
        }
        bool const closing = e.kind == event_kind::end_array || e.kind == event_kind::end_map;
        if (e.where == position::root && !closing && e.fragment_offset == 0) {
            reader_.emplace(*out_, mapping_);
        }
        if (!reader_) {
            ec = make_error_code(errc::invalid_state);
            return false;
        }
        (*reader_)(e.to_wire(), ec);
        return !ec;
    }

    /** Whether the destination received a complete root.
        @return True after the root's last event was accepted.
    */
    [[nodiscard]] bool done() const noexcept { return reader_ && reader_->done(); }
};

}  // namespace adapters::detail

/** An incremental MessagePack parser that fills an application value.

    Construct it with the read options, a pointer to the destination and an
    optional mapping policy, then write fragments of any size: each write
    consumes what it can and stops at the end of one root, as basic_parser
    does. A root sequence or map is cleared at its first event and receives
    complete entries one at a time; a record or scalar is assigned when it
    is complete. After reset() the next root fills the destination again.
    The first failure is sticky, located by error_offset().
    @tparam T Destination type.
    @tparam Text How std::string treats the bytes of a str.
*/
template <adapters::wire_destination T, text_policy Text = text_policy::utf8>
using parser_for = basic_parser<adapters::detail::into_handler<T, Text>>;

/** Decode one complete MessagePack root directly into an application value.

    No index is built: the library's recognizer drives wire::typed_reader.
    The input must be exactly one root: trailing bytes are trailing_data
    and a cut root is incomplete. Records are closed by default: an
    unknown key is unknown_field unless the mapping ignores it, a missing
    one missing_field and a repeated one duplicate_key. A std::string must
    hold well-formed UTF-8 (invalid_utf8) unless Text is
    text_policy::opaque, under which record names may be any bytes too.
    Integers are range checked (integer_overflow), floats keep their bits,
    and a str never initializes a byte vector nor a bin a string
    (type_mismatch). A record or scalar is assigned only when complete,
    before the check for trailing bytes; a sequence or map can hold a prefix
    of complete entries after a failure.
    @tparam Text How std::string treats the bytes of a str.
    @tparam T Destination type.
    @param out Destination disjoint from the input.
    @param input One complete root.
    @param ec Cleared on success, else the first failure.
    @param options Budgets and policies of the reader.
    @param mapping Policy for record keys the destination does not describe.
*/
template <text_policy Text = text_policy::utf8, adapters::wire_destination T>
void parse_into(T& out, byte_view input, boost::system::error_code& ec,
                parse_options const& options = parse_options(),
                wire::project_options mapping = {}) {
    parser_for<T, Text> parser(options, &out, mapping);
    auto const used = parser.write_some(false, input, ec);
    if (ec) {
        return;
    }
    if (!parser.done()) {
        ec = make_error_code(errc::incomplete);
        return;
    }
    if (used != input.size()) {
        ec = make_error_code(errc::trailing_data);
        return;
    }
    if (!parser.handler().done()) {
        ec = make_error_code(errc::invalid_state);
    }
}

/** Decode one complete root held in characters, embedded zeroes included.
    @tparam Text How std::string treats the bytes of a str.
    @tparam T Destination type.
    @param out Destination disjoint from the input.
    @param input One complete root.
    @param ec Cleared on success, else the first failure.
    @param options Budgets and policies of the reader.
    @param mapping Policy for record keys the destination does not describe.
*/
template <text_policy Text = text_policy::utf8, adapters::wire_destination T>
void parse_into(T& out, std::string_view input, boost::system::error_code& ec,
                parse_options const& options = parse_options(),
                wire::project_options mapping = {}) {
    message_pack::parse_into<Text>(out, as_bytes(input), ec, options, mapping);
}

/** Decode one complete root held in a character array, excluding only a final terminator.
    @tparam Text How std::string treats the bytes of a str.
    @tparam T Destination type.
    @tparam N Array extent.
    @param out Destination disjoint from the input.
    @param input One complete root.
    @param ec Cleared on success, else the first failure.
    @param options Budgets and policies of the reader.
    @param mapping Policy for record keys the destination does not describe.
*/
template <text_policy Text = text_policy::utf8, adapters::wire_destination T, std::size_t N>
// A string literal's array keeps its length, embedded zeroes included, in its type.
// NOLINTNEXTLINE(modernize-avoid-c-arrays)
void parse_into(T& out, char const (&input)[N], boost::system::error_code& ec,
                parse_options const& options = parse_options(),
                wire::project_options mapping = {}) {
    message_pack::parse_into<Text>(out, message_pack::as_bytes(input), ec, options, mapping);
}

#ifndef WEBCPP_MESSAGE_PACK_NO_EXCEPTIONS
/** Decode one complete root and throw boost::system::system_error on failure.
    @tparam Text How std::string treats the bytes of a str.
    @tparam T Destination type.
    @tparam Input Byte span, characters or a character array.
    @param out Destination disjoint from the input.
    @param input One complete root.
    @param options Budgets and policies of the reader.
    @param mapping Policy for record keys the destination does not describe.
*/
template <text_policy Text = text_policy::utf8, adapters::wire_destination T, class Input>
    requires std::convertible_to<Input const&, byte_view> ||
             std::convertible_to<Input const&, std::string_view>
void parse_into(T& out, Input const& input, parse_options const& options = parse_options(),
                wire::project_options mapping = {}) {
    boost::system::error_code ec;
    message_pack::parse_into<Text>(out, input, ec, options, mapping);
    if (ec) {
        boost::system::throw_exception_from_error(ec, BOOST_CURRENT_LOCATION);
    }
}
#endif

}  // namespace webcpp::message_pack

#endif  // WEBCPP_MESSAGE_PACK_ADAPTERS_PARSE_INTO_HPP
