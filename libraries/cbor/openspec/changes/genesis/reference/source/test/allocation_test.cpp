// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)
#include <array>
#include <boost/core/lightweight_test.hpp>
#include <cstdlib>
#include <new>
#include <webcpp/cbor/adapters/handler.hpp>
#include <webcpp/cbor/config.hpp>
#include <webcpp/cbor/cursor.hpp>
#include <webcpp/cbor/encoder.hpp>
#include <webcpp/cbor/parser.hpp>
#include <webcpp/cbor/validate.hpp>
#include <webcpp/cbor/view.hpp>
#include <webcpp/cbor/views/index.hpp>

namespace {
std::size_t allocations{};
}

void* operator new(std::size_t size) {
    ++allocations;
    if (void* memory = std::malloc(size == 0 ? 1 : size))
        return memory;
    std::abort();
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

void* operator new(std::size_t size, std::align_val_t alignment) {
    ++allocations;
    const auto align = static_cast<std::size_t>(alignment);
    const auto count = (size == 0 ? align : (size + align - 1) / align * align);
    if (void* memory = std::aligned_alloc(align, count))
        return memory;
    std::abort();
}

void* operator new[](std::size_t size, std::align_val_t alignment) {
    return ::operator new(size, alignment);
}

void operator delete(void* memory, std::align_val_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::align_val_t) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t, std::align_val_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t, std::align_val_t) noexcept {
    std::free(memory);
}

namespace cbor = webcpp::cbor;

// Full-capacity traversal, index operations, parser/encoder state and failures use no heap.
void bounded_core() {
    std::array<std::uint8_t, 65> input{};
    input.fill(0x81);
    input.back() = 0;
    std::array<std::uint8_t, 66> too_deep{};
    too_deep.fill(0x81);
    too_deep.back() = 0;
    std::array<std::uint8_t, 128> output{};
    std::array<char, 512> diagnostic_text{};
    const std::array<std::uint8_t, 4> malformed{0x81, 0x62, 0xc0, 0xae};
    const std::array<std::uint8_t, 3> indexed_input{0x82, 1, 2};
    std::array<cbor::views::index_record, 2> records{};
    const auto before = allocations;
    bool okay = cbor::views::validate(input).has_value();
    auto deep = cbor::views::validate(too_deep);
    okay = okay && !deep;
    auto invalid = cbor::views::validate(malformed);
    okay = okay && !invalid;
    if (!invalid) {
        auto formatted = cbor::format_diagnostic(invalid.error(), diagnostic_text);
        okay = okay && formatted.has_value();
    }
    auto view = cbor::views::read(input);
    if (view) {
        auto array = view->root().as_array();
        okay = okay && array.has_value();
        if (array) {
            auto it = array->begin();
            auto copy = it;
            okay = okay && (*it).has_value() && (*copy).has_value();
            ++it;
            okay = okay && it == array->end();
        }
    } else
        okay = false;
    cbor::bytes_cursor cursor(input);
    for (;;) {
        auto event = cursor.next();
        if (!event) {
            okay = false;
            break;
        }
        if (!*event)
            break;
    }
    auto parser = cbor::basic_parser(cbor::adapters::event_handler(
        [](cbor::event_view const&) -> cbor::result<cbor::event_action> {
            return cbor::event_action::proceed;
        }));
    for (auto byte : input) {
        auto progress = parser.write_some({&byte, 1});
        okay = okay && progress.has_value();
    }
    okay = okay && parser.finish().has_value();
    cbor::bytes_encoder encoder{cbor::span_sink(output)};
    for (unsigned i = 0; i < 64; ++i)
        okay = okay && encoder.begin_array(1).has_value();
    okay = okay && encoder.unsigned_integer(0).has_value();
    for (unsigned i = 0; i < 64; ++i)
        okay = okay && encoder.end_array().has_value();
    okay = okay && encoder.finish().has_value();
    encoder.reset(cbor::span_sink(std::span(output).first(0)));
    okay = okay && !encoder.null() && !encoder.finish();
    auto indexed_document = cbor::views::read(indexed_input);
    if (indexed_document) {
        auto array = indexed_document->root().as_array();
        if (array) {
            cbor::views::index_workspace workspace(records);
            auto indexed = array->indexed(workspace);
            okay = okay && indexed.has_value();
            if (indexed) {
                auto position = indexed->begin();
                for (unsigned repeat = 0; repeat < 10000; ++repeat) {
                    auto copy = position;
                    ++copy;
                    const auto number = (*copy).as_uint64();
                    okay = okay && number.has_value() && *number == 2;
                }
            }
        } else
            okay = false;
    } else
        okay = false;
    const auto after = allocations;
    BOOST_TEST(okay);
    BOOST_TEST_EQ(before, after);
}

int main() {
    const auto before = allocations;
    void* check = ::operator new(8);
    BOOST_TEST_EQ(allocations, before + 1);
    ::operator delete(check);
    bounded_core();
    return boost::report_errors();
}
