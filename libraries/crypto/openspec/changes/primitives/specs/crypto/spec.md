## ADDED Requirements

### Requirement: ChaCha20: RFC 8439's raw stream cipher
`<webcpp/crypto/ciphers/chacha20.hpp>` SHALL declare `ciphers::chacha20<Backend>`, an alias of `ciphers::basic_chacha20<families::chacha20, Backend>` whose default `Backend` is `default_backend_t<families::chacha20>`, with `key_size` 32, `nonce_size` 12, `block_size` 64, `counter_type` `std::uint32_t` and `max_message_size` 2^38. `from_key(key_bytes)` SHALL return `result<basic_chacha20>`, `invalid_key_size` for any other size than 32. `apply_keystream(nonce_bytes, data_bytes, initial_counter)` SHALL XOR into `data_bytes`, in place, RFC 8439 section 2.4's keystream under the object's key and `nonce_bytes`, its first block the block of counter `initial_counter`, and return `result<void>`; encryption and decryption MUST be this one call. Its guards MUST run in this order and leave `data_bytes` untouched: `invalid_state` for a moved-from object, `invalid_nonce_size` for a nonce of another size than 12. Empty data MUST succeed. The nonce MAY lie inside `data_bytes`. A backend's failure MUST zero `data_bytes` and return the backend's error. The object MUST be move-only, a move leaving the source empty and wiped, and its destructor MUST wipe the key. `basic_chacha20` of a type that is no stream family MUST stop the build with one message naming `families::chacha20`.

#### Scenario: RFC 8439 section 2.4.2
- **WHEN** a `chacha20<B>` made from section 2.4.2's key applies its keystream to the section's plaintext with its nonce and initial counter 1, on libsodium, BearSSL and OpenSSL
- **THEN** each gives the section's ciphertext, and a second call with the same arguments gives the plaintext back

#### Scenario: The block function's vectors
- **WHEN** 64 zero bytes are given to `apply_keystream` with each key, nonce and counter of RFC 8439 Appendix A.1
- **THEN** the bytes are each vector's keystream block

#### Scenario: The nonce inside the data
- **WHEN** the nonce given to `apply_keystream` is a span over the first 12 bytes of the data
- **THEN** the result is the keystream under the nonce's original bytes, on every backend

#### Scenario: A moved-from object
- **WHEN** a `chacha20<B>` is moved from and its `apply_keystream` is called
- **THEN** it returns `invalid_state` and the data is unchanged

### Requirement: ChaCha20: the block counter and its overflow
`crypto::error` SHALL gain the value `counter_overflow` (22), with its message, in the category `webcpp.crypto`. `apply_keystream` MUST return `counter_overflow`, after `invalid_state` and `invalid_nonce_size` and before any backend runs, leaving `data_bytes` untouched, exactly when the number of blocks of the algorithm's `block_size` the data needs (its size divided by `block_size`, rounded up) is greater than 2^w minus `initial_counter`, w the width in bits of the algorithm's `counter_type`; for ChaCha20, 64-byte blocks and 2^32. `<webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp>` SHALL hold this computation once, as `detail::counter_overflows<BlockSize>(data_size, initial_counter)`, a `constexpr` function every stream cipher's `apply_keystream` calls; it MUST accept every size at or under that bound on every backend, and MUST NOT return `message_too_long`. No backend MUST be given a call whose counter would pass 2^32 - 1, so that none wraps the counter, carries it into the nonce or aborts the program.

#### Scenario: The counter's last block
- **WHEN** 64 bytes are given with initial counter 2^32 - 1, and 128 bytes with initial counter 2^32 - 2, on libsodium, BearSSL and OpenSSL
- **THEN** each call succeeds and the three backends give the same bytes

#### Scenario: One byte past the counter
- **WHEN** 65 bytes are given with initial counter 2^32 - 1
- **THEN** the call returns `counter_overflow`, the data is unchanged, and the program does not abort on libsodium

#### Scenario: A stream continued by the counter
- **WHEN** 128 bytes are processed in one call from counter 7, and the same bytes in two calls of 64 bytes from counters 7 and 8
- **THEN** both give the same bytes

### Requirement: ChaCha20: the stream cipher concept in unauthenticated_encryption and the four forms
`<webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp>` SHALL declare, in the namespace `webcpp::crypto::unauthenticated_encryption` (which `<webcpp/crypto/config.hpp>` declares and which holds no algorithm), the concept `unauthenticated_encryption::stream_cipher`: `key_size`, `nonce_size` and `block_size` convertible to `std::size_t`, `block_size` above 0, a type `counter_type` that is a standard unsigned integer type of at most 64 bits, `from_key(key_bytes)` giving `result<Cipher>`, and `apply_keystream(nonce_bytes, data_bytes, initial_counter)` giving `result<void>`; and its free form `unauthenticated_encryption::apply_keystream(cipher, nonce_bytes, data_bytes, initial_counter)`, which calls the member. The concept and its free forms MUST read the algorithm's own `nonce_size`, `block_size` and `counter_type` and MUST NOT assume ChaCha20's 12-byte nonce, 64-byte block or 32-bit counter; the free forms MUST name no backend, so that a stream cipher of another shape satisfies the concept and works through them unchanged. `ciphers::chacha20<B>` MUST satisfy `stream_cipher` and MUST NOT satisfy `secret_key_encryption::aead::cipher` or `secret_key_encryption::authenticated_box`; no AEAD, box or block cipher of crypto MUST satisfy `stream_cipher`. `crypto::from_key<ciphers::chacha20<B>>(key_bytes)` SHALL make one. `<webcpp/crypto/async.hpp>` SHALL define `basic_chacha20::async_from_key(executor, key_bytes, token)`, completing with `void(boost::system::error_code, basic_chacha20)`, `basic_chacha20::async_apply_keystream(executor, nonce_bytes, data_bytes, initial_counter, token)` and the free `unauthenticated_encryption::async_apply_keystream(executor, cipher, nonce_bytes, data_bytes, initial_counter, token)`, completing with `void(boost::system::error_code)`; `crypto::async_from_key<Cipher>` MUST take a `stream_cipher`. On a synchronous backend each asynchronous form MUST run its synchronous call when the operation is initiated and complete through a post to `executor`, with the synchronous call's errors. On a backend whose `detail::asynchronous_backend_v` is true, every form of `basic_chacha20`, synchronous or asynchronous, member or free, MUST stop the build with one message saying that WebCrypto has no ChaCha20 and naming a native backend.

#### Scenario: The four forms agree
- **WHEN** the same key, nonce, counter and data are given to the member, the free form, and both asynchronous forms run to completion
- **THEN** the four give the same bytes and the same errors

#### Scenario: A stream cipher of another shape
- **WHEN** a test-only stand-in stream cipher with an 8-byte nonce, a 16-byte block and a `std::uint8_t` counter is checked against `stream_cipher` at compile time, and given to the free forms with 16 and 17 bytes at counter 255 and with a 12-byte nonce
- **THEN** it satisfies the concept, the free forms give the member's bytes for 16 bytes, return `counter_overflow` for 17 bytes and `invalid_nonce_size` for the 12-byte nonce with the data unchanged, and `detail::counter_overflows` gives the same bounds in `static_assert`s

#### Scenario: Not an AEAD
- **WHEN** a program checks `secret_key_encryption::aead::cipher<ciphers::chacha20<>>` and `unauthenticated_encryption::stream_cipher<ciphers::chacha20_poly1305<>>`
- **THEN** both are false

#### Scenario: The browser's backend
- **WHEN** a program calls `apply_keystream` of a `basic_chacha20` on a backend whose `asynchronous_backend_v` is true
- **THEN** compilation stops with the message that WebCrypto has no ChaCha20, and that error alone

### Requirement: ChaCha20: the backends, the default and the refusals
`families::chacha20` SHALL be implemented on libsodium (`crypto_stream_chacha20_ietf_xor_ic`) and BearSSL (`br_chacha20_ct_run` or its SSE2 code) on native, wasip2, wasip3 and Emscripten, and on OpenSSL (`EVP_CIPHER` "ChaCha20") on native, wasip2 and wasip3. Its default backend SHALL be libsodium on every target, with the alias `/webcpp/crypto//chacha20-default` linking it. The capability table SHALL list the family, and `supports_v<families::chacha20, B>`, `default_backend_t` and the refusals SHALL be generated from it. A program that names ctaes or secp256k1 in the type, names a backend whose header it does not include, uses the default without linking it, or names a type that is no backend, MUST stop where it calls `from_key`, with a message naming the backends and targets that have ChaCha20 and the header or Jamfile line it needs.

#### Scenario: The backends agree
- **WHEN** libsodium, BearSSL and OpenSSL apply the keystream with the same random keys, nonces and counters to data of 0 to 1024 bytes, block edges and 64 KiB
- **THEN** the three give the same bytes

#### Scenario: ChaCha20 on ctaes
- **WHEN** a program makes a `ciphers::chacha20<backends::ctaes>`
- **THEN** compilation stops with a message that ctaes has no ChaCha20 and the backends that have it

#### Scenario: The default not linked
- **WHEN** a program uses `ciphers::chacha20<>` without `/webcpp/crypto//chacha20-default` or libsodium in its Jamfile
- **THEN** compilation stops with a message naming the alias to add

### Requirement: ChaCha20: the timing guard, constant time and no heap
Every function of `basic_chacha20`, the free `unauthenticated_encryption::apply_keystream` and `unauthenticated_encryption::async_apply_keystream`, and every asynchronous member MUST hold `secure::timing_guard` as its first statement, and each backend's timing coverage test MUST check that each entered its guard. `apply_keystream` MUST allocate nothing on any backend; `from_key` MUST allocate nothing on libsodium and BearSSL. The constant-time lane MUST run the keystream with its key and data marked secret on BearSSL and libsodium under memcheck and MemorySanitizer, and on OpenSSL under memcheck, and dudect MUST measure BearSSL's keystream natively and on wasip2.

#### Scenario: Every call enters its guard
- **WHEN** the timing coverage test of a backend calls `from_key`, `apply_keystream`, the free forms and the asynchronous forms of `chacha20<B>`
- **THEN** each call is counted as having entered its own guard

#### Scenario: No allocation
- **WHEN** `apply_keystream` runs on each backend under the allocation tests' counting allocator
- **THEN** no allocation is counted

### Requirement: ChaCha20: NIP-44's end-to-end vectors
The tests SHALL run NIP-44 version 2's vectors (paulmillr/nip44's `nip44.vectors.json`, a pinned test-data submodule of the superproject whose SHA-256 is the one NIP-44's text states) through a NIP-44 composed in the tests alone from crypto's ChaCha20 (counter 0) and secp256k1 agreement, webcpp::hash's HKDF and HMAC-SHA256, and webcpp::codecs' base64, on each of the three backends: every entry of `valid.get_conversation_key`, `valid.get_message_keys`, `valid.encrypt_decrypt` and `valid.encrypt_decrypt_long_msg`. No header of crypto MUST hold NIP-44.

#### Scenario: A NIP-44 payload
- **WHEN** each `valid.encrypt_decrypt` entry's conversation key, nonce and plaintext are encrypted, and its payload decrypted, by the tests' composition on each backend
- **THEN** the encryption gives the entry's payload and the decryption its plaintext

#### Scenario: A long message
- **WHEN** each `valid.encrypt_decrypt_long_msg` entry's pattern, repeated, is encrypted with its conversation key and nonce
- **THEN** the SHA-256 of the plaintext and of the payload are the entry's

### Requirement: Poly1305: RFC 8439's one-time authenticator
`<webcpp/crypto/authenticators/poly1305.hpp>` SHALL declare `authenticators::poly1305<Backend>`, whose default `Backend` is `default_backend_t<families::poly1305>`, with `key_size` 32, `tag_size` 16 and `result_type` `boost::hash2::digest<16>`, and no constructor. Its static `authenticate(key_bytes, message_bytes)` SHALL return `result<result_type>`, RFC 8439 section 2.5's tag of `message_bytes` under the one-time key `key_bytes` (r || s), for every message length, the empty message included. Its static `verify(key_bytes, message_bytes, tag_bytes)` SHALL return `result<void>`: success when `tag_bytes` is the tag `authenticate` gives, `authentication_failed` otherwise, the comparison made by `secure::constant_time_equal` and the computed tag wiped before it returns. Their guards MUST run in this order and read no byte: `invalid_key_size` for a key of another size than 32, then, in `verify`, `invalid_tag_size` for a tag of another size than 16. A backend's failure MUST return the backend's error, never `authentication_failed`, and leave `authenticate`'s tag zeroed. No new value of `crypto::error` SHALL be added for Poly1305. Nothing SHALL be written into the caller's spans, and no backend SHALL be given a null pointer.

#### Scenario: RFC 8439 section 2.5.2
- **WHEN** `poly1305<B>::authenticate` is given the section's key and its message "Cryptographic Forum Research Group", on libsodium and OpenSSL
- **THEN** each gives the section's tag, and `verify` with that tag succeeds

#### Scenario: Appendix A.3
- **WHEN** each of RFC 8439 Appendix A.3's eleven vectors is given to `authenticate` and `verify`
- **THEN** `authenticate` gives each vector's tag and `verify` accepts it, on every backend

#### Scenario: A forged tag
- **WHEN** `verify` is given a tag with one bit flipped, or a message with one bit flipped
- **THEN** it returns `authentication_failed`

#### Scenario: The guards' order
- **WHEN** `verify` is given a key of 31 bytes and a tag of 15 bytes
- **THEN** it returns `invalid_key_size`; with a key of 32 bytes it returns `invalid_tag_size`

### Requirement: Poly1305: the single_use_key_authentication namespace, its concept and the four forms
`<webcpp/crypto/single_use_key_authentication/authenticator.hpp>` SHALL declare, in the namespace `webcpp::crypto::single_use_key_authentication` (which `<webcpp/crypto/config.hpp>` declares and which holds no algorithm), the concept `single_use_key_authenticator`: `key_size` and `tag_size` convertible to `std::size_t`, a type `result_type`, a static `authenticate(key_bytes, message_bytes)` giving `result<result_type>` and a static `verify(key_bytes, message_bytes, tag_bytes)` giving `result<void>`; and the free forms `authenticate<Authenticator>(key_bytes, message_bytes)` and `verify<Authenticator>(key_bytes, message_bytes, tag_bytes)`, which call the static members. `authenticators::poly1305<B>` MUST satisfy it and MUST NOT satisfy `unauthenticated_encryption::stream_cipher` or `secret_key_encryption::aead::cipher`; no AEAD, box, stream cipher or webcpp::hash MAC MUST satisfy it. The free forms given a type that does not satisfy it MUST stop the build with one message naming `authenticators::poly1305` and `webcpp::hash::mac` for a reusable key. There MUST be no `from_key`, and `crypto::from_key<authenticators::poly1305<>>` MUST stop the build. `<webcpp/crypto/async.hpp>` SHALL define the static members `async_authenticate(executor, key_bytes, message_bytes, token)`, completing with `void(boost::system::error_code, result_type)`, and `async_verify(executor, key_bytes, message_bytes, tag_bytes, token)`, completing with `void(boost::system::error_code)`, and the free `single_use_key_authentication::async_authenticate<Authenticator>` and `async_verify<Authenticator>` with the same arguments, which call them. On a synchronous backend each asynchronous form MUST run its synchronous call when the operation is initiated and complete through a post to `executor`, with the synchronous call's errors. On a backend whose `detail::asynchronous_backend_v` is true, every form of `poly1305`, synchronous or asynchronous, static member or free, MUST stop the build with one message saying that WebCrypto has no Poly1305 and naming a native backend.

#### Scenario: The four forms agree
- **WHEN** the same key, message and tag are given to the static members, the free forms, and the asynchronous forms run to completion
- **THEN** they give the same tag and the same errors, `authentication_failed` included

#### Scenario: Not a cipher
- **WHEN** a program checks `single_use_key_authenticator<ciphers::chacha20_poly1305<>>`, `single_use_key_authenticator<ciphers::chacha20<>>` and `unauthenticated_encryption::stream_cipher<authenticators::poly1305<>>`
- **THEN** all three are false

#### Scenario: The browser's backend
- **WHEN** a program calls `authenticate` or `async_verify` of `poly1305` on a backend whose `asynchronous_backend_v` is true
- **THEN** compilation stops with the message that WebCrypto has no Poly1305, and that error alone

### Requirement: Poly1305: the backends, the default and the refusals
`families::poly1305` SHALL be implemented on libsodium (`crypto_onetimeauth_poly1305`) on native, wasip2, wasip3 and Emscripten, and on OpenSSL (the `EVP_MAC` "POLY1305") on native, wasip2 and wasip3. Its default backend SHALL be libsodium on every target, with the alias `/webcpp/crypto//poly1305-default` linking it. The capability table SHALL list the family, and `supports_v<families::poly1305, B>`, `default_backend_t` and the refusals SHALL be generated from it. A program that names BearSSL, ctaes or secp256k1 in the type, names a backend whose header it does not include, uses the default without linking it, or names a type that is no backend, MUST stop where it calls `authenticate` or `verify`, with a message naming the backends and targets that have Poly1305 and the header or Jamfile line it needs.

#### Scenario: The backends agree
- **WHEN** libsodium and OpenSSL authenticate the same random messages of 0 to 1024 bytes, 15, 16, 17 bytes and 64 KiB under the same random keys
- **THEN** the two give the same tag, equal to the tests' reference written from RFC 8439 section 2.5

#### Scenario: Poly1305 on BearSSL
- **WHEN** a program calls `authenticators::poly1305<backends::bearssl>::authenticate`
- **THEN** compilation stops with a message that BearSSL has no Poly1305 and naming libsodium and OpenSSL

### Requirement: Poly1305: the timing guard, constant time and no heap
Every static member of `poly1305` and every free form of `single_use_key_authentication` MUST hold `secure::timing_guard` as its first statement, and the timing coverage tests of libsodium and OpenSSL MUST check that each entered its guard. `authenticate` and `verify` MUST allocate nothing on libsodium and nothing through `operator new` on OpenSSL, whose MAC context is allocated and freed in the call through OpenSSL's memory functions. The constant-time lane MUST run `authenticate` and `verify` with the key, the message and the tag marked secret on libsodium under memcheck and MemorySanitizer and on OpenSSL under memcheck, and dudect MUST measure libsodium's `authenticate` and crypto's `verify` comparison natively and on wasip2.

#### Scenario: Every call enters its guard
- **WHEN** the timing coverage test of a backend calls the static members, the free forms and the asynchronous forms of `poly1305<B>`, `verify` with a matching and a mismatching tag
- **THEN** each call is counted as having entered its own guard

#### Scenario: No allocation
- **WHEN** `authenticate` and `verify` run on libsodium under the allocation tests' counting allocator
- **THEN** no allocation is counted

### Requirement: Poly1305: RFC 8439's AEAD composed from the raw pieces, as a test
The tests SHALL build RFC 8439 section 2.8's AEAD from `ciphers::chacha20<S>` and `authenticators::poly1305<P>` alone: the one-time key the first 32 bytes of the keystream at counter 0, the ciphertext the plaintext's keystream from counter 1, the tag Poly1305 over the aad, its padding to 16 bytes, the ciphertext, its padding, and the two lengths as 64-bit little-endian values; and SHALL assert that the ciphertext and the tag equal, byte for byte, `ciphers::chacha20_poly1305<A>`'s seal of the same key, nonce, aad and plaintext, for every combination of `S` in libsodium, BearSSL and OpenSSL, `P` in libsodium and OpenSSL and `A` in libsodium, BearSSL and OpenSSL (18 combinations, the 4 without OpenSSL on Emscripten), in one type-parameterised test whose failure names its combination. `ciphers::chacha20_poly1305` MUST keep calling each backend's combined function; no header of crypto MUST hold the composition.

#### Scenario: Section 2.8.2
- **WHEN** each of the 18 combinations composes, and `chacha20_poly1305<A>` seals, section 2.8.2's plaintext with its key, nonce and aad
- **THEN** both give the section's ciphertext and tag

#### Scenario: Every length pair
- **WHEN** random keys and nonces are used with messages of 0, 1, 15, 16, 17, 63, 64, 65, 255 and 1024 bytes and aad of 0, 1, 12, 16 and 17 bytes
- **THEN** for every pair and every combination the composed ciphertext and tag equal the AEAD's

#### Scenario: A failure names its combination
- **WHEN** one combination's composed tag differs from its AEAD's
- **THEN** the test's message names the raw ChaCha20's, Poly1305's and the AEAD's backends, the case and the lengths
