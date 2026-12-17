// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_VIEWS_INDEX_HPP
#define WEBCPP_BENCODE_VIEWS_INDEX_HPP

#include <webcpp/bencode/config.hpp>

#include <webcpp/bencode/validate.hpp>
#include <webcpp/bencode/views/value.hpp>

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <limits>
#include <memory_resource>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace webcpp::bencode::views {

/** A move-only owner of an index or a binding to caller-owned index storage.

 The immutable input bytes and any caller-provided memory must outlive use of
 this document. Moving or destroying the document invalidates child handles and
 iterators. Spans extracted earlier still refer directly to the original bytes.
*/
class document_view {
    template <class>
    friend struct detail::index_builder;
    detail::table table_;
    std::size_t used_;
    // The vector's address can change on publication, but its elements stay put.
    using storage =
        std::variant<std::monostate, std::pmr::vector<detail::strict_record>,
                     std::pmr::vector<detail::small_record>, std::pmr::vector<index_record>>;
    storage owned_;

    document_view(bytes_view input, index_record const* fixed, std::size_t used)
        : table_{input, nullptr, nullptr, fixed}, used_(used) {}

    // The last two alternatives may coincide on a 32-bit platform.
    template <class Slot>
    static constexpr std::size_t storage_index = std::same_as<Slot, detail::strict_record>  ? 1
                                                 : std::same_as<Slot, detail::small_record> ? 2
                                                                                            : 3;

    template <class Slot>
    document_view(bytes_view input, std::pmr::vector<Slot>&& records)
        : table_{input},
          used_(records.size()),
          owned_(std::in_place_index<storage_index<Slot>>, std::move(records)) {
        auto const* data = std::get<storage_index<Slot>>(owned_).data();
        if constexpr (std::same_as<Slot, detail::strict_record>)
            table_.packed = data;
        else if constexpr (std::same_as<Slot, detail::small_record>)
            table_.small = data;
        else
            table_.wide = data;
    }

public:
    /** Transfers the index without copying source bytes.
     @param other Document to transfer.
     @post Only the destination may be used for navigation.
    */
    document_view(document_view&& other) noexcept = default;
    /** Views cannot implicitly copy the entire index.
     @param other Document that would be copied.
    */
    document_view(document_view const& other) = delete;

    /** Borrows the complete validated root.
     @pre This document has not been moved from.
     @return A handle valid while this document and its storage stay in place.
    */
    [[nodiscard]] value_view root() const& noexcept { return value_view{{&table_, 0}}; }

    /** A temporary document cannot lend a reference to its index. */
    value_view root() const&& = delete;

    /** Measures the index without counting spare capacity.
     @return One record for each value and each key.
    */
    [[nodiscard]] std::size_t token_count() const noexcept { return used_; }
};

namespace detail {

/** Mutable caller storage with a stable lifetime. */
template <class I>
concept index_buffer =
    std::constructible_from<std::span<index_record>, I> && std::ranges::borrowed_range<I>;

/** Shared event consumer for both owning and fixed-capacity index storage.
 @tparam Slot Record format selected before parsing the first byte.
*/
template <class Slot>
struct index_builder {
    /** Word used by this record format. */
    using Word = decltype(Slot::begin_);
    /** Growable storage, disengaged for caller-owned records. */
    std::optional<std::pmr::vector<Slot>> owned;
    /** Current storage, refreshed after every growth. */
    std::span<Slot> slots;
    /** Number of initialized records. */
    std::size_t used{};
    /** One-based parent link, zero at the document boundary. */
    std::size_t top{};
    /** Bounded first allocation for a container. */
    std::size_t initial{};

    /** Replaces a temporary parent link with a forward jump at completion. */
    void close(event const& e) noexcept {
        auto& r = slots[top - 1];
        auto const parent = r.link_ >> 3;
        r.link_ = static_cast<Word>(((used - (top - 1)) << 3) | (r.link_ & 7));
        r.end_ = static_cast<Word>(e.end);
        bool container = e.type == event_kind::list_end || e.type == event_kind::dictionary_end;
        if constexpr (std::same_as<Slot, strict_record>) {
            if (container) {
                auto const count = static_cast<Word>(e.count);
                r.begin_ |= (count & 63u) << 26;
                r.end_ |= ((count >> 6) & 31u) << 27;
                r.link_ |= (count >> 11) << 24;
            }
        } else {
            if (container)
                r.body_ = static_cast<Word>(e.count);
            constexpr auto none = (std::numeric_limits<Word>::max)();
            if (parent && r.warning_ != none && slots[parent - 1].warning_ == none)
                slots[parent - 1].warning_ = r.warning_;
        }
        top = parent;
    }

    /** Acquires a slot before consuming a new value or key. */
    errc open(event const& e, bencode::kind type) {
        if (owned) {
            if (used == owned->max_size())
                return errc::size_limit_exceeded;
            // Reserve only a small, bounded number on the first container.
            // Stay inside the reader's exception boundary and never trust a wire count.
            if (!used && (type == kind::list || type == kind::dictionary))
                owned->reserve(initial);
            owned->emplace_back();
            slots = *owned;
        } else if (used == slots.size()) {
            return errc::workspace_exhausted;
        }
        auto& r = slots[used++];
        auto const key = e.type == event_kind::key;
        r.link_ = static_cast<Word>((top << 3) | (key ? 4u : 0u) | static_cast<unsigned>(type));
        r.begin_ = static_cast<Word>(e.begin);
        if constexpr (std::same_as<Slot, strict_record>) {
            // A strict decimal header contains at most 20 digits and a colon
            // on the supported targets. Container events have no payload.
            if (e.payload)
                r.begin_ |= static_cast<Word>(e.payload - e.begin) << 26;
        } else {
            r.body_ = static_cast<Word>(e.payload);
            r.warning_ = e.nonminimal ? r.begin_ : (std::numeric_limits<Word>::max)();
        }
        top = used;
        if (key)
            close(e);
        return errc::success;
    }

    /** Publishes only a complete index for one entire document. */
    result<document_view> build(bytes_view input, parse_options options,
                                std::optional<parser_workspace> work) {
        // A valid token occupies at least two wire bytes. Initial capacity is
        // bounded even if the semantic limits allow an enormous document.
        initial = (std::min)({std::size_t{16}, input.size() / 2, options.limits.max_tokens});
        auto status = bencode::detail::read_index(*this, input, options, work);
        if (!status) {
            auto error = status.error();
            if (error.code == errc::allocation_failure)
                error.where = stage::index;
            return error;
        }
        if (status->status != parse_status::item_complete || top != 0 || used == 0 ||
            status->consumed != input.size())
            return fail(errc::invalid_state, status->consumed, stage::index);
        if constexpr (std::same_as<Slot, index_record>) {
            if (!owned)
                return document_view{input, slots.data(), used};
        }
        return document_view{input, std::move(*owned)};
    }
};

/** Selects the word width once, without narrowing any byte or token offset. */
inline result<document_view> build_index(bytes_view input, limits bounds, parsing_mode policy,
                                         std::span<index_record> fixed,
                                         std::pmr::memory_resource* resource,
                                         std::optional<parser_workspace> work) {
    static_assert(static_cast<unsigned>(kind::dictionary) <= 3);
    // Full-width tables cannot have more slots than SIZE_MAX / sizeof(record).
    static_assert(sizeof(index_record) >= 8);
    parse_options options{bounds, framing::document, policy};
    if (resource && policy == parsing_mode::strict && input.size() <= strict_record::input_limit &&
        (std::min)(input.size(), bounds.max_tokens) <= strict_record::token_limit &&
        bounds.max_list_elements <= strict_record::count_limit &&
        bounds.max_dictionary_entries <= strict_record::count_limit) {
        index_builder<strict_record> builder;
        builder.owned.emplace(resource);
        return builder.build(input, options, work);
    }
    if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
        // Each token consumes at least one byte, even on a truncated input.
        // The all-ones warning sentinel cannot be a first byte of an item.
        if (resource && input.size() <= UINT32_MAX &&
            (std::min)(input.size(), bounds.max_tokens) <= (UINT32_MAX >> 3)) {
            index_builder<small_record> builder;
            builder.owned.emplace(resource);
            return builder.build(input, options, work);
        }
    }
    index_builder<index_record> builder;
    if (resource)
        builder.owned.emplace(resource);
    else
        builder.slots = fixed;
    return builder.build(input, options, work);
}
}  // namespace detail

/** Indexes one complete strict document while borrowing its immutable bytes.

 @tparam R Contiguous, sized range of bytes with a stable lifetime.
 @param input Original buffer, kept alive by the caller.
 @param options Logical limits with strict whole-document settings required.
 @param resource Resource for the growable index, retained by the document.
 @param work Optional parser frames, otherwise 64 local frames.
 @return The complete index or a located diagnostic.
*/
template <stable_byte_range R>
[[nodiscard]] result<document_view> parse_view(
    R&& input, parse_options options = {},
    std::pmr::memory_resource* resource = std::pmr::get_default_resource(),
    std::optional<parser_workspace> work = {}) {
    if (!resource)
        return fail(errc::invalid_argument, 0, stage::index);
    if (options.mode != framing::document || options.policy != parsing_mode::strict)
        return fail(errc::invalid_argument, 0, stage::index);
    return detail::build_index(bytes_view{input}, options.limits, parsing_mode::strict, {},
                               resource, work);
}

/** Checks and indexes one strict document using only caller and local storage.

 @tparam R Stable, contiguous range of bytes.
 @tparam I Mutable, stable record range.
 @param input Original immutable buffer.
 @param index Exclusive storage, disjoint from the source and parser frames.
 @param options Logical limits with strict whole-document settings required.
 @param work Optional parser frames, otherwise 64 local frames.
 @return A complete borrowed index or a diagnostic. A failed build may have
 modified scratch slots but exposes no partial tree.
*/
template <stable_byte_range R, detail::index_buffer I>
[[nodiscard]] result<document_view> parse_view(R&& input, I&& index, parse_options options = {},
                                               std::optional<parser_workspace> work = {}) {
    if (options.mode != framing::document || options.policy != parsing_mode::strict)
        return fail(errc::invalid_argument, 0, stage::index);
    return detail::build_index(bytes_view{input}, options.limits, parsing_mode::strict,
                               std::span<index_record>{index}, nullptr, work);
}

/** Indexes one full document, recording every subtree with a redundant length.

 Duplicate or decreasing keys and malformed integers remain errors.
 @tparam R Stable, contiguous range of bytes.
 @param input Immutable original source.
 @param options Logical limits. Prefix mode is rejected. Inspection is explicit.
 @param resource Resource for the index that must outlive the document.
 @param work Optional parser frames, otherwise 64 local frames.
 @return A checked index with subtree markers, or a diagnostic.
*/
template <stable_byte_range R>
[[nodiscard]] result<document_view> inspect_view(
    R&& input, parse_options options = {},
    std::pmr::memory_resource* resource = std::pmr::get_default_resource(),
    std::optional<parser_workspace> work = {}) {
    if (!resource)
        return fail(errc::invalid_argument, 0, stage::index);
    if (options.mode != framing::document)
        return fail(errc::invalid_argument, 0, stage::index);
    return detail::build_index(bytes_view{input}, options.limits, parsing_mode::inspect, {},
                               resource, work);
}

/** Inspects a whole document with caller-provided index storage.

 @tparam R Stable, contiguous range of bytes.
 @tparam I Mutable, stable record range.
 @param input Immutable original source.
 @param index Exclusive storage that must outlive all handles and iterators.
 @param options Logical limits. Prefix mode is rejected. Inspection is explicit.
 @param work Optional parser frames, otherwise 64 local frames.
 @return A checked borrowed index with subtree markers, or a diagnostic.
*/
template <stable_byte_range R, detail::index_buffer I>
[[nodiscard]] result<document_view> inspect_view(R&& input, I&& index, parse_options options = {},
                                                 std::optional<parser_workspace> work = {}) {
    if (options.mode != framing::document)
        return fail(errc::invalid_argument, 0, stage::index);
    return detail::build_index(bytes_view{input}, options.limits, parsing_mode::inspect,
                               std::span<index_record>{index}, nullptr, work);
}

}  // namespace webcpp::bencode::views

#endif  // WEBCPP_BENCODE_VIEWS_INDEX_HPP
