# Tasks

Implemented after crypto/backend-concepts merges (hpke and primitives before it), and before the
owner's review pause and webcpp::trystero's phase 2. Each task writes its tests first; the library
builds at the end of every task. The plan is `reference/plan.md`; the owner answered every open question on 2026-11-30
(design, owner decisions 6 to 10).

## 1. The suspension and the backend's skeleton

- [x] 1.1 The suspension detector (`src/browser/suspension.js`, `detail/browser/suspension.hpp`), the wait (`webcpp_crypto_wait`), `error::cannot_suspend` and `error::key_on_another_thread`; the static initializer's message test and the entries' tests under JSPI and Asyncify, exceptions on and off (design D4, D5, D8, R4 to R7)
- [x] 1.2 `backends::browser`: the tag, the header and its refusal off Emscripten, `/webcpp/crypto//browser`, `src/browser/webcrypto.js` (the key table, the envelopes, the thread binding), `detail::browser::wait` and `async_settle`, the executor's check, `asynchronous_backend_v`, `crypto.json`'s backend row; the trait `detail::exports_secret_keys_v` generated from the table, false for the browser, and its one refusal in `secret()`, the private encodes and Ed25519's conversion to X25519 (D1, D3, D6, D9, D16, R1 to R3, R15, owner decision 6)

## 2. The algorithms

- [x] 2.1 AES-GCM on the browser: `from_key`, `seal`, `open`, the four forms, AES-192 at run time, the incremental open refused (D2, D8, R14)
- [x] 2.2 Ed25519 on the browser: `generate`, `from_secret` (the public key natively), `public_key()`, `sign`, `verify` with `canonical` checked first; the formats (D2, D6, D7, D10)
- [x] 2.3 X25519 on the browser: `generate`, `from_secret`, `agree` (`weak_public_key`); the formats (D2, D6, D8, D10)
- [x] 2.4 P-256 on the browser: two keys per key pair, `generate` through `random_device` and the import, `sign` low S, `verify` under both policies, `agree`, the public key imported lazily; the formats (D2, D6, D7, D10, R8, R9)
- [x] 2.5 The capability table's browser cells, both checks of backend-concepts and the trait's check against the `*_export` concepts, the run-time cells in node, the refusals reworded for both forms (D14, R11)

## 3. Errors, lifetime, HPKE

- [x] 3.1 The error mapping, cancellation, key lifetime and thread binding, the detector's table rerun on every Emscripten lane (D5, D6, D8, D9)
- [x] 3.2 HPKE on the browser: the synchronous chain, the composed asynchronous operation, `hpke::backends<backends::browser, N>`, ChaCha20-Poly1305's refusal, the CFRG vectors; hpke's R8 lifted (D11)

## 4. Cobalt, mixing, lanes

- [x] 4.1 Cobalt: `example/async_cobalt.cpp` and `test/async_cobalt_test.cpp` on native, Emscripten (JSPI, Asyncify), wasip2 and wasip3, exceptions on and off (D13, R12)
- [x] 4.2 `example/browser_and_native.cpp` and the refusals of what WebCrypto lacks (D12)
- [x] 4.3 The own lanes `asyncify` and `browser` (headless Chrome, the oracle against the native backends, the foundation's task 4.4), the Asyncify stack test, the sizes of the two examples in release (D15, R13)

## 5. The guide, the superproject and the delivery

- [x] 5.1 The guide: the browser chapter (the backend, the suspension and its entries, the keys, mixing, the Cobalt paragraph, the undetected cases), the asynchronous chapter, the formats, errors and backends pages; `crypto.json`'s generated files; the changelog's source entry, which names the refusal while another call of the program is suspended (T97, T99)
- [ ] 5.2 The superproject: `CODING-GUIDELINES.md`'s crypto state, the crypto fixtures, the gitlink
- [ ] 5.3 Every lane on the final head, pull requests (crypto, superproject, proposals), merges, one CI at the end; the foundation's tasks 4.1 to 4.5 ticked
