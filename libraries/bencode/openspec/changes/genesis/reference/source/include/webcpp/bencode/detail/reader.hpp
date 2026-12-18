// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_BENCODE_DETAIL_READER_HPP
#define WEBCPP_BENCODE_DETAIL_READER_HPP

#include <webcpp/bencode/config.hpp>

#include <algorithm>
#include <boost/config.hpp>
#include <cstdint>
#include <limits>
#include <new>
#include <optional>
#include <webcpp/bencode/events.hpp>

namespace webcpp::bencode::detail {

/** A grammar position shared by all reader specializations. */
enum class parser_state : std::uint8_t {
    /** Notify the receiver before reading the root. */
    document_begin,
    /** Read a value, a dictionary key or a closing delimiter. */
    value,
    /** Read the signed decimal and its terminator. */
    integer,
    /** Accumulate the byte count up to the colon. */
    length,
    /** Consume the declared payload in available fragments. */
    payload,
    /** Complete a key or byte string, including an empty payload. */
    bytes_end,
    /** Deliver the final event for the root. */
    document_end,
    /** Enforce the selected framing policy after the root. */
    complete
};

/** One input machine for stable buffers and disposable fragments.

 Structural readers forward key fragments directly to the receiver.
 Strict readers borrow keys from a stable input and compare consecutive keys
 in each active dictionary. The index builder can skip scalar callbacks and
 run the same transitions back to back inside the current bounded input span.
*/
template <class H, bool Index = false, bool Structural = false>
class reader {
    using state = parser_state;

    H& handler_;
    parse_options options_;
    parser_workspace work_;
    byte_view source_;

    state state_ = state::document_begin;
    std::optional<diagnostic> error_;
    std::size_t depth_{};
    std::size_t total_{};
    std::size_t call_start_{};
    std::size_t tokens_{};
    std::size_t start_{};
    std::size_t payload_{};
    std::size_t digits_{};
    std::size_t length_{};
    bool key_{};
    bool zero_{};
    bool negative_{};
    bool nonminimal_{};
    bool active_{};
    bool final_{};

    [[nodiscard]] parser_frame& top() noexcept { return work_.frames[depth_ - 1]; }

    BOOST_NOINLINE void reject(diagnostic d) noexcept {
        if (error_)
            return;
        d.consumed = total_ - call_start_;
        error_ = d;
    }

    BOOST_NOINLINE void reject(errc code, std::size_t at) noexcept { reject(fail(code, at)); }

    void emit(event const& e) {
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
        try {
#endif
            auto action = handler_(e);
            if (!action) {
                reject(action.error());
            } else if (*action == flow::stop) {
                reject(fail(errc::handler_error, e.begin, stage::handler));
            }
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
        } catch (std::bad_alloc const&) {
            reject(fail(errc::allocation_failure, e.begin, stage::handler));
        } catch (...) {
            reject(fail(errc::handler_error, e.begin, stage::handler));
        }
#endif
    }

    // An index never rejects a document boundary. Keep its hot
    // operations free of the general callback switch and result object.
    void open_item(event const& e, kind type) {
        if constexpr (!Index) {
            emit(e);
        } else {
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
            try {
#endif
                auto const code = handler_.open(e, type);
                if (code != errc::success) [[unlikely]]
                    reject(fail(code, e.begin, stage::index));
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
            } catch (std::bad_alloc const&) {
                reject(fail(errc::allocation_failure, e.begin, stage::index));
            } catch (...) {
                reject(fail(errc::handler_error, e.begin, stage::handler));
            }
#endif
        }
    }

    void close_item(event const& e) {
        if constexpr (Index)
            handler_.close(e);
        else
            emit(e);
    }

    void complete_value() noexcept {
        if (depth_ == 0) {
            state_ = state::document_end;
        } else {
            ++top().count;
            top().pending = false;
            state_ = state::value;
        }
    }

    static constexpr bool digit(std::uint8_t c) noexcept { return c >= '0' && c <= '9'; }

    void begin_value(byte_view part) {
        auto const c = std::to_integer<std::uint8_t>(part.front());
        start_ = total_;
        auto const& lim = options_.limits;
        bool const dictionary = depth_ && top().type == kind::object;
        key_ = dictionary && !top().pending;
        if (c == 'e' && depth_) {
            if (dictionary && top().pending)
                return reject(errc::invalid_dictionary_key, total_);
            auto const closed = top();
            --depth_;
            ++total_;
            complete_value();
            close_item({dictionary ? event_kind::dictionary_end : event_kind::array_end,
                        {},
                        closed.begin,
                        total_,
                        0,
                        closed.count});
            return;
        }
        if (key_ && !digit(c))
            return reject(errc::invalid_dictionary_key, total_);
        if (!digit(c) && c != 'l' && c != 'd' && c != 'i')
            return reject(errc::invalid_token, total_);
        if (depth_ && !top().pending &&
            top().count >= (dictionary ? lim.max_dictionary_entries : lim.max_array_elements))
            return reject(errc::element_limit_exceeded, total_);
        if (tokens_ >= lim.max_tokens)
            return reject(errc::token_limit_exceeded, total_);
        ++tokens_;
        digits_ = 0;
        negative_ = zero_ = nonminimal_ = false;
        if (digit(c)) {
            length_ = 0;
            state_ = state::length;
            if constexpr (Index)
                index_string(part);
            return;  // the length state consumes the first digit too
        }
        if (c == 'i') {
            payload_ = ++total_;
            state_ = state::integer;
            open_item({event_kind::integer_begin, {}, start_, total_, payload_}, kind::integer);
            if constexpr (Index) {
                if (!error_ && part.size() > 1)
                    integer(part.subspan(1));
            }
            return;
        }
        if (depth_ >= lim.max_depth)
            return reject(errc::depth_limit_exceeded, total_);
        if (depth_ >= work_.frames.size()) {
            if constexpr (Structural && requires { handler_.grow_frames(depth_ + 1); }) {
                auto more = handler_.grow_frames(depth_ + 1);
                if (!more)
                    return reject(more.error().code, total_);
                work_.frames = *more;
            } else {
                return reject(errc::workspace_exhausted, total_);
            }
        }
        auto const type = c == 'l' ? kind::array : kind::object;
        work_.frames[depth_++] = parser_frame{type, start_, 0, 0, 0, false};
        ++total_;
        open_item(
            {c == 'l' ? event_kind::array_begin : event_kind::dictionary_begin, {}, start_, total_},
            type);
    }

    void finish_integer(byte_view last = {}) {
        if (!digits_)
            return reject(errc::invalid_integer, total_);
        ++total_;
        complete_value();
        close_item({event_kind::integer_end, last, start_, total_, payload_, digits_});
    }

    void integer(byte_view part) {
        auto const c = std::to_integer<std::uint8_t>(part.front());
        if (c == 'e')
            return finish_integer();
        // Only the first digit carries a sign or a leading-zero rule.
        // Scan the remaining run without updating three flags per byte.
        std::size_t n{};
        if (!digits_) {
            if (c == '-' && !negative_) {
                negative_ = true;
                ++n;
            }
            if (n < part.size()) {
                auto const first = std::to_integer<std::uint8_t>(part[n]);
                if (digit(first) && !(negative_ && first == '0') &&
                    options_.limits.max_integer_digits) {
                    zero_ = first == '0';
                    ++digits_;
                    ++n;
                }
            }
        }
        if (digits_ && !zero_) {
            auto const room = options_.limits.max_integer_digits - digits_;
            auto const end = n + (std::min)(room, part.size() - n);
            auto const from = n;
            while (n < end && digit(std::to_integer<std::uint8_t>(part[n])))
                ++n;
            digits_ += n - from;
        }
        if (!n) {
            if (!digit(c) || zero_ || (negative_ && !digits_ && c == '0'))
                return reject(errc::invalid_integer, total_);
            return reject(errc::digit_limit_exceeded, total_);
        }
        total_ += n;
        // Only the current bounded span can supply a terminator. A named
        // callback receives the last fragment and its projection together.
        if constexpr (Index || Structural) {
            if (n < part.size() && part[n] == std::byte{'e'})
                return finish_integer(part.first(n));
        }
        if constexpr (!Index)
            emit({event_kind::integer_part, part.first(n), start_, total_, payload_});
    }

    void length(std::uint8_t c) {
        auto const& lim = options_.limits;
        if (digit(c)) {
            if (digits_ >= lim.max_length_digits)
                return reject(errc::digit_limit_exceeded, total_);
            if (!digits_)
                zero_ = c == '0';
            else if (zero_) {
                if (options_.policy == parsing_mode::strict)
                    return reject(errc::non_canonical_encoding, start_);
                nonminimal_ = true;
            }
            auto const d = static_cast<std::size_t>(c - '0');
            if (length_ > ((std::numeric_limits<std::size_t>::max)() - d) / 10)
                return reject(errc::integer_overflow, total_);
            if (d > lim.max_string_size || length_ > (lim.max_string_size - d) / 10)
                return reject(errc::size_limit_exceeded, total_);
            length_ = length_ * 10 + d;
            ++digits_;
            ++total_;
            return;
        }
        if (c != ':')
            return reject(errc::invalid_string_length, total_);
        begin_bytes();
    }

    void begin_bytes() {
        payload_ = ++total_;
        state_ = length_ ? state::payload : state::bytes_end;
        if constexpr (Structural && requires { handler_.start_key(length_, start_); }) {
            if (key_) {
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
                try {
#endif
                    auto outcome = handler_.start_key(length_, start_);
                    if (!outcome)
                        return reject(outcome.error());
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
                } catch (std::bad_alloc const&) {
                    return reject(errc::allocation_failure, start_);
                } catch (...) {
                    return reject(errc::handler_error, start_);
                }
#endif
            }
        }
        if (!key_)
            open_item({event_kind::bytes_begin, {}, start_, total_, payload_, length_, nonminimal_},
                      kind::byte_string);
    }

    void payload(byte_view part) {
        auto const used = total_ - payload_;
        auto const left = length_ - used;
        auto const bytes = part.first((std::min)(left, part.size()));
        total_ += bytes.size();
        if (bytes.size() == left)
            state_ = state::bytes_end;
        if constexpr (!Index) {
            if (Structural && key_)
                emit({event_kind::key, bytes, start_, total_, payload_, length_, nonminimal_});
            else if (!key_)
                emit({event_kind::bytes_part, bytes, start_, total_, payload_, length_,
                      nonminimal_});
        }
    }

    void finish_bytes() {
        if (!key_) {
            complete_value();
            close_item({event_kind::bytes_end, {}, start_, total_, payload_, length_, nonminimal_});
            return;
        }
        if constexpr (Structural) {
            top().pending = true;
            state_ = state::value;
            if (!length_)
                emit({event_kind::key, {}, start_, total_, payload_, 0, nonminimal_});
            return;
        }
        auto& frame = top();
        auto const current = source_.subspan(payload_, length_);
        auto const previous = source_.subspan(frame.previous_offset, frame.previous_size);
        if (frame.count && !byte_less{}(previous, current)) {
            auto const code = byte_less{}(current, previous) ? errc::unordered_dictionary_keys
                                                             : errc::duplicate_dictionary_key;
            return reject(code, start_);
        }
        frame.previous_offset = payload_;
        frame.previous_size = length_;
        frame.pending = true;
        state_ = state::value;
        open_item({event_kind::key, current, start_, total_, payload_, length_, nonminimal_},
                  kind::byte_string);
    }

    // The caller has already capped part at the document budget. A partial
    // length or payload falls back to the common budget and end-of-input checks.
    void index_string(byte_view part) {
        // The short canonical forms need no overflow arithmetic. Slow or
        // malformed prefixes still use length() for exact failure positions.
        auto const& lim = options_.limits;
        auto const first = std::to_integer<unsigned>(part[0]) - '0';
        if (part.size() >= 2 && part[1] == std::byte{':'} && lim.max_length_digits &&
            first <= lim.max_string_size) {
            length_ = first;
            ++total_;
            part = part.subspan(2);
            begin_bytes();
        } else if (part.size() >= 3 && first && part[2] == std::byte{':'} &&
                   digit(std::to_integer<std::uint8_t>(part[1])) && lim.max_length_digits >= 2 &&
                   first * 10 + (std::to_integer<unsigned>(part[1]) - '0') <= lim.max_string_size) {
            length_ = first * 10 + (std::to_integer<unsigned>(part[1]) - '0');
            total_ += 2;
            part = part.subspan(3);
            begin_bytes();
        }
        if (error_)
            return;
        while (!part.empty() && state_ == state::length) {
            length(std::to_integer<std::uint8_t>(part.front()));
            if (error_)
                return;
            part = part.subspan(1);
        }
        if (state_ != state::length) {
            total_ += (std::min)(length_, part.size());
            if (length_ <= part.size()) {
                state_ = state::bytes_end;
                finish_bytes();
            }
        }
    }

    // Drain pending zero-byte transitions before testing for more input.
    void step(byte_view part) {
        if (state_ == state::document_begin) {
            state_ = state::value;
            if constexpr (!Index)
                emit({event_kind::document_begin});
            return;
        }
        if (state_ == state::bytes_end)
            return finish_bytes();
        if (state_ == state::document_end) {
            state_ = state::complete;
            if constexpr (!Index)
                emit({event_kind::document_end, {}, 0, total_});
            return;
        }
        switch (state_) {
            case state::value:
                if constexpr (Index) {
                    // A single bounded span can carry several complete values.
                    // Let consume() handle the next budget, EOF or framing boundary.
                    auto const end = total_ + part.size();
                    do {
                        begin_value(part);
                        part = part.last(end - total_);
                    } while (!error_ && state_ == state::value && !part.empty());
                    return;
                } else {
                    return begin_value(part);
                }
            case state::integer: return integer(part);
            case state::length: return length(std::to_integer<std::uint8_t>(part.front()));
            case state::payload: return payload(part);
            default: return reject(errc::invalid_state, total_);
        }
    }

    void consume_steps(byte_view input) {
        while (!error_) {
            auto const part = input.subspan(total_ - call_start_);
            if (state_ == state::complete) {
                if (!part.empty() && options_.mode == framing::document) {
                    reject(errc::trailing_data, total_);
                }
                break;
            }
            if (state_ == state::document_begin || state_ == state::document_end ||
                state_ == state::bytes_end) {
                step({});
                continue;
            }
            if (part.empty()) {
                if (final_) {
                    reject(state_ == state::payload ? errc::incomplete_string
                                                    : errc::incomplete_document,
                           total_);
                }
                break;
            }
            auto const room = options_.limits.max_document_size - total_;
            if (!room) {
                reject(errc::size_limit_exceeded, total_);
                break;
            }
            step(part.first((std::min)(part.size(), room)));
        }
    }

public:
    /** A structural reader never retains a pointer into an input fragment. */
    reader(H& h, parse_options opt, parser_workspace work) noexcept
        requires Structural
        : handler_(h), options_(opt), work_(work) {}

    /** Stable readers borrow the complete source to compare dictionary keys. */
    reader(H& h, parse_options opt, parser_workspace work, byte_view source) noexcept
        requires(!Structural)
        : handler_(h), options_(opt), work_(work), source_(source) {}

    /** Resets progress and diagnostics between documents. */
    void reset() noexcept {
        if (active_)
            return reject(errc::invalid_state, total_);
        state_ = state::document_begin;
        error_.reset();
        depth_ = total_ = call_start_ = tokens_ = start_ = 0;
        final_ = false;
    }

    /** Drives the state machine until completion, error or input exhaustion. */
    [[nodiscard]] result<progress> consume(byte_view input, bool final) {
        if (error_)
            return *error_;
        if (active_) {
            reject(errc::invalid_state, total_);
            return *error_;
        }
        call_start_ = total_;
        if (final_ && !input.empty()) {
            reject(errc::invalid_state, total_);
            return *error_;
        }
        active_ = true;
        final_ = final_ || final;
        // A fragment wholly inside one string cannot end a value. Preserve
        // the normal callback, error and budget checks on this path.
        if (!Index && !final_ && state_ == state::payload && !input.empty() &&
            input.size() < length_ - (total_ - payload_) &&
            input.size() <= options_.limits.max_document_size - total_) {
            payload(input);
        } else {
            consume_steps(input);
        }
        active_ = false;
        if (error_)
            return *error_;
        auto const status =
            state_ == state::complete ? parse_status::item_complete : parse_status::need_input;
        return progress{total_ - call_start_, status};
    }
};

}  // namespace webcpp::bencode::detail

#endif
