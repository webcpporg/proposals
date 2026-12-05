# Tasks

Implemented after crypto's `formats`, codecs' Q1 and crypto's `hpke` merge, and before crypto's
`backend-concepts` (design, "The queue"). Each task writes its tests first; the library builds at
the end of every task. The plan is `reference/plan.md`.

## 1. Test data and the error value

- [x] 1.1 The superproject's test-data submodule `third_party/libs/nip44` (paulmillr/nip44, pinned) after its licence check and the vectors' SHA-256 against NIP-44's text, its `third_party/Jamfile` entry and define `WEBCPP_TEST_NIP44`, wasmtime's directory, CODING-GUIDELINES.md's third-party row (design D9, R13)
- [x] 1.2 `error::counter_overflow = 22`, its message, `error_test`, the guide's error table (D7, R12)

## 2. The type, its contract and its backends

- [x] 2.1 `ciphers/stream_cipher.hpp` (`families::chacha20`, `basic_chacha20`), `unauthenticated_encryption/stream_cipher.hpp` (the concept `unauthenticated_encryption::stream_cipher`, reading the algorithm's own `nonce_size`, `block_size` and `counter_type`, the free `unauthenticated_encryption::apply_keystream`, `detail::counter_overflows`; owner decision 7) and the namespace declared in `config.hpp` and listed in `crypto.json`'s namespaces (owner decision 5), `ciphers/chacha20.hpp`, `stream_state` and `stream_engine` in `detail/engines.hpp`, libsodium's engine; `crypto.json`'s family, default and operation, the generator; RFC 8439's vectors, the guards, the counter's boundary, the concepts; `stream_cipher_shape_test`, a test-only stand-in stream cipher of another nonce size, block size and counter type through the concept, the free form and the counter's refusal (owner decision 7); the message tests of the refusals with their MSVC twins; the timing coverage and the allocation test on libsodium; the superproject's `chacha20_default` fixture (D1 to D5, D9, R1 to R9, R15, R17, R19, R28)
- [x] 2.2 BearSSL's and OpenSSL's engines, their vector tests (BearSSL's portable twin), the agreement of the three backends with its Emscripten and portable twins, their timing coverage and allocation tests (D4, D9, R18)

## 3. The asynchronous forms

- [x] 3.1 `async_from_key` and `async_apply_keystream` in `async.hpp`, the free `unauthenticated_encryption::async_apply_keystream`, `crypto::async_from_key` taking a stream cipher, `detail::refuse_stream_cipher_on_asynchronous_backend` (in the members; the free forms name no backend, owner decision 7); their tests, `stream_cipher_shape_test`'s stand-in through the free asynchronous form, the stand-in backend's message tests with MSVC twins, the timing coverage (D6, R10, R11)

## 4. NIP-44's end-to-end vectors

- [x] 4.1 `test/support/nip44.hpp` (test only) and `chacha20_nip44_test` on the three backends, the four valid sections (D9, R13)

## 5. Constant time

- [x] 5.1 The constant-time lane's paths (BearSSL and libsodium under memcheck and MemorySanitizer, OpenSSL under memcheck), dudect's `chacha20_keystream` case natively and on wasip2, `crypto.json`'s lane cells (D8)

## 6. Poly1305, the single-use key authenticator (owner decision 6)

- [x] 6.1 `authenticators/poly1305.hpp` (`families::poly1305`, `authenticators::poly1305`, the primary `authenticator_engine`), `single_use_key_authentication/authenticator.hpp` (the concept `single_use_key_authenticator`, the free `authenticate` and `verify` and their catch-alls), the namespaces `authenticators` and `single_use_key_authentication` declared in `config.hpp` and listed in `crypto.json`'s namespaces, `authenticator_engine` in `detail/engines.hpp`, libsodium's engine; `crypto.json`'s family, default and operations, the generator; RFC 8439's section 2.5.2 and Appendix A.3 vectors, the guards, the forged tags, the concepts; the message tests of the refusals (BearSSL, ctaes, an unknown backend, the default not linked, the header not included, not an authenticator, `from_key`) with their MSVC twins; the timing coverage and the allocation test on libsodium; the superproject's `poly1305_default` fixture (D11 to D14, R20 to R25)
- [x] 6.2 OpenSSL's engine, its vector test, the agreement of the two backends with its Emscripten twin against the tests' reference, its timing coverage and allocation test; the composition matrix, RFC 8439 section 2.8's AEAD built from the raw ChaCha20 (libsodium, BearSSL, OpenSSL) and Poly1305 (libsodium, OpenSSL) and equal to `chacha20_poly1305`'s seal (libsodium, BearSSL, OpenSSL), 18 combinations in one type-parameterised test (owner decision 6) (D14, D16, D17, R26, R27)
- [x] 6.3 `async_authenticate` and `async_verify` in `async.hpp`, static members and free forms, `detail::refuse_single_use_key_authenticator_on_asynchronous_backend`; their tests, the stand-in backend's message tests with MSVC twins, the timing coverage (D15)
- [x] 6.4 The constant-time lane's paths (libsodium under memcheck and MemorySanitizer, OpenSSL under memcheck), dudect's `poly1305_authenticate` and `poly1305_verify` cases natively and on wasip2, `crypto.json`'s lane cells (D16)

## 7. The pages, the measurements' programs and the delivery

- [x] 7.1 The guide (the pages `unauthenticated_encryption.adoc` and `single_use_key_authentication.adoc`, `chacha.adoc`'s section, `secret_key_encryption.adoc`'s table of namespaces by purpose, `ciphers.adoc`, `errors.adoc`, `async.adoc`, `p2p.adoc`), the examples `chacha20_keystream` and `poly1305_one_time_tag` and their `.expected`, the rules and the use cases of `crypto.json`, the sizes programs and the bench cells of both algorithms, the generated files, the changelog's source entry (D10, D16, R16)
- [x] 7.2 The superproject: the gitlink, the guidelines' crypto lines, the sizes lane at release if a cited size changed
- [ ] 7.3 Every lane on the final head (native clang and gcc, wasip2, wasip3, Emscripten, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's DIT and timing tests, the constant-time lane, Mac dudect, the doc build, the macOS and Linux lints), pull requests in order (crypto, superproject, proposals), merges, one CI at the end
- [x] 7.4 backend-concepts told of the new engines (its catalogue's `stream_cipher` and `authenticator` capabilities), part B of the two refusals it lists
