// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Borrow a logical bit vector with optional caller-owned rank and select directories. */
#ifndef WEBCPP_INTRUSIVE_BIT_VECTOR_HPP
#define WEBCPP_INTRUSIVE_BIT_VECTOR_HPP

#include <webcpp/intrusive/config.hpp>
#include <webcpp/intrusive/error.hpp>

#include <boost/system/result.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

namespace webcpp::intrusive {
namespace detail {
/** Bind directories checked by the dictionary validator. */
struct succinct_access;
}  // namespace detail

/**
 Read a prefix of packed unsigned words in least significant bit order.

 A rank counts matching positions strictly before its boundary. A select
 locates an occurrence whose ordinal starts at zero. An unindexed query
 takes at most one pass over the occupied words. An index reduces rank to
 constant time and select to logarithmic word searches.

 Keep the words and any directories alive and unchanged for every use
 of a view or a copy. Concurrent readers may share immutable storage.
*/
class bit_vector_view {
    friend struct detail::succinct_access;
    /** Borrowed source, including any unused words. */
    std::span<std::uint64_t const> words_;
    /** Number of significant bits. */
    std::size_t length_;
    /** Counts strictly before each word. */
    std::span<std::size_t const> ranks_{};
    /** Bit positions sampled among set bits. */
    std::span<std::size_t const> ones_{};
    /** Bit positions sampled among clear bits. */
    std::span<std::size_t const> zeros_{};
    /** Distance in occurrences between two samples. */
    static constexpr std::size_t stride = 256;

    /** Isolate the low bits without shifting by the word width. */
    static constexpr std::uint64_t low_mask(std::size_t bit_count) noexcept {
        return bit_count == 64 ? ~std::uint64_t{} : (std::uint64_t{1} << bit_count) - 1;
    }

    /** Ignore any high bits outside the selected extent. */
    [[nodiscard]] constexpr std::uint64_t matches(std::size_t word_index,
                                                  bool set_value) const noexcept {
        auto const data_word = set_value ? words_[word_index] : ~words_[word_index];
        auto const remaining_bits = length_ - (word_index * 64);
        return remaining_bits >= 64 ? data_word : data_word & low_mask(remaining_bits);
    }

    /** Count occurrences preceding a word using a populated rank directory. */
    [[nodiscard]] constexpr std::size_t before(std::size_t word_index,
                                               bool set_value) const noexcept {
        return set_value ? ranks_[word_index] : (word_index * 64) - ranks_[word_index];
    }

    /** Locate an occurrence known to exist in this word. */
    static constexpr std::size_t within_word(std::uint64_t data_word,
                                             std::size_t hit_index) noexcept {
        while (hit_index != 0) {
            data_word &= data_word - 1;
            --hit_index;
        }
        return static_cast<std::size_t>(std::countr_zero(data_word));
    }

    /** Locate the requested occurrence by directory or scanning. */
    [[nodiscard]] constexpr std::size_t select(std::size_t hit_index,
                                               bool set_value) const noexcept {
        if (!valid()) {
            return npos;
        }
        auto word_limit = word_count(length_);
        std::size_t word_index = 0;
        if (!ranks_.empty()) {
            auto const samples_view = set_value ? ones_ : zeros_;
            if (!samples_view.empty()) {
                auto const block_index = hit_index / stride;
                if (block_index >= samples_view.size()) {
                    return npos;
                }
                if (hit_index % stride == 0) {
                    return samples_view[block_index];
                }
                word_index = samples_view[block_index] / 64;
                if (block_index + 1 < samples_view.size()) {
                    word_limit = (samples_view[block_index + 1] / 64) + 1;
                }
            }
            // The latest word starting no later than this ordinal contains the hit, if any.
            while (word_limit - word_index > 1) {
                auto const mid_word = word_index + ((word_limit - word_index) / 2);
                if (before(mid_word, set_value) <= hit_index) {
                    word_index = mid_word;
                } else {
                    word_limit = mid_word;
                }
            }
            hit_index -= before(word_index, set_value);
        }
        for (; word_index < word_limit; ++word_index) {
            auto const data_word = matches(word_index, set_value);
            auto const hit_count = static_cast<std::size_t>(std::popcount(data_word));
            if (hit_index < hit_count) {
                return (word_index * 64) + within_word(data_word, hit_index);
            }
            hit_index -= hit_count;
        }
        return npos;
    }

public:
    /** An unavailable position, count or ordinal. */
    static constexpr std::size_t npos = std::numeric_limits<std::size_t>::max();

    /**
     Refer to a prefix of the supplied words in constant time.
     @param input_words Read-only words beginning with bit zero.
     @param bit_count Logical length, smaller than `npos` for a valid vector.
    */
    constexpr bit_vector_view(std::span<std::uint64_t const> input_words,
                              std::size_t bit_count) noexcept
        : words_(input_words), length_(bit_count) {}

    /**
     Size either the word span or the rank directory.
     @param bit_count Requested logical length.
     @return Required number of elements rounded upward.
    */
    [[nodiscard]] static constexpr std::size_t word_count(std::size_t bit_count) noexcept {
        return (bit_count / 64) + static_cast<std::size_t>(bit_count % 64 != 0);
    }

    /**
     Size one optional select directory.
     @param hit_count Occurrences of the sampled bit value.
     @return One entry per group of 256 occurrences including a partial group.
    */
    [[nodiscard]] static constexpr std::size_t sample_count(std::size_t hit_count) noexcept {
        return (hit_count / stride) + static_cast<std::size_t>(hit_count % stride != 0);
    }

    /**
     Check that the entire logical extent is representable and readable.
     @return True for a complete span and a length smaller than `npos`.
    */
    [[nodiscard]] constexpr bool valid() const noexcept {
        return length_ != npos && word_count(length_) <= words_.size();
    }

    /**
     Inspect the requested logical length.
     @return The length in bits even for invalid input.
    */
    [[nodiscard]] constexpr std::size_t size() const noexcept { return length_; }

    /**
     Inspect a bit in constant time.
     @param bit_index Zero-based position.
     @return True for a set bit and false for clear or unavailable positions.
    */
    [[nodiscard]] constexpr bool test(std::size_t bit_index) const noexcept {
        return valid() && bit_index < length_ &&
               ((words_[bit_index / 64] >> (bit_index % 64)) & 1u) != 0;
    }

    /**
     Count set bits in a prefix.
     @param end_bit Exclusive end in the closed interval from zero to size.
     @return The count or `npos` for an invalid request.
    */
    [[nodiscard]] constexpr std::size_t rank1(std::size_t end_bit) const noexcept {
        if (!valid() || end_bit > length_) {
            return npos;
        }
        if (end_bit == 0) {
            return 0;
        }
        auto const word_index = (end_bit - 1) / 64;
        auto const low_bits = low_mask(1 + ((end_bit - 1) % 64));
        auto hit_count = static_cast<std::size_t>(std::popcount(words_[word_index] & low_bits));
        if (!ranks_.empty()) {
            return ranks_[word_index] + hit_count;
        }
        for (std::size_t word_id = 0; word_id < word_index; ++word_id) {
            hit_count += static_cast<std::size_t>(std::popcount(words_[word_id]));
        }
        return hit_count;
    }

    /**
     Count clear bits in a prefix.
     @param end_bit Exclusive end in the closed interval from zero to size.
     @return The count or `npos` for an invalid request.
    */
    [[nodiscard]] constexpr std::size_t rank0(std::size_t end_bit) const noexcept {
        auto const hit_count = rank1(end_bit);
        return hit_count == npos ? npos : end_bit - hit_count;
    }

    /**
     Locate a set bit.
     @param hit_index Zero-based occurrence among set bits.
     @return Its position or `npos` for an invalid or missing occurrence.
    */
    [[nodiscard]] constexpr std::size_t select1(std::size_t hit_index) const noexcept {
        return select(hit_index, true);
    }

    /**
     Locate a clear bit.
     @param hit_index Zero-based occurrence among clear bits.
     @return Its position or `npos` for an invalid or missing occurrence.
    */
    [[nodiscard]] constexpr std::size_t select0(std::size_t hit_index) const noexcept {
        return select(hit_index, false);
    }

    /**
     Locate the first set bit.
     @return Its position or `npos` if unavailable.
    */
    [[nodiscard]] constexpr std::size_t find_first_set() const noexcept { return select1(0); }

    /**
     Advance strictly past a bit.
     @param bit_index Position to skip.
     @return The next set position or `npos` if unavailable.
    */
    [[nodiscard]] constexpr std::size_t find_next_set(std::size_t bit_index) const noexcept {
        if (!valid() || bit_index >= length_ || bit_index + 1 == length_) {
            return npos;
        }
        auto word_index = (bit_index + 1) / 64;
        auto data_word = matches(word_index, true) & ~low_mask((bit_index + 1) % 64);
        while (data_word == 0) {
            if (++word_index == word_count(length_)) {
                return npos;
            }
            data_word = matches(word_index, true);
        }
        return (word_index * 64) + static_cast<std::size_t>(std::countr_zero(data_word));
    }

    /**
     Fill external directories in one linear construction.

     @pre Writable spans are disjoint from all input storage and one another.
     @param rank_output Counts of set bits preceding each logical word.
     @param one_samples Optional samples among set bits.
     @param zero_samples Optional samples among clear bits.
     @return An indexed copy or an error without changing any output.
    */
    [[nodiscard]] boost::system::result<bit_vector_view> indexed(
        std::span<std::size_t> rank_output, std::span<std::size_t> one_samples = {},
        std::span<std::size_t> zero_samples = {}) const noexcept {
        if (!valid()) {
            return error::invalid_parameters;
        }
        auto const total_words = word_count(length_);
        if (rank_output.size() < total_words) {
            return error::insufficient_capacity;
        }
        if (!one_samples.empty() || !zero_samples.empty()) {
            auto const total_ones = rank1(length_);
            auto const required_ones = one_samples.empty() ? 0 : sample_count(total_ones);
            auto const required_zeros =
                zero_samples.empty() ? 0 : sample_count(length_ - total_ones);
            if (one_samples.size() < required_ones || zero_samples.size() < required_zeros) {
                return error::insufficient_capacity;
            }
            one_samples = one_samples.first(required_ones);
            zero_samples = zero_samples.first(required_zeros);
        }
        std::size_t set_count = 0;
        for (std::size_t word_index = 0; word_index < total_words; ++word_index) {
            rank_output[word_index] = set_count;
            auto const sample_word = [&](std::span<std::size_t> sample_output,
                                         std::size_t prefix_count, bool set_value) {
                if (sample_output.empty()) {
                    return;
                }
                auto const data_word = matches(word_index, set_value);
                auto const local_hit = (stride - (prefix_count % stride)) % stride;
                if (std::cmp_less(local_hit, std::popcount(data_word))) {
                    sample_output[(prefix_count + local_hit) / stride] =
                        (word_index * 64) + within_word(data_word, local_hit);
                }
            };
            sample_word(one_samples, set_count, true);
            sample_word(zero_samples, (word_index * 64) - set_count, false);
            set_count += static_cast<std::size_t>(std::popcount(matches(word_index, true)));
        }
        auto indexed_view = *this;
        indexed_view.ranks_ = rank_output.first(total_words);
        indexed_view.ones_ = one_samples;
        indexed_view.zeros_ = zero_samples;
        return indexed_view;
    }
};
}  // namespace webcpp::intrusive
#endif
