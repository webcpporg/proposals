// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#ifndef WEBCPP_CBOR_DETAIL_SEMANTIC_VALIDATOR_HPP
#define WEBCPP_CBOR_DETAIL_SEMANTIC_VALIDATOR_HPP
#include <webcpp/cbor/config.hpp>

#include <array>
#include <webcpp/cbor/detail/fragment_reader.hpp>
#include <webcpp/cbor/detail/wire_scanner.hpp>

namespace webcpp::cbor::detail {
/** Validates a tag-0 text payload using bounded RFC3339/RFC4287 syntax state. */
template <class Traits, class Input>
basic_result<bool, Traits> valid_datetime(Input const& input, header const& value,
                                          read_options const& options, traversal_state& work) {
    string_reader<Traits, Input> reader(input, value, options, work);
    std::array<std::uint8_t, 19> prefix{};
    for (auto& byte : prefix) {
        const auto next = reader.next();
        if (!next)
            return next.error();
        if (!*next)
            return false;
        byte = **next;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        const char delimiter = i == 4 || i == 7     ? '-'
                               : i == 10            ? 'T'
                               : i == 13 || i == 16 ? ':'
                                                    : 0;
        if (delimiter != 0) {
            if (prefix[i] != static_cast<std::uint8_t>(delimiter))
                return false;
        } else if (prefix[i] < '0' || prefix[i] > '9')
            return false;
    }
    const auto two = [&](std::size_t i) {
        return unsigned(prefix[i] - '0') * 10U + unsigned(prefix[i + 1] - '0');
    };
    const auto year = two(0) * 100U + two(2), month = two(5), day = two(8);
    const std::array<unsigned, 12> days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12 || day < 1)
        return false;
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    if (day > days[month - 1] + (month == 2 && leap ? 1U : 0U) || two(11) > 23 || two(14) > 59 ||
        two(17) > 60)
        return false;
    auto next = reader.next();
    if (!next)
        return next.error();
    if (!*next)
        return false;
    if (**next == '.') {
        std::size_t digits = 0;
        for (;;) {
            next = reader.next();
            if (!next)
                return next.error();
            if (!*next)
                return false;
            if (**next < '0' || **next > '9')
                break;
            ++digits;
        }
        if (digits == 0)
            return false;
    }
    if (**next != 'Z') {
        if (**next != '+' && **next != '-')
            return false;
        std::array<std::uint8_t, 5> zone{};
        for (auto& byte : zone) {
            next = reader.next();
            if (!next)
                return next.error();
            if (!*next)
                return false;
            byte = **next;
        }
        if (zone[2] != ':')
            return false;
        for (auto i : {0U, 1U, 3U, 4U})
            if (zone[i] < '0' || zone[i] > '9')
                return false;
        if ((zone[0] - '0') * 10 + (zone[1] - '0') > 23 ||
            (zone[3] - '0') * 10 + (zone[4] - '0') > 59)
            return false;
    }
    next = reader.next();
    if (!next)
        return next.error();
    return !*next;
}

/** Performs optional semantic checks after structural validation, with explicit embedded frames. */
template <class Traits>
class semantic_validator {
    /** One open container or embedded root in the semantic walk. */
    struct frame {
        /** Container header; major 2 denotes an embedded-root continuation. */
        header value{};
        /** Complete parent extent, next child, and content end. */
        std::size_t end{}, next{}, content_end{};
        /** Observed element/pair and current map side. */
        std::uint64_t index{};
        bool value_pending{};
    };

    /** Layered borrowed input, with no joined byte-string buffer. */
    fragment_reader<Traits> input_;
    /** Operation policies and shared examined-item budget. */
    read_options options_;
    validation_options validation_;
    traversal_state& work_;
    /** Explicit combined container/embedded stack and inherited depth. */
    std::array<frame, Traits::max_depth + 1> stack_{};
    std::size_t used_{}, depth_{};

    /** Converts current logical offsets and prefixes rootmost semantic path components. */
    basic_diagnostic<Traits> located(basic_diagnostic<Traits> value) const {
        if (value.offset)
            value.offset = input_.physical(*value.offset);
        if (value.item_offset)
            value.item_offset = input_.physical(*value.item_offset);
        const auto suffix = value;
        value.path_size = 0;
        value.path_truncated = false;
        for (std::size_t i = 0; i < used_; ++i) {
            auto const& parent = stack_[i];
            value.append({parent.value.major == 2   ? path_kind::embedded_item
                          : parent.value.major == 4 ? path_kind::array_element
                          : parent.value_pending    ? path_kind::map_value
                                                    : path_kind::map_key,
                          parent.value.major == 2 ? 0 : parent.index});
        }
        for (std::size_t i = 0; i < suffix.path_size; ++i)
            value.append(suffix.path[i]);
        value.path_truncated = value.path_truncated || suffix.path_truncated;
        return value;
    }

    /** Creates a semantic rejection at an affected value's leading header. */
    basic_diagnostic<Traits> invalid(header const& value,
                                     errc code = errc::invalid_tag_content) const {
        return failure<Traits>(code, error_stage::validation, value.start, value.start);
    }

    /** Scans one already recognized value with shared bounded structural rules. */
    basic_result<std::size_t, Traits> extent(header const& value, bool text = false) {
        auto checks = validation_;
        checks.known_tags = false;
        checks.unique_keys = key_equivalence::none;
        if (text)
            checks.utf8 = true;
        wire_scanner<Traits, fragment_reader<Traits>> scanner(input_, options_, checks, work_,
                                                              depth_);
        return scanner.run(value);
    }

    /** Checks native exponent and exact integer/bignum mantissa shape. */
    basic_result<void, Traits> fraction(header const& value, std::size_t end) {
        if (value.major != 4 || (!value.indefinite && value.argument != 2))
            return invalid(value);
        const auto stop = end - (value.indefinite ? 1 : 0);
        if (value.payload == stop)
            return invalid(value);
        const auto exponent = read_header<Traits>(input_, value.payload, options_, work_);
        if (!exponent)
            return exponent.error();
        if (exponent->tag_count != 0 || exponent->major > 1)
            return invalid(*exponent);
        const auto middle = exponent->payload;
        if (middle == stop)
            return invalid(value);
        const auto mantissa = read_header<Traits>(input_, middle, options_, work_);
        if (!mantissa)
            return mantissa.error();
        bool integer = mantissa->major <= 1 && mantissa->tag_count == 0;
        if (!integer && mantissa->major == 2 && mantissa->tag_count == 1) {
            const auto tag = read_wire_header<Traits>(input_, middle, options_, work_);
            if (!tag)
                return tag.error();
            integer = tag->argument == 2 || tag->argument == 3;
        }
        if (!integer)
            return invalid(*mantissa);
        const auto tail = extent(*mantissa);
        if (!tail)
            return tail.error();
        if (*tail != stop)
            return invalid(value);
        return {};
    }

    /** Checks supported tags and reports whether a tag-24 payload must be entered. */
    basic_result<bool, Traits> tags(header const& value, std::size_t end) {
        if (!validation_.known_tags)
            return false;
        std::size_t position = value.start;
        bool embedded = false;
        while (position < value.type_offset) {
            const auto tag = read_wire_header<Traits>(input_, position, options_, work_);
            if (!tag)
                return tag.error();
            const auto number = tag->argument;
            position = tag->payload;
            if (number > 5 && number != 24)
                continue;
            if (position != value.type_offset)
                return invalid(value);
            if (number == 0) {
                if (value.major != 3)
                    return invalid(value);
                const auto valid = valid_datetime<Traits>(input_, value, options_, work_);
                if (!valid)
                    return valid.error();
                if (!*valid)
                    return invalid(value);
            } else if (number == 1) {
                if (value.major > 1 && value.type != kind::floating_point)
                    return invalid(value);
            } else if (number == 2 || number == 3 || number == 24) {
                if (value.major != 2)
                    return invalid(value);
                embedded = number == 24;
            } else {
                const auto valid = fraction(value, end);
                if (!valid)
                    return valid.error();
            }
        }
        return embedded;
    }

    /** Compares complete valid text contents, independently of chunk boundaries or tag bytes. */
    basic_result<bool, Traits> same_text(header const& left, header const& right) {
        string_reader<Traits, fragment_reader<Traits>> first(input_, left, options_, work_);
        string_reader<Traits, fragment_reader<Traits>> second(input_, right, options_, work_);
        for (;;) {
            const auto a = first.next(), b = second.next();
            if (!a)
                return a.error();
            if (!b)
                return b.error();
            if (*a != *b)
                return false;
            if (!*a)
                return true;
        }
    }

    /** Checks one map key against preceding keys; worst-case work is quadratic and budgeted. */
    basic_result<void, Traits> unique(header const& key, std::size_t end) {
        if (used_ == 0 || validation_.unique_keys == key_equivalence::none)
            return {};
        auto const& parent = stack_[used_ - 1];
        if (parent.value.major != 5 || parent.value_pending)
            return {};
        const bool text = validation_.unique_keys == key_equivalence::text;
        if (text) {
            if (key.major != 3)
                return invalid(key, errc::unsupported_representation);
            const auto valid = extent(key, true);
            if (!valid)
                return valid.error();
        }
        std::size_t position = parent.value.payload;
        while (position < key.start) {
            const auto previous = read_header<Traits>(input_, position, options_, work_);
            if (!previous)
                return previous.error();
            const auto previous_end = extent(*previous, text);
            if (!previous_end)
                return previous_end.error();
            bool equal = false;
            if (text) {
                const auto compared = same_text(*previous, key);
                if (!compared)
                    return compared.error();
                equal = *compared;
            } else {
                equal = compare_keys(input_.subspan(position, *previous_end - position),
                                     input_.subspan(key.start, end - key.start),
                                     encoding_profile::general) == 0;
            }
            if (equal)
                return invalid(key, errc::duplicate_key);
            const auto value = read_header<Traits>(input_, *previous_end, options_, work_);
            if (!value)
                return value.error();
            const auto after = extent(*value);
            if (!after)
                return after.error();
            position = *after;
        }
        return {};
    }

public:
    /** Binds one optional validation pass and its inherited depth/work budget. */
    semantic_validator(bytes_view input, read_options options, validation_options validation,
                       traversal_state& work, std::size_t depth)
        : input_(input), options_(options), validation_(validation), work_(work), depth_(depth) {}

    /** Checks a structurally complete root with explicit container/embedded continuations. */
    basic_result<void, Traits> run(header value, std::size_t end) {
        bool visiting = true;
        for (;;) {
            if (visiting) {
                const auto distinct = unique(value, end);
                if (!distinct)
                    return located(distinct.error());
                const auto embedded = tags(value, end);
                if (!embedded)
                    return located(embedded.error());
                if (is_container(value) || *embedded) {
                    if (depth_ >= options_.max_depth.value_or(Traits::max_depth) ||
                        used_ == stack_.size())
                        return located(failure<Traits>(errc::depth_limit, error_stage::resource,
                                                       value.type_offset, value.start));
                    frame parent{};
                    parent.value = value;
                    parent.end = end;
                    parent.next = value.payload;
                    parent.content_end = end - (value.indefinite ? 1 : 0);
                    if (*embedded) {
                        const auto opened = input_.push(value, options_, work_);
                        if (!opened)
                            return located(opened.error());
                    }
                    stack_[used_++] = parent;
                    ++depth_;
                    if (*embedded) {
                        const auto root = read_header<Traits>(input_, 0, options_, work_);
                        if (!root)
                            return located(root.error());
                        const auto root_end = extent(*root);
                        if (!root_end)
                            return located(root_end.error());
                        if (*root_end != input_.size())
                            return located(failure<Traits>(errc::trailing_data, error_stage::syntax,
                                                           *root_end, *root_end));
                        value = *root;
                        end = *root_end;
                        continue;
                    }
                    visiting = false;
                } else {
                    // Finish a leaf, then unwind completed embedded roots without recursion.
                    for (;;) {
                        if (used_ == 0)
                            return {};
                        auto& parent = stack_[used_ - 1];
                        if (parent.value.major == 2) {
                            input_.pop();
                            end = parent.end;
                            --used_;
                            --depth_;
                            continue;
                        }
                        parent.next = end;
                        if (parent.value.major == 5 && !parent.value_pending)
                            parent.value_pending = true;
                        else {
                            parent.value_pending = false;
                            ++parent.index;
                        }
                        break;
                    }
                    visiting = false;
                }
            }
            auto& parent = stack_[used_ - 1];
            if (parent.next == parent.content_end) {
                value = parent.value;
                end = parent.end;
                --used_;
                --depth_;
                // The closed container is already checked; use the common completion branch.
                for (;;) {
                    if (used_ == 0)
                        return {};
                    auto& enclosing = stack_[used_ - 1];
                    if (enclosing.value.major == 2) {
                        input_.pop();
                        end = enclosing.end;
                        --used_;
                        --depth_;
                        continue;
                    }
                    enclosing.next = end;
                    if (enclosing.value.major == 5 && !enclosing.value_pending)
                        enclosing.value_pending = true;
                    else {
                        enclosing.value_pending = false;
                        ++enclosing.index;
                    }
                    break;
                }
                continue;
            }
            const auto child = read_header<Traits>(input_, parent.next, options_, work_);
            if (!child)
                return located(child.error());
            const auto child_end = extent(*child);
            if (!child_end)
                return located(child_end.error());
            value = *child;
            end = *child_end;
            visiting = true;
        }
    }
};
}  // namespace webcpp::cbor::detail
#endif  // WEBCPP_CBOR_DETAIL_SEMANTIC_VALIDATOR_HPP
