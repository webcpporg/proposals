// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_VIEWS_VALUE_HPP
#define WEBCPP_BENCODE_VIEWS_VALUE_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/detail/dom_decimal.hpp>
#include <webcpp/bencode/diagnostic.hpp>

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>

namespace webcpp::bencode::views {

class document_view;
class list_view;
class dictionary_view;
class integer_view;
class byte_string_view;

namespace detail {
/** Offset reserved for the absence of an irregular source byte or a parent. */
inline constexpr std::size_t absent = static_cast<std::size_t>(-1);

/** Treats only a final NUL as an array terminator. */
template <std::size_t N>
std::string_view array_key(char const (&key)[N]) noexcept {
    return {key, N - (key[N - 1] == '\0' ? 1U : 0U)};
}

template <class>
struct index_builder;
struct position;

/** One index slot. The builder chooses a word width before reading the first byte.
 @tparam Word Unsigned storage type for byte offsets and links.
*/
template <class Word>
class record {
    template <class>
    friend struct index_builder;
    friend struct position;

    Word begin_{};
    Word end_{};
    // Containers need a child count. Scalars need the payload offset instead.
    Word body_{};
    // Upper bits hold a one-based parent while open and the subtree size on close.
    // Low bits hold the wire kind and a flag for dictionary keys.
    Word link_{};
    Word warning_{};

public:
    /** Reserves an unused slot without retaining a source. */
    record() = default;
};

/** Compact strict slot for documents up to 64 MiB.

 The first two words hold a 26-bit start and a 27-bit exclusive end. The
 third holds a 21-bit jump (parent while open) and three tag bits. Their
 spare high bits hold a 19-bit child count, split across 6, 5 and 8 bits.
 A scalar needs only the first six spare bits for its header length.
*/
class strict_record {
    template <class>
    friend struct index_builder;
    friend struct position;

    std::uint32_t begin_{};
    std::uint32_t end_{};
    std::uint32_t link_{};

public:
    /** Maximum input byte count, including the last delimiter. */
    static constexpr std::uint32_t input_limit = 1u << 26;
    /** Greatest one-based parent or subtree jump. */
    static constexpr std::uint32_t token_limit = (1u << 21) - 1;
    /** Greatest representable list length or pair count. */
    static constexpr std::uint32_t count_limit = (1u << 19) - 1;
    /** Mask for the tagged link without the high count bits. */
    static constexpr std::uint32_t link_mask = (1u << 24) - 1;
};

static_assert(sizeof(strict_record) == 12);

/** Compact slot for bounded input and token counts. */
using small_record = record<std::uint32_t>;
}  // namespace detail

/** Caller storage for one value or dictionary key.

 One slot always covers
 the full native offset range. Reuse invalidates earlier descriptors.
*/
using index_record = detail::record<std::size_t>;

namespace detail {

/** Stable table shared by the document's handles. Exactly one pointer is active. */
struct table {
    /** Validated, immutable input bytes. */
    bytes_view source;
    /** First strict record, if active. */
    strict_record const* packed{};
    /** First compact record, if active. */
    small_record const* small{};
    /** First native-width record, if active. */
    index_record const* wide{};
};

/** A cursor borrows the source and records through its live document. */
struct position {
    /** Table held by the live document. */
    table const* records{};
    /** Current record number. */
    std::size_t current{};

    /** Tagged subtree size for a completed record. */
    std::size_t link() const noexcept {
        if (records->packed)
            return records->packed[current].link_ & strict_record::link_mask;
        return records->small ? records->small[current].link_ : records->wide[current].link_;
    }

    /** The position following this subtree. */
    position next() const noexcept { return {records, current + (link() >> 3)}; }

    /** The next record in preorder. */
    position step() const noexcept { return {records, current + 1}; }

    /** Whether the current record describes a key. */
    bool key() const noexcept { return (link() & 4) != 0; }

    /** Direct child or pair count of a container. */
    std::size_t count() const noexcept {
        if (records->packed) {
            auto const& r = records->packed[current];
            return (r.begin_ >> 26) | ((r.end_ >> 27) << 6) | ((r.link_ >> 24) << 11);
        }
        return records->small ? records->small[current].body_ : records->wide[current].body_;
    }

    /** Wire type of this node. */
    bencode::kind type() const noexcept { return static_cast<bencode::kind>(link() & 3); }

    /** First encoded byte. */
    std::size_t start() const noexcept {
        if (records->packed)
            return records->packed[current].begin_ & (strict_record::input_limit - 1);
        return records->small ? records->small[current].begin_ : records->wide[current].begin_;
    }

    /** End of the original encoding. */
    std::size_t end() const noexcept {
        if (records->packed)
            return records->packed[current].end_ & ((1u << 27) - 1);
        return records->small ? records->small[current].end_ : records->wide[current].end_;
    }

    /** First non-minimal length marker, or the native sentinel. */
    std::size_t warning() const noexcept {
        if (records->packed)
            return absent;
        if (records->small) {
            auto const w = records->small[current].warning_;
            return w == UINT32_MAX ? absent : w;
        }
        return records->wide[current].warning_;
    }

    /** A byte string's payload or the signed decimal inside an integer. */
    bytes_view payload() const noexcept {
        auto const k = type();
        if (k != kind::integer && k != kind::byte_string)
            return {};
        auto const offset = records->packed  ? start() + (records->packed[current].begin_ >> 26)
                            : records->small ? records->small[current].body_
                                             : records->wide[current].body_;
        return records->source.subspan(offset, end() - offset - (k == kind::integer ? 1 : 0));
    }
};

/** Common constant-time source inspection for typed and untyped handles. */
class node {
protected:
    /** Position in the checked source and table. */
    position pos_;

    /** Binds a position published by the index builder. */
    explicit node(position pos) noexcept : pos_(pos) {}

    /** Assigns a handle without permitting cross-kind assignment via this base. */
    node& operator=(node const&) = default;
    /** Copies the reference to the same source and table. */
    node(node const&) = default;

public:
    /** Returns the first byte including the marker or length.
     @return The absolute byte offset.
    */
    [[nodiscard]] byte_offset source_offset() const noexcept { return byte_offset{pos_.start()}; }

    /** Locates the item in the original input.
     @return The half-open interval including both container delimiters.
    */
    [[nodiscard]] bencode::source_range source_range() const noexcept {
        return {source_offset(), byte_offset{pos_.end()}};
    }

    /** Measures the original item.
     @return The original byte count, including non-minimal prefixes.
    */
    [[nodiscard]] std::size_t encoded_size() const noexcept { return pos_.end() - pos_.start(); }

    /** Borrows the original encoding without rebuilding the item.
     @return A span that depends only on the source once extracted.
    */
    [[nodiscard]] bytes_view encoded_bytes() const noexcept {
        return pos_.records->source.subspan(pos_.start(), encoded_size());
    }

    /** Reports whether the entire subtree passed the canonical profile.
     @return True if no irregular length occurs in the subtree.
    */
    [[nodiscard]] bool is_canonical() const noexcept { return pos_.warning() == absent; }

    /** Reports the first non-minimal length anywhere inside this item.
     @return Its absolute first byte, or no offset for a canonical item.
    */
    [[nodiscard]] std::optional<byte_offset> first_noncanonical() const noexcept {
        if (is_canonical())
            return std::nullopt;
        return byte_offset{pos_.warning()};
    }
};

/** Iteration policies over an index in preorder. */
enum class traversal {
    /** One value per direct child, skipping dictionary keys. */
    children,
    /** One key-value pair per member. */
    pairs,
    /** Every descendant except dictionary keys. */
    descendants
};
template <traversal>
class cursor;
class traversal_range;
}  // namespace detail

/** A read-only value borrowing a checked index and immutable byte range.

 The document, backing records and original bytes must remain alive and stable.
 Copying the handle leaves those ownership obligations unchanged.
*/
class value_view : public detail::node {
    friend class document_view;
    friend class detail::traversal_range;
    template <detail::traversal>
    friend class detail::cursor;

    explicit value_view(detail::position pos) noexcept : node(pos) {}

public:
    /** Identifies this value.
     @return One of the four wire kinds.
    */
    [[nodiscard]] bencode::kind kind() const noexcept { return pos_.type(); }

    /** Checks for an integer.
     @return True for an integer.
    */
    [[nodiscard]] bool is_integer() const noexcept { return kind() == kind::integer; }

    /** Checks for bytes.
     @return True for a byte string.
    */
    [[nodiscard]] bool is_byte_string() const noexcept { return kind() == kind::byte_string; }

    /** Checks for a sequence.
     @return True for a list.
    */
    [[nodiscard]] bool is_list() const noexcept { return kind() == kind::list; }

    /** Checks for key-value pairs.
     @return True for a dictionary.
    */
    [[nodiscard]] bool is_dictionary() const noexcept { return kind() == kind::dictionary; }

    /** Extracts scalar content.
     @return Signed decimal, raw bytes or an empty span for either container.
    */
    [[nodiscard]] bytes_view payload_bytes() const noexcept { return pos_.payload(); }

    /** Borrows a validated integer.
     @return The integer handle or type_mismatch.
    */
    [[nodiscard]] result<integer_view> try_as_integer() const noexcept;
    /** Borrows a validated byte string.
     @return The byte range or type_mismatch.
    */
    [[nodiscard]] result<byte_string_view> try_as_byte_string() const noexcept;
    /** Borrows a validated sequence.
     @return The list range or type_mismatch.
    */
    [[nodiscard]] result<list_view> try_as_list() const noexcept;
    /** Borrows validated dictionary entries.
     @return The dictionary range or type_mismatch.
    */
    [[nodiscard]] result<dictionary_view> try_as_dictionary() const noexcept;
    /** Looks up a list element in linear time in its position.
     @param index Zero-based sibling position.
     @return The child or a type or index error.
    */
    [[nodiscard]] result<value_view> at(std::size_t index) const noexcept;
    /** Looks up an exact binary key.
     @param key Key payload.
     @return The associated child or a type or lookup error.
    */
    [[nodiscard]] result<value_view> at(bytes_view key) const noexcept;

    /** Looks up a key without decoding its contents.
     @param key Key bytes with an explicit length.
     @return The associated child or a type or lookup error.
    */
    [[nodiscard]] result<value_view> at(std::string_view key) const noexcept {
        return at(as_bytes(key));
    }

    /** Looks up an array key while retaining embedded NULs.
     @tparam N Array extent.
     @param key Binary bytes including an optional final terminator.
     @return The associated child or a lookup error.
    */
    template <std::size_t N>
    [[nodiscard]] result<value_view> at(char const (&key)[N]) const noexcept {
        return at(detail::array_key(key));
    }
};

/** A decimal integer borrowed from the input without a machine-width limit. */
class integer_view : public detail::node {
    friend class value_view;

    explicit integer_view(detail::position pos) noexcept : node(pos) {}

public:
    /** Borrows the original integer lexeme.
     @return The sign if present and all decimal digits.
    */
    [[nodiscard]] std::string_view decimal() const noexcept { return as_text(pos_.payload()); }

    /** Converts the complete numeric value, detecting range and sign errors.
     @tparam T Destination integer type.
     @return A representable value or a conversion diagnostic.
    */
    template <bencode::detail::dom_integer_type T>
    [[nodiscard]] result<T> to() const noexcept {
        auto converted = bencode::detail::dom_decimal_to<T>(decimal());
        if (!converted)
            return fail(converted.error().code, pos_.start(), stage::convert);
        return converted;
    }
};

/** A contiguous borrowed range containing the payload of a byte string or key. */
class byte_string_view : public detail::node, public std::ranges::view_base {
    friend class value_view;
    template <detail::traversal>
    friend class detail::cursor;

    explicit byte_string_view(detail::position pos) noexcept : node(pos) {}

public:
    /** Element type of a key or binary payload. */
    using value_type = std::byte;
    /** Read-only contiguous iterator. */
    using iterator = bytes_view::iterator;
    /** Iterator over immutable bytes. */
    using const_iterator = iterator;

    /** Borrows the unmodified payload.
     @return A span excluding the entire length prefix.
    */
    [[nodiscard]] bytes_view view() const noexcept { return pos_.payload(); }

    /** Extracts the original payload.
     @return The same bytes as view().
    */
    [[nodiscard]] bytes_view payload_bytes() const noexcept { return view(); }

    /** Starts iteration.
     @return The first payload position.
    */
    [[nodiscard]] iterator begin() const noexcept { return view().begin(); }

    /** Ends iteration.
     @return The position after the last payload byte.
    */
    [[nodiscard]] iterator end() const noexcept { return view().end(); }

    /** Counts payload bytes.
     @return The validated length.
    */
    [[nodiscard]] std::size_t size() const noexcept { return view().size(); }

    /** Tests for a zero-length payload.
     @return True for an empty string.
    */
    [[nodiscard]] bool empty() const noexcept { return view().empty(); }

    /** Exposes contiguous bytes without a terminator.
     @return The first position of the payload.
    */
    [[nodiscard]] std::byte const* data() const noexcept { return view().data(); }
};

inline result<integer_view> value_view::try_as_integer() const noexcept {
    if (!is_integer())
        return fail(errc::type_mismatch, pos_.start(), stage::index);
    return integer_view{pos_};
}

inline result<byte_string_view> value_view::try_as_byte_string() const noexcept {
    if (!is_byte_string())
        return fail(errc::type_mismatch, pos_.start(), stage::index);
    return byte_string_view{pos_};
}

namespace detail {
/** A multipass token cursor returning stable descriptors by value. */
template <traversal mode>
class cursor {
    /** Position in the preorder table. */
    position pos_{};
    /** End of this range, used to stop before a parent's next key. */
    std::size_t end_{};

    /** Keys participate in pairs but never appear as independent values. */
    void skip_key() noexcept {
        if constexpr (mode != traversal::pairs) {
            if (pos_.current != end_ && pos_.key())
                pos_ = pos_.step();
        }
    }

public:
    /** The C++20 iterator models forward iteration by value. */
    using iterator_concept = std::forward_iterator_tag;
    /** Legacy algorithms see a by-value input iterator. */
    using iterator_category = std::input_iterator_tag;
    /** Signed distance type. */
    using difference_type = std::ptrdiff_t;
    /** Single values or typed dictionary entries. */
    using value_type = std::conditional_t<mode == traversal::pairs,
                                          std::pair<byte_string_view, value_view>, value_view>;
    /** Copies of lightweight descriptors. */
    using reference = value_type;
    /** No address of a temporary descriptor is exposed. */
    using pointer = void;

    /** Creates a singular iterator. */
    cursor() = default;

    /** Enters an already validated interval. */
    cursor(position pos, std::size_t end) noexcept : pos_(pos), end_(end) { skip_key(); }

    /** Returns the current descriptor without reading descendants. */
    [[nodiscard]] reference operator*() const noexcept {
        if constexpr (mode == traversal::pairs) {
            return {byte_string_view{pos_}, value_view{pos_.step()}};
        } else {
            return value_view{pos_};
        }
    }

    /** Compares positions in the same index and range. */
    friend bool operator==(cursor const& a, cursor const& b) noexcept {
        return a.pos_.records == b.pos_.records && a.pos_.current == b.pos_.current &&
               a.end_ == b.end_;
    }

    /** Advances by one value, skipping nested data in constant time. */
    cursor& operator++() noexcept {
        if constexpr (mode == traversal::pairs)
            pos_ = pos_.step().next();
        else if constexpr (mode == traversal::descendants)
            pos_ = pos_.step();
        else
            pos_ = pos_.next();
        skip_key();
        return *this;
    }

    /** Copies the old cursor before advancing. */
    cursor operator++(int) noexcept {
        auto copy = *this;
        ++*this;
        return copy;
    }
};
}  // namespace detail

/** A forward range of direct children with constant-time size and advancement. */
class list_view : public detail::node, public std::ranges::view_base {
    friend class value_view;

    explicit list_view(detail::position pos) noexcept : node(pos) {}

public:
    /** Independent forward cursor over elements. */
    using iterator = detail::cursor<detail::traversal::children>;
    /** Read-only cursor. */
    using const_iterator = iterator;
    /** The borrowed value descriptor returned on dereference. */
    using value_type = value_view;

    /** Returns a cursor to the first child.
     @return Begin position, equal to end for an empty list.
    */
    [[nodiscard]] iterator begin() const noexcept { return {pos_.step(), pos_.next().current}; }

    /** Returns the first position beyond the list.
     @return Past-the-end cursor.
    */
    [[nodiscard]] iterator end() const noexcept { return {pos_.next(), pos_.next().current}; }

    /** Counts immediate children.
     @return The parsed list length.
    */
    [[nodiscard]] std::size_t size() const noexcept { return pos_.count(); }

    /** Checks whether the list has any elements.
     @return True for an empty list.
    */
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }

    /** Locates an element in linear time in its index.
     @param index Zero-based index.
     @return The child, or index_out_of_range.
    */
    [[nodiscard]] result<value_view> at(std::size_t index) const noexcept {
        if (index >= size())
            return fail(errc::index_out_of_range, pos_.start(), stage::index);
        auto cursor = begin();
        for (std::size_t i = 0; i < index; ++i)
            ++cursor;
        return *cursor;
    }
};

/** A forward range yielding key and child descriptors together. */
class dictionary_view : public detail::node, public std::ranges::view_base {
    friend class value_view;

    explicit dictionary_view(detail::position pos) noexcept : node(pos) {}

public:
    /** Non-owning binary key. */
    using key_type = byte_string_view;
    /** Non-owning member value. */
    using mapped_type = value_view;
    /** Independent forward cursor over pairs. */
    using iterator = detail::cursor<detail::traversal::pairs>;
    /** Read-only cursor. */
    using const_iterator = iterator;
    /** An entry, returned by value. */
    using value_type = iterator::value_type;

    /** Starts iteration.
     @return The first entry, or end if empty.
    */
    [[nodiscard]] iterator begin() const noexcept { return {pos_.step(), pos_.next().current}; }

    /** Ends iteration.
     @return Past-the-end cursor.
    */
    [[nodiscard]] iterator end() const noexcept { return {pos_.next(), pos_.next().current}; }

    /** Counts members.
     @return The validated number of pairs.
    */
    [[nodiscard]] std::size_t size() const noexcept { return pos_.count(); }

    /** Checks whether the dictionary has members.
     @return True for an empty dictionary.
    */
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }

    /** Looks up a key in at most one pass over immediate members.
     @param key Arbitrary payload bytes, including embedded zeroes.
     @return The cursor to this key, or end if absent.
    */
    [[nodiscard]] iterator find(bytes_view key) const noexcept {
        for (auto it = begin(); it != end(); ++it) {
            auto current = (*it).first.view();
            if (byte_less{}(current, key))
                continue;
            if (byte_less{}(key, current))
                break;
            return it;
        }
        return end();
    }

    /** Finds an explicitly sized key.
     @param key Binary key data, including any NULs within the supplied extent.
     @return A matching cursor or the end cursor.
    */
    [[nodiscard]] iterator find(std::string_view key) const noexcept { return find(as_bytes(key)); }

    /** Finds an array key with an optional final terminator.
     @tparam N Array extent.
     @param key Binary bytes with any embedded NULs preserved.
     @return A matching cursor or the end cursor.
    */
    template <std::size_t N>
    [[nodiscard]] iterator find(char const (&key)[N]) const noexcept {
        return find(detail::array_key(key));
    }

    /** Looks up a binary key.
     @param key Unencoded key bytes.
     @return The associated value, or key_not_found.
    */
    [[nodiscard]] result<value_view> at(bytes_view key) const noexcept {
        auto cursor = find(key);
        if (cursor == end())
            return fail(errc::key_not_found, pos_.start(), stage::index);
        return (*cursor).second;
    }

    /** Looks up an explicitly sized key.
     @param key Unencoded key bytes.
     @return The associated value, or key_not_found.
    */
    [[nodiscard]] result<value_view> at(std::string_view key) const noexcept {
        return at(as_bytes(key));
    }

    /** Looks up an array key while retaining embedded NULs.
     @tparam N Array extent.
     @param key Binary bytes including an optional final terminator.
     @return The associated child or a lookup error.
    */
    template <std::size_t N>
    [[nodiscard]] result<value_view> at(char const (&key)[N]) const noexcept {
        return at(detail::array_key(key));
    }
};

inline result<list_view> value_view::try_as_list() const noexcept {
    if (!is_list())
        return fail(errc::type_mismatch, pos_.start(), stage::index);
    return list_view{pos_};
}

inline result<dictionary_view> value_view::try_as_dictionary() const noexcept {
    if (!is_dictionary())
        return fail(errc::type_mismatch, pos_.start(), stage::index);
    return dictionary_view{pos_};
}

inline result<value_view> value_view::at(std::size_t index) const noexcept {
    auto range = try_as_list();
    if (!range)
        return range.error();
    return range->at(index);
}

inline result<value_view> value_view::at(bytes_view key) const noexcept {
    auto range = try_as_dictionary();
    if (!range)
        return range.error();
    return range->at(key);
}

}  // namespace webcpp::bencode::views

namespace std::ranges {
template <>
inline constexpr bool enable_borrowed_range<webcpp::bencode::views::byte_string_view> = true;
template <>
inline constexpr bool enable_borrowed_range<webcpp::bencode::views::list_view> = true;
template <>
inline constexpr bool enable_borrowed_range<webcpp::bencode::views::dictionary_view> = true;
}  // namespace std::ranges

#endif  // WEBCPP_BENCODE_VIEWS_VALUE_HPP
