# Tasks

Implemented after crypto/uniform-types and webcpp::hash's `hkdf-pieces` merge; independent of
crypto/formats and crypto/backend-concepts (design R12). Each task writes its tests first; the library builds at the
end of every task. A plan with code goes in `reference/plan.md` when the proposal is accepted.

## 1. Test data and the error value

- [x] 1.1 The superproject's test-data submodule of the CFRG vectors (cfrg/draft-irtf-cfrg-hpke at 5f503c5) after its licence check, its `third_party/Jamfile` entry and define, wasmtime's directory, CODING-GUIDELINES.md's third-party row (design B3)
- [x] 1.2 `error::message_limit_reached = 21`, its message, `error_test`, the guide's error table (D9)

## 2. The labeled key derivation

- [x] 2.1 `hpke/key_derivation.hpp`: `hkdf_sha256`, `hkdf_sha512`, the concept `key_derivation_function`, `detail::hpke_labeled_extract` and `hpke_labeled_expand` over webcpp::hash's `hkdf_extract` and `hkdf_expand` taking pieces, the extracted key wiped; tests against the single-buffer `hash::hkdf_extract` and `hkdf_expand` on concatenated inputs, short and long, and a counting `operator new` test (D4, R1, B5)

## 3. The key encapsulations

- [x] 3.1 `hpke/key_encapsulation.hpp`: the two tags, their `encapsulated_key` types, the concept `key_encapsulation_mechanism`, the DHKEM's encapsulation and decapsulation and their authenticated forms in `detail`, validation as the typed keys give it (D3, R5)
- [x] 3.2 `derive_from_seed` for X25519 and P-256, the seed's minimum, the candidate loop and its declassified verdict; the CFRG `ikm`/`sk`/`pk` triples of both curves, unclamped and clamped (D3, R6, R7)

## 4. The key schedule, the contexts and the suite

- [x] 4.1 `hpke/context.hpp`: the four cipher tags, `suite_cipher` and `sealing_cipher`, the key schedule in `detail` (export-only skipping key and nonce), `sender_context` and `recipient_context` (move-only, wiped, the internal 64-bit sequence, `seal`, `open`, both `export_secret` forms, `encapsulated_key()`), `detail::hpke_access` (D5, D6, R3, R4, R9, B11)
- [x] 4.2 `hpke.hpp`: `suite` with `default_backends`, `pre_shared_key`, the eight `begin_*` overloads, the eight single-shot `seal` and `open` overloads, the catch-alls with their message, the free forms in `hpke`; the convenience header (D7, R2, B1, B2)
- [x] 4.3 The CFRG vector test: the 64 entries of the supported suites, every mode, every encryption in order, every export, the export-only entries; on every target (D11)
- [x] 4.4 The round trips and refusals of the four modes for every suite, single-shot and multi-shot; the sequence's exhaustion through the seam; the long inputs (4 KiB, 64 KiB, 1 MiB) with no allocation; Marmot's recovery-key vector (D11, B4, B10)

## 5. The asynchronous forms

- [x] 5.1 `async_begin_sending`, `async_begin_receiving`, the single-shot and the contexts' `async_seal` and `async_open`, `async_derive_from_seed`, member and free, in `async.hpp`; posted on native backends; the browser stand-in's refusal (D8, R8)

## 6. Cross-checks, diagnostics and lanes

- [x] 6.1 The OpenSSL cross-check, both directions, every supported suite and mode within OpenSSL's limits, deterministic ephemeral seeds compared, `OSSL_HPKE_keygen` against `derive_from_seed` (D11)
- [x] 6.2 The message tests of D11's list, with their `crypto.json` `fixes` entries
- [x] 6.3 The timing coverage tests and the constant-time lane's HPKE paths; the MSVC cases (D10, B6)

## 7. The page, the generated files and the delivery

- [x] 7.1 The guide's HPKE section with D12's name table, MLS's and Marmot's uses and the example `example/hpke_base.cpp`; `crypto.json` and its generated files rerun; the changelog line (B9)
- [x] 7.2 Full local verification on every lane (native, Emscripten, wasip2, wasip3, MSVC, gcc, the constant-time lane, the Linux lint), pull requests, merge, one CI at the end. Done 2026-12-04: every lane verified locally on the combined tree, crypto#27 (`36d1279`), hash#20 (`d7ea49c`), webcpp#66 and webcpp#65 merged (`cb0bf50`) after one CI; main's CI green (run 47372798914).
