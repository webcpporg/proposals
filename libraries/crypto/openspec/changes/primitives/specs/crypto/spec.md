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
`crypto::error` SHALL gain the value `counter_overflow` (22), with its message, in the category `webcpp.crypto`. `apply_keystream` MUST return `counter_overflow`, after `invalid_state` and `invalid_nonce_size` and before any backend runs, leaving `data_bytes` untouched, exactly when the number of 64-byte blocks the data needs (its size divided by 64, rounded up) is greater than 2^32 minus `initial_counter`; it MUST accept every size at or under that bound on every backend, and MUST NOT return `message_too_long`. No backend MUST be given a call whose counter would pass 2^32 - 1, so that none wraps the counter, carries it into the nonce or aborts the program.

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
`<webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp>` SHALL declare, in the namespace `webcpp::crypto::unauthenticated_encryption` (which `<webcpp/crypto/config.hpp>` declares and which holds no algorithm), the concept `unauthenticated_encryption::stream_cipher`: `key_size`, `nonce_size` and `block_size` convertible to `std::size_t`, a type `counter_type`, `from_key(key_bytes)` giving `result<Cipher>`, and `apply_keystream(nonce_bytes, data_bytes, initial_counter)` giving `result<void>`; and its free form `unauthenticated_encryption::apply_keystream(cipher, nonce_bytes, data_bytes, initial_counter)`, which calls the member. `ciphers::chacha20<B>` MUST satisfy `stream_cipher` and MUST NOT satisfy `secret_key_encryption::aead::cipher` or `secret_key_encryption::authenticated_box`; no AEAD, box or block cipher of crypto MUST satisfy `stream_cipher`. `crypto::from_key<ciphers::chacha20<B>>(key_bytes)` SHALL make one. `<webcpp/crypto/async.hpp>` SHALL define `basic_chacha20::async_from_key(executor, key_bytes, token)`, completing with `void(boost::system::error_code, basic_chacha20)`, `basic_chacha20::async_apply_keystream(executor, nonce_bytes, data_bytes, initial_counter, token)` and the free `unauthenticated_encryption::async_apply_keystream(executor, cipher, nonce_bytes, data_bytes, initial_counter, token)`, completing with `void(boost::system::error_code)`; `crypto::async_from_key<Cipher>` MUST take a `stream_cipher`. On a synchronous backend each asynchronous form MUST run its synchronous call when the operation is initiated and complete through a post to `executor`, with the synchronous call's errors. On a backend whose `detail::asynchronous_backend_v` is true, every form of `basic_chacha20`, synchronous or asynchronous, member or free, MUST stop the build with one message saying that WebCrypto has no ChaCha20 and naming a native backend.

#### Scenario: The four forms agree
- **WHEN** the same key, nonce, counter and data are given to the member, the free form, and both asynchronous forms run to completion
- **THEN** the four give the same bytes and the same errors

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
