# Tasks

Implemented after crypto's `formats`, codecs' Q1 and crypto's `hpke` merge, and before crypto's
`backend-concepts` (design, "The queue"). Each task writes its tests first; the library builds at
the end of every task. The plan is `reference/plan.md`.

## 1. Test data and the error value

- [ ] 1.1 The superproject's test-data submodule `third_party/libs/nip44` (paulmillr/nip44, pinned) after its licence check and the vectors' SHA-256 against NIP-44's text, its `third_party/Jamfile` entry and define `WEBCPP_TEST_NIP44`, wasmtime's directory, CODING-GUIDELINES.md's third-party row (design D9, R13)
- [ ] 1.2 `error::counter_overflow = 22`, its message, `error_test`, the guide's error table (D7, R12)

## 2. The type, its contract and its backends

- [ ] 2.1 `ciphers/stream_cipher.hpp` (`families::chacha20`, `basic_chacha20`), `unauthenticated_encryption/stream_cipher.hpp` (the concept `unauthenticated_encryption::stream_cipher`, the free `unauthenticated_encryption::apply_keystream`) and the namespace declared in `config.hpp` and listed in `crypto.json`'s namespaces (owner decision 5), `ciphers/chacha20.hpp`, `stream_state` and `stream_engine` in `detail/engines.hpp`, libsodium's engine; `crypto.json`'s family, default and operation, the generator; RFC 8439's vectors, the guards, the counter's boundary, the concepts; the message tests of the refusals with their MSVC twins; the timing coverage and the allocation test on libsodium; the superproject's `chacha20_default` fixture (D1 to D5, R1 to R9, R15, R17, R19)
- [ ] 2.2 BearSSL's and OpenSSL's engines, their vector tests (BearSSL's portable twin), the agreement of the three backends with its Emscripten and portable twins, their timing coverage and allocation tests (D4, D9, R18)

## 3. The asynchronous forms

- [ ] 3.1 `async_from_key` and `async_apply_keystream` in `async.hpp`, the free `unauthenticated_encryption::async_apply_keystream`, `crypto::async_from_key` taking a stream cipher, `detail::refuse_stream_cipher_on_asynchronous_backend`; their tests, the stand-in backend's message tests with MSVC twins, the timing coverage (D6, R10, R11)

## 4. NIP-44's end-to-end vectors

- [ ] 4.1 `test/support/nip44.hpp` (test only) and `chacha20_nip44_test` on the three backends, the four valid sections (D9, R13)

## 5. Constant time

- [ ] 5.1 The constant-time lane's paths (BearSSL and libsodium under memcheck and MemorySanitizer, OpenSSL under memcheck), dudect's `chacha20_keystream` case natively and on wasip2, `crypto.json`'s lane cells (D8)

## 6. The page, the measurements' programs and the delivery

- [ ] 6.1 The guide (the page `unauthenticated_encryption.adoc`, `chacha.adoc`'s section, `secret_key_encryption.adoc`'s table of namespaces by purpose, `ciphers.adoc`, `errors.adoc`, `async.adoc`, `p2p.adoc`), the example `chacha20_keystream` and its `.expected`, the rule and the use case of `crypto.json`, the sizes programs and the bench cells, the generated files, the changelog's source entry (D10, R16)
- [ ] 6.2 The superproject: the gitlink, the guidelines' crypto lines, the sizes lane at release if a cited size changed
- [ ] 6.3 Every lane on the final head (native clang and gcc, wasip2, wasip3, Emscripten, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's DIT and timing tests, the constant-time lane, Mac dudect, the doc build, the macOS and Linux lints), pull requests in order (crypto, superproject, proposals), merges, one CI at the end
- [ ] 6.4 backend-concepts told of the new engine (its catalogue's `stream_cipher` capability), part B of the refusal it lists
