// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_BYTE_STRING_HPP
#define WEBCPP_BENCODE_BYTE_STRING_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/types.hpp>

#include <boost/container/string.hpp>
#include <boost/container/vector.hpp>

#include <concepts>
#include <cstring>
#include <memory>
#include <memory_resource>
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::bencode {

namespace detail {
template <class A, bool Stable>
class dom_builder;

/** Borrows the complete array except for an optional terminating NUL. */
template <std::size_t N>
std::string_view dom_text(char const (&text)[N]) noexcept {
    return {text, N - (text[N - 1] == '\0')};
}
}  // namespace detail

/** An owned sequence of octets without text encoding constraints.
 @tparam A Allocator for the octets.
*/
template <class A = default_allocator>
class basic_byte_string {
    // Counted character storage keeps short binary keys inline. Only the
    // payload is exposed through byte spans, including any final zero.
    // Keep custom allocators on their original octet storage so rebinding
    // to char cannot bypass their construction or pointer semantics.
    static constexpr bool inline_storage =
        std::is_same_v<A, default_allocator> ||
        std::is_same_v<A, std::pmr::polymorphic_allocator<std::byte>>;
    using chars = typename std::allocator_traits<A>::template rebind_alloc<char>;
    using storage =
        std::conditional_t<inline_storage,
                           boost::container::basic_string<char, std::char_traits<char>, chars>,
                           boost::container::vector<std::byte, A>>;
    using storage_allocator = typename storage::allocator_type;
    storage data_;

    friend class detail::dom_builder<A, false>;

    // Only the incremental builder can extend a scalar, before publication.
    // A declared length of zero also denotes integer fragments of unknown size.
    void append_fragment(bytes_view bytes, std::size_t declared) {
        if (bytes.empty())
            return;
        // Keep small payloads inline and limit speculative storage for an
        // incomplete string. Custom octet vectors have no inline capacity.
        constexpr std::size_t max_lookahead = 256 * 1024;
        auto const received = data_.size() + bytes.size();
        if (received > data_.capacity() && (inline_storage || received >= 16) &&
            declared >= received && declared - received <= max_lookahead &&
            declared <= data_.max_size())
            data_.reserve(declared);
        if constexpr (inline_storage) {
            data_.resize(received, boost::container::default_init);
            std::memcpy(data_.data() + (received - bytes.size()), bytes.data(), bytes.size());
        } else if constexpr (requires(A& a, std::byte* p, std::byte const& b) {
                                 a.construct(p, b);
                             }) {
            for (auto const& byte : bytes)
                data_.emplace_back(byte);
        } else {
            data_.insert(data_.end(), bytes.data(), bytes.data() + bytes.size());
        }
    }

public:
    /** Allocator for the owned data. */
    using allocator_type = A;
    /** One octet. */
    using value_type = std::byte;
    /** An immutable octet reference. */
    using reference = value_type const&;
    /** An immutable octet reference. */
    using const_reference = reference;
    /** A read-only random access position. */
    using iterator = bytes_view::iterator;
    /** A read-only random access position. */
    using const_iterator = iterator;
    /** An octet count. */
    using size_type = std::size_t;
    /** A signed element distance. */
    using difference_type = std::ptrdiff_t;

    /** Constructs an empty sequence with a default allocator. */
    explicit basic_byte_string()
        requires std::default_initializable<A>
        : basic_byte_string(A{}) {}

    /** Constructs an empty sequence.
     @param alloc Storage for the owned bytes.
    */
    explicit basic_byte_string(A const& alloc) : data_(storage_allocator(alloc)) {}

    /** Disallows a null character pointer. */
    basic_byte_string(std::nullptr_t) = delete;

    /** Copies all octets of a span.
     @param bytes Input octets, including any leading or trailing zero.
     @param alloc Storage for the owned bytes.
    */
    explicit basic_byte_string(bytes_view bytes, A const& alloc = A{})
        : data_(storage_allocator(alloc)) {
        if (bytes.empty())
            return;
        if constexpr (inline_storage) {
            auto const raw = as_text(bytes);
            data_.assign(raw.data(), raw.size());
        } else if constexpr (requires(A& a, std::byte* p, std::byte const& b) {
                                 a.construct(p, b);
                             }) {
            data_.reserve(bytes.size());
            for (auto const& byte : bytes)
                data_.emplace_back(byte);
        } else {
            data_.assign(bytes.data(), bytes.data() + bytes.size());
        }
    }

    /** Copies a sized character sequence without interpreting its encoding.
     @param text Character sequence to copy as bytes.
     @param alloc Storage for the owned bytes.
    */
    explicit basic_byte_string(std::string_view text, A const& alloc = A{})
        : basic_byte_string(as_bytes(text), alloc) {}

    /** Copies an array, excluding only its final NUL when present.
     @tparam N Array extent including the terminating NUL, if any.
     @param text Array with any embedded NULs preserved.
     @param alloc Storage for the owned bytes.
    */
    template <std::size_t N>
    explicit basic_byte_string(char const (&text)[N], A const& alloc = A{})
        : basic_byte_string(detail::dom_text(text), alloc) {}

    /** Copies a byte sequence into the selected storage.
     @param source Sequence supplying the octets.
     @param a Destination allocator.
    */
    basic_byte_string(basic_byte_string const& source, A const& a)
        : data_(source.data_, storage_allocator(a)) {}

    /** Transfers compatible storage or moves the bytes into the selected storage.
     @param source Sequence supplying the octets.
     @param a Destination allocator.
    */
    basic_byte_string(basic_byte_string&& source, A const& a)
        : data_(std::move(source.data_), storage_allocator(a)) {}

    /** Returns the allocator for the owned data.
     @return Allocator associated with this sequence.
    */
    [[nodiscard]] A get_allocator() const noexcept { return A(data_.get_allocator()); }

    /** Borrows the exact bytes until the object is destroyed, assigned or moved.
     @return A read-only span covering the payload.
    */
    [[nodiscard]] bytes_view view() const noexcept {
        if constexpr (inline_storage)
            return as_bytes(std::string_view(data_.data(), data_.size()));
        else
            return {std::to_address(data_.data()), data_.size()};
    }

    /** Returns the octet count.
     @return Number of stored bytes.
    */
    [[nodiscard]] size_type size() const noexcept { return data_.size(); }

    /** Tests for an empty sequence.
     @return True if the payload has length zero.
    */
    [[nodiscard]] bool empty() const noexcept { return data_.empty(); }

    /** Returns the first position.
     @return Read-only iterator to the first byte or the end.
    */
    [[nodiscard]] iterator begin() const noexcept { return view().begin(); }

    /** Returns the past-the-end position.
     @return Read-only iterator one position past the payload.
    */
    [[nodiscard]] iterator end() const noexcept { return view().end(); }

    /** Returns the first position.
     @return Read-only iterator to the first byte or the end.
    */
    [[nodiscard]] const_iterator cbegin() const noexcept { return begin(); }

    /** Returns the past-the-end position.
     @return Read-only iterator one position past the payload.
    */
    [[nodiscard]] const_iterator cend() const noexcept { return end(); }

    /** Reads an octet at an index less than size().
     @param index Zero-based payload position.
     @return A reference to the stored octet.
    */
    [[nodiscard]] const_reference operator[](size_type index) const noexcept {
        return view()[index];
    }

    /** Compares octets without regard to allocator state.
     @param a Left operand.
     @param b Right operand.
     @return True for identical byte sequences.
    */
    friend bool operator==(basic_byte_string const& a, basic_byte_string const& b) noexcept {
        return a.data_ == b.data_;
    }
};

/** Binary string using the default allocator. */
using byte_string = basic_byte_string<>;

}  // namespace webcpp::bencode

#endif  // WEBCPP_BENCODE_BYTE_STRING_HPP
