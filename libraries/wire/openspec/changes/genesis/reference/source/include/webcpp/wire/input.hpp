// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_WIRE_INPUT_HPP
#define WEBCPP_WIRE_INPUT_HPP

#include <webcpp/wire/config.hpp>

#include <webcpp/wire/destination.hpp>
#include <webcpp/wire/error.hpp>
#include <webcpp/wire/event.hpp>
#include <webcpp/wire/project.hpp>
#include <webcpp/wire/schema.hpp>
#include <webcpp/wire/visitor.hpp>

#include <boost/charconv/from_chars.hpp>
#include <boost/mp11.hpp>
#include <boost/system/error_code.hpp>
#include <boost/variant2/variant.hpp>

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace webcpp::wire {

/** The result of offering one event to a value under construction. */
enum class accept : std::uint8_t {
    /** The value needs more events. */
    pending,
    /** The value is complete. */
    complete,
    /** The error code is set. */
    failed,
};

namespace detail {

/** Whether a binding reads bytes events into std::string, false by default. */
template <class B>
consteval bool strings_accept_bytes() {
    if constexpr (requires { B::strings_accept_bytes; }) {
        return B::strings_accept_bytes;
    } else {
        return false;
    }
}

/** Whether a binding reads text events into std::string, true by default. */
template <class B>
consteval bool strings_accept_text() {
    if constexpr (requires { B::strings_accept_text; }) {
        return B::strings_accept_text;
    } else {
        return true;
    }
}

/** The event kind of record keys in a binding's events, text by default. */
template <class B>
consteval event_kind record_key_kind() {
    if constexpr (requires { B::record_key_kind; }) {
        return B::record_key_kind;
    } else {
        return event_kind::text;
    }
}

/** Bounded storage for a decimal spelling of an integer. */
struct decimal_buffer {
    /** The characters received so far. */
    std::array<char, 48> digits{};
    /** The number of characters held in digits. */
    std::size_t size{};
    /** Whether the spelling did not fit in digits. */
    bool overflow{};

    /** Forget the spelling. */
    void clear() noexcept {
        size = 0;
        overflow = false;
    }

    /** Append one fragment, or record an overflow when it does not fit. */
    void append(byte_view part) noexcept {
        if (part.size() > digits.size() - size) {
            overflow = true;
            return;
        }
        std::memcpy(digits.data() + size, part.data(), part.size());
        size += part.size();
    }
};

/** Convert a complete leaf. A binding may replace the generic conversion. */
template <class B, class T>
struct input_state {
    // No [[no_unique_address]]: Clang 18.1 on arm64 crashes in GlobalISel at -O0 with it.
    /** The decimal spelling of an integral leaf; nothing for another type. */
    std::conditional_t<std::integral<T>, decimal_buffer, std::monostate> decimal{};
    /** Whether a fragmented value is being assembled. */
    bool started{};

    /** Offer one event to the leaf, through the binding's accept_leaf when it has one. */
    accept operator()(T& out, event const& e, boost::system::error_code& ec,
                      project_options const& /*opt*/) {
        if constexpr (requires { B::accept_leaf(out, e, ec); }) {
            return B::accept_leaf(out, e, ec);
        } else if constexpr (std::same_as<T, bool>) {
            return read_boolean(out, e, ec);
        } else if constexpr (std::integral<T>) {
            return read_integer(out, e, ec);
        } else if constexpr (std::floating_point<T>) {
            return read_floating(out, e, ec);
        } else if constexpr (std::same_as<T, std::string>) {
            return read_string(out, e, ec);
        } else if constexpr (std::same_as<T, std::vector<std::byte>>) {
            return read_octets(out, e, ec);
        } else {
            static_assert(sizeof(T) == 0, "the binding admits a leaf it cannot read from events");
        }
    }

    /** Set the binding's code for a condition and report the failure. */
    static accept fail(boost::system::error_code& ec, errc why) {
        ec = failure<B>(why);
        return accept::failed;
    }

private:
    static accept read_boolean(T& out, event const& e, boost::system::error_code& ec) {
        if (e.kind != event_kind::boolean) {
            return fail(ec, errc::type_mismatch);
        }
        out = e.argument != 0;
        return accept::complete;
    }

    accept read_integer(T& out, event const& e, boost::system::error_code& ec) {
        if (e.kind == event_kind::integer) {
            auto value = to_integer<T>(e);
            if (!value) {
                return fail(ec, value.error() == errc::integer_overflow ? errc::integer_overflow
                                                                        : errc::type_mismatch);
            }
            out = *value;
            return accept::complete;
        }
        if (e.kind == event_kind::decimal) {
            return read_decimal(out, e, ec);
        }
        return fail(ec, errc::type_mismatch);
    }

    accept read_decimal(T& out, event const& e, boost::system::error_code& ec) {
        if (!started) {
            decimal.clear();
            started = true;
        }
        decimal.append(e.data);
        if (e.partial) {
            return accept::pending;
        }
        started = false;
        // A syntactically valid decimal that does not fit the target is
        // an overflow, never a type mismatch.
        if (decimal.overflow) {
            return fail(ec, errc::integer_overflow);
        }
        T value{};
        auto const* first = decimal.digits.data();
        auto const* last = first + decimal.size;
        if constexpr (std::is_unsigned_v<T>) {
            // A minus sign is an overflow unless every digit is zero ("-0" is zero).
            if (first != last && *first == '-') {
                bool const zero = std::all_of(first + 1, last, [](char c) { return c == '0'; });
                if (!zero || first + 1 == last) {
                    return fail(ec, errc::integer_overflow);
                }
                out = 0;
                return accept::complete;
            }
        }
        auto const r = boost::charconv::from_chars(first, last, value, 10);
        if (r.ec == std::errc::result_out_of_range) {
            return fail(ec, errc::integer_overflow);
        }
        if (r.ec != std::errc{} || r.ptr != last) {
            return fail(ec, errc::type_mismatch);
        }
        out = value;
        return accept::complete;
    }

    static accept read_floating(T& out, event const& e, boost::system::error_code& ec) {
        if (e.kind != event_kind::floating) {
            return fail(ec, errc::type_mismatch);
        }
        if constexpr (std::same_as<T, float>) {
            auto const f = static_cast<float>(e.number);
            // A NaN keeps its meaning in a float; any other value must convert exactly.
            bool const both_nan = std::isnan(f) && std::isnan(e.number);
            if (static_cast<double>(f) != e.number && !both_nan) {
                return fail(ec, errc::unsupported_value);
            }
            out = f;
        } else {
            out = static_cast<T>(e.number);
        }
        return accept::complete;
    }

    accept read_string(T& out, event const& e, boost::system::error_code& ec) {
        bool const ok = (e.kind == event_kind::text && strings_accept_text<B>()) ||
                        (e.kind == event_kind::bytes && strings_accept_bytes<B>());
        if (!ok) {
            return fail(ec, errc::type_mismatch);
        }
        if (!started) {
            out.clear();
            started = true;
        }
        out.append(as_text(e.data));
        if (e.partial) {
            return accept::pending;
        }
        started = false;
        return accept::complete;
    }

    accept read_octets(T& out, event const& e, boost::system::error_code& ec) {
        if (e.kind != event_kind::bytes) {
            return fail(ec, errc::type_mismatch);
        }
        if (!started) {
            out.clear();
            started = true;
        }
        out.insert(out.end(), e.data.begin(), e.data.end());
        if (e.partial) {
            return accept::pending;
        }
        started = false;
        return accept::complete;
    }
};

/** Set the binding's code for a condition and report the failure. */
template <class B>
accept fail_input(boost::system::error_code& ec, errc why) {
    ec = failure<B>(why);
    return accept::failed;
}

/** Fill a sequence one staged element at a time. */
template <class B, class T>
    requires sequence_for<T, B>
struct input_state<B, T> {
    /** The element type. */
    using value_type = std::ranges::range_value_t<T const>;
    /** Whether the begin event was seen. */
    bool open{};
    /** The element under construction, staged until it is complete. */
    std::optional<value_type> element;
    /** The input state of the element under construction. */
    input_state<B, value_type> child{};

    /** Offer one event to the sequence. */
    accept operator()(T& out, event const& e, boost::system::error_code& ec,
                      project_options const& opt) {
        if (!open) {
            if (e.kind != event_kind::begin_array) {
                return fail_input<B>(ec, errc::type_mismatch);
            }
            open = true;
            return accept::pending;
        }
        if (!element) {
            if (e.kind == event_kind::end_array) {
                open = false;
                return accept::complete;
            }
            element.emplace();
        }
        auto const r = child(*element, e, ec, opt);
        if (r == accept::complete) {
            child = {};
            bool const stored = wire::commit<B>(out, std::move(*element), ec);
            element.reset();
            if (!stored) {
                return accept::failed;
            }
            return accept::pending;
        }
        return r;
    }
};

/** Fill a dynamic map one complete entry at a time. */
template <class B, class T>
    requires map_for<T, B>
struct input_state<B, T> {
    /** The key type of the map. */
    using key_type = T::key_type;
    /** The mapped type of the map. */
    using mapped_type = T::mapped_type;
    /** Whether the begin event was seen. */
    bool open{};
    /** Whether the key of the current entry is complete. */
    bool in_value{};
    /** The key of the current entry, staged until the entry is complete. */
    std::optional<key_type> key;
    /** The value of the current entry, staged until it is complete. */
    std::optional<mapped_type> value;
    /** The input state of the key under construction. */
    input_state<B, key_type> key_state{};
    /** The input state of the value under construction. */
    input_state<B, mapped_type> value_state{};

    /** Offer one event to the map. */
    accept operator()(T& out, event const& e, boost::system::error_code& ec,
                      project_options const& opt) {
        if (!open) {
            if (e.kind != event_kind::begin_map) {
                return fail_input<B>(ec, errc::type_mismatch);
            }
            open = true;
            return accept::pending;
        }
        if (!in_value) {
            if (!key) {
                if (e.kind == event_kind::end_map) {
                    open = false;
                    return accept::complete;
                }
                key.emplace();
            }
            auto const r = key_state(*key, e, ec, opt);
            if (r == accept::complete) {
                key_state = {};
                in_value = true;
                value.emplace();
                return accept::pending;
            }
            return r;
        }
        // Both are engaged here, unless constructing the value threw: that state is refused.
        if (!key || !value) {
            return fail_input<B>(ec, errc::invalid_state);
        }
        auto const r = value_state(*value, e, ec, opt);
        if (r != accept::complete) {
            return r;
        }
        value_state = {};
        in_value = false;
        bool const stored = wire::insert_entry<B>(out, std::move(*key), std::move(*value), ec);
        key.reset();
        value.reset();
        return stored ? accept::pending : accept::failed;
    }
};

/** Hold the input state of the active member of a record only. */
template <class B, class T>
class input_members {
    template <class D>
    using state = input_state<B, std::remove_cvref_t<decltype(std::declval<T&>().*D::pointer)>>;
    using types = boost::mp11::mp_unique<boost::mp11::mp_transform<state, public_members<T>>>;
    boost::mp11::mp_rename<boost::mp11::mp_push_front<types, boost::variant2::monostate>,
                           boost::variant2::variant>
        active_;

public:
    /** The state of a member of type M, replacing the state of another member. */
    template <class M>
    input_state<B, M>& get() {
        if (auto* current = boost::variant2::get_if<input_state<B, M>>(&active_)) {
            return *current;
        }
        return active_.template emplace<input_state<B, M>>();
    }

    /** Drop the state of the member that completed. */
    void finish() { active_.template emplace<0>(); }
};

/** Read a described record: keys matched by name, closed by default. */
template <class B, class T>
    requires record_for<T, B>
struct input_state<B, T> {
    /** The record's schema under the binding. */
    using schema = record_schema<T, B>;
    /** The length of the longest described key, the size of the key storage. */
    static constexpr std::size_t longest = [] {
        std::size_t n = 0;
        for (auto const name : schema::declared) {
            n = (std::max)(n, name.size());
        }
        return n;
    }();

    /** What the reader expects next. */
    enum class phase : std::uint8_t {
        /** The begin event of the record. */
        open,
        /** A key, or the end of the record. */
        key,
        /** The value of the matched member. */
        value,
        /** The value of an ignored key, skipped whole. */
        skip,
    };
    /** The current phase. */
    phase state{};
    /** The key received so far, truncated after longest + 1 bytes. */
    std::array<char, longest + 1> key_bytes{};
    /** The length of the key received so far, counting what did not fit. */
    std::size_t key_size{};
    /** Whether a fragmented key is being assembled. */
    bool key_started{};
    /** The declaration index of the matched member. */
    std::size_t member{};
    /** The depth of the ignored value being skipped. */
    std::size_t skip_depth{};
    /** The members already seen, to report repeated and missing keys. */
    std::bitset<schema::count == 0 ? 1 : schema::count> seen;
    /** The input state of the active member. */
    input_members<B, T> child;

    /** Offer one event to the record. */
    accept operator()(T& out, event const& e, boost::system::error_code& ec,
                      project_options const& opt) {
        switch (state) {
            case phase::open:
                if (e.kind != event_kind::begin_map) {
                    return fail_input<B>(ec, errc::type_mismatch);
                }
                state = phase::key;
                seen.reset();
                return accept::pending;
            case phase::key: return key(e, ec, opt);
            case phase::value: return value(out, e, ec, opt);
            case phase::skip: return skipping(e);
        }
        return accept::pending;
    }

private:
    accept key(event const& e, boost::system::error_code& ec, project_options const& opt) {
        if (!key_started && e.kind == event_kind::end_map) {
            state = phase::open;
            if (seen.count() != schema::count) {
                return fail_input<B>(ec, errc::missing_field);
            }
            return accept::complete;
        }
        if (e.kind != record_key_kind<B>()) {
            return fail_input<B>(ec, errc::type_mismatch);
        }
        if (!key_started) {
            key_size = 0;
            key_started = true;
        }
        // Keys longer than every described name can only be unknown.
        auto const room = key_bytes.size() - (std::min)(key_size, key_bytes.size());
        auto const n = (std::min)(room, e.data.size());
        if (n) {
            std::memcpy(key_bytes.data() + key_size, e.data.data(), n);
        }
        key_size += e.data.size();
        if (e.partial) {
            return accept::pending;
        }
        key_started = false;
        member = key_size <= longest ? schema::find(std::string_view(key_bytes.data(), key_size))
                                     : schema::npos;
        if (member == schema::npos) {
            if (opt.unknown == unknown_keys::reject) {
                return fail_input<B>(ec, errc::unknown_field);
            }
            state = phase::skip;
            skip_depth = 0;
            return accept::pending;
        }
        if (seen.test(member)) {
            return fail_input<B>(ec, errc::duplicate_key);
        }
        seen.set(member);
        state = phase::value;
        return accept::pending;
    }

    accept value(T& out, event const& e, boost::system::error_code& ec,
                 project_options const& opt) {
        if constexpr (schema::count == 0) {
            std::unreachable();  // no key of an empty record is found
        } else {
            return schema::visit(out, member, [&](auto& field) {
                using field_type = std::remove_cvref_t<decltype(field)>;
                auto& current = child.template get<field_type>();
                auto const r = current(field, e, ec, opt);
                if (r == accept::complete) {
                    child.finish();
                    state = phase::key;
                    return accept::pending;
                }
                return r;
            });
        }
    }

    accept skipping(event const& e) {
        if (e.kind == event_kind::begin_array || e.kind == event_kind::begin_map) {
            ++skip_depth;
            return accept::pending;
        }
        if (e.kind == event_kind::end_array || e.kind == event_kind::end_map) {
            --skip_depth;
        } else if (e.partial || e.kind == event_kind::tag) {
            return accept::pending;
        }
        if (skip_depth == 0) {
            state = phase::key;
        }
        return accept::pending;
    }
};

}  // namespace detail

/** A visitor that fills an application destination from generic events.

    The same schema as output and projection applies. A root sequence or map
    is cleared at its first event and receives each entry as soon as it is
    complete, so a failure can leave a prefix of complete entries. A record
    or scalar root is staged and assigned only when complete. Record keys are
    matched against the described names in bounded storage, without
    allocating; dynamic keys and strings are built in their destinations.
    Errors use the binding's domain. No navigation index is built.
    @tparam T Destination type.
    @tparam B Format binding.
    @see "Typed input"
*/
template <class T, class B>
    requires destination_for<T, B>
class typed_reader {
    static constexpr bool collection = sequence_for<T, B> || map_for<T, B>;

    T* out_;
    std::optional<T> staged_;
    detail::input_state<B, T> state_{};
    project_options options_;
    bool started_{};
    bool done_{};

public:
    /** Bind a destination.
        @param out Destination kept alive while events are delivered.
        @param options Policy for unknown record keys.
    */
    explicit typed_reader(T& out, project_options options = {}) noexcept
        : out_(std::addressof(out)), options_(options) {}

    /** Offer one event.
        @param e Event.
        @param ec Set on failure.
        @return flow::next, or flow::stop after the root completes.
    */
    flow operator()(event const& e, boost::system::error_code& ec) {
        if (done_) {
            ec = failure<B>(errc::invalid_state);
            return flow::next;
        }
        if (!started_) {
            started_ = true;
            if constexpr (collection) {
                wire::start<B>(*out_);
            } else {
                staged_.emplace();
            }
        }
        if constexpr (!collection) {
            // The staged root exists from the first event on, unless constructing it threw.
            if (!staged_) {
                ec = failure<B>(errc::invalid_state);
                return flow::next;
            }
        }
        auto& target = [&] -> T& {
            if constexpr (collection) {
                return *out_;
            } else {
                return *staged_;
            }
        }();
        auto const r = state_(target, e, ec, options_);
        if (r == accept::complete) {
            done_ = true;
            if constexpr (!collection) {
                wire::commit<B>(*out_, std::move(*staged_), ec);
                staged_.reset();
            }
            return flow::stop;
        }
        return flow::next;
    }

    /** Whether the root value is complete.
        @return True once the event that completes the root was accepted.
    */
    [[nodiscard]] bool done() const noexcept { return done_; }
};

}  // namespace webcpp::wire

#endif  // WEBCPP_WIRE_INPUT_HPP
