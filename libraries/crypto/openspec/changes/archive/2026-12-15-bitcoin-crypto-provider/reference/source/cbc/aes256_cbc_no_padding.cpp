// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

#include <webcpp/crypto/unauthenticated_encryption/aes256_cbc_no_padding.hpp>

#include <webcpp/secure/erase_secret.hpp>
#include <webcpp/secure/timing_guard.hpp>

#include <crypto/aes.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <span>

namespace webcpp::crypto::unauthenticated_encryption {
namespace {

using cbc = aes256_cbc_no_padding;
using read_bytes = std::span<std::uint8_t const>;
using write_bytes = std::span<std::uint8_t>;
static_assert(AES_BLOCKSIZE == cbc::block_size && AES256_KEYSIZE == cbc::key_type::extent);

// Both ranges are nonempty. std::less also orders pointers into unrelated arrays.
bool overlaps(read_bytes left, read_bytes right) noexcept {
    std::less<std::uint8_t const*> const before;
    return before(left.data(), right.data() + right.size()) &&
           before(right.data(), left.data() + left.size());
}

// Core 31 keeps the expanded key in the object. Wipe storage after destruction, even
// if construction fails. Core 32 manages its own separate secure allocations.
template <typename Engine>
struct storage {
    alignas(Engine) std::byte bytes[sizeof(Engine)];

    ~storage() { secure::erase_secret(bytes); }
};

template <typename Engine, auto Transform>
boost::system::result<void> apply(cbc::key_type key, cbc::iv_type iv, read_bytes input,
                                  write_bytes output) noexcept {
    if (input.size() > cbc::max_input_size)
        return error::message_too_long;
    if (input.size() != output.size() || input.size() % cbc::block_size != 0)
        return error::invalid_input_size;
    if (input.empty())
        return {};
    if (overlaps(output, input) || overlaps(output, key) || overlaps(output, iv))
        return error::invalid_input_size;

    storage<Engine> state;
    try {
        auto* engine = ::new (state.bytes) Engine(key.data(), iv.data(), false);
        auto const destroy = [](Engine* object) noexcept { std::destroy_at(object); };
        std::unique_ptr<Engine, decltype(destroy)> const owner(engine, destroy);
        int const length = static_cast<int>(input.size());
        if ((engine->*Transform)(input.data(), length, output.data()) == length)
            return {};
    } catch (...) {
        // The exception-enabled bridge contains Core's allocator failures.
    }
    secure::erase_secret(output);
    return error::backend_failure;
}

}  // namespace

boost::system::result<void> aes256_cbc_no_padding::encrypt(key_type key, iv_type iv,
                                                           read_bytes input,
                                                           write_bytes output) noexcept {
    secure::timing_guard const timing_scope;
    return apply<AES256CBCEncrypt, &AES256CBCEncrypt::Encrypt>(key, iv, input, output);
}

boost::system::result<void> aes256_cbc_no_padding::decrypt(key_type key, iv_type iv,
                                                           read_bytes input,
                                                           write_bytes output) noexcept {
    secure::timing_guard const timing_scope;
    return apply<AES256CBCDecrypt, &AES256CBCDecrypt::Decrypt>(key, iv, input, output);
}

}  // namespace webcpp::crypto::unauthenticated_encryption
