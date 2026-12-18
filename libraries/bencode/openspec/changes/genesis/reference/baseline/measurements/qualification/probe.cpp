// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/bencode/basic_parser.hpp>
#include <webcpp/bencode/byte_string.hpp>
#include <webcpp/bencode/views.hpp>

#include <cstddef>
#include <memory_resource>
#include <new>
#include <type_traits>
#include <utility>

namespace bc = webcpp::bencode;

namespace {
using resource = std::pmr::polymorphic_allocator<std::byte>;
using text = bc::basic_byte_string<resource>;

static_assert(std::is_nothrow_move_assignable_v<bc::byte_string>);
static_assert(!std::is_nothrow_move_assignable_v<text>);

bool unequal_resources() {
    constexpr auto payload = "a payload too large to fit in the local short string buffer";
    std::pmr::monotonic_buffer_resource first;
    std::pmr::monotonic_buffer_resource second;
    text source(payload, resource(&first));
    text target{resource(&second)};
    target = std::move(source);
    if (target.get_allocator().resource() != &second || bc::as_text(target.view()) != payload) {
        return false;
    }
#ifndef WEBCPP_BENCODE_NO_EXCEPTIONS
    text blocked{resource(std::pmr::null_memory_resource())};
    try {
        blocked = std::move(target);
        return false;
    } catch (std::bad_alloc const&) {
        return blocked.get_allocator().resource() == std::pmr::null_memory_resource();
    }
#else
    return true;
#endif
}

bool after_finish() {
    auto next = [](bc::event const&) -> bc::result<bc::flow> { return bc::flow::next; };
    bc::basic_parser reader(next);
    if (!reader.write(bc::as_bytes("0:")) || !reader.finish()) {
        return false;
    }
    auto const late = reader.write(bc::as_bytes("i2e"));
    auto const again = reader.finish();
    if (late || late.error().code != bc::errc::invalid_state || late.error().offset.value != 2 ||
        again || again.error().code != bc::errc::invalid_state || again.error().offset.value != 2) {
        return false;
    }
    reader.reset();
    return reader.write(bc::as_bytes("i2e")) && reader.finish();
}

bool type_errors() {
    auto const document = bc::views::parse_view(bc::as_bytes("d1:ali2eee"));
    if (!document) {
        return false;
    }
    auto const dict = document->root();
    auto const array = dict.at("a");
    if (!array || !array->at(0)) {
        return false;
    }
    auto const index = dict.at(0);
    auto const name = array->at("a");
    auto const missing = dict.at("b");
    return !index && index.error().code == bc::errc::type_mismatch && !name &&
           name.error().code == bc::errc::type_mismatch && !missing &&
           missing.error().code == bc::errc::key_not_found;
}
}  // namespace

int main() {
    if (!after_finish()) {
        return 1;
    }
    if (!type_errors()) {
        return 2;
    }
    return unequal_resources() ? 0 : 3;
}
