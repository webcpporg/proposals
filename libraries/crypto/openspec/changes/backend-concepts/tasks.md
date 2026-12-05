# Tasks

Implemented after crypto/formats merges. Each task writes its tests first; the library builds at
the end of every task. A plan with code goes in `reference/plan.md` when the proposal is accepted.

## 1. The concepts

- [x] 1.1 `detail/backend/*.hpp`: the shared requirements and the symmetric, box and kx concepts, each with its documented contract; message tests for a missing operation (design D1, D2, D4)
- [x] 1.2 The key concepts of Ed25519, X25519 and P-256 split by import, generate, public, use and export; P-256's point and DER, and its signing in a digest and a message form; entropy; the asynchronous operations (D3, D4, D6). No base64 concept: base64 left crypto for webcpp::codecs (ruling)

## 2. The engines checked

- [x] 2.1 Every backend header asserts its engines' concepts; the formats engines dissolve into key and encoding capabilities (D5, R4)
- [x] 2.2 secp256k1's calls behind `secp256k1_engine<Capability, backends::secp256k1>`, split into its capabilities, each concept asserted; its no-allocation and constant-time tests unchanged (D8, R2)
- [x] 2.3 The test-only opaque backend for P-256 and X25519, synchronous and asynchronous, outside the table; the `async_*` concepts tested on it; `generate()` through a backend's own generation (D3, R3, R6, R9)

## 3. The table and the public API

- [x] 3.1 `crypto.json`'s family rows list their capabilities, one cell per capability; `generate.py` writes `supports_capability_v`, `detail::shipped_backends` and the specialization marker's check; `capabilities_test` checks the cells against the concepts both ways on every target and lane; `supports_v` header-free, meaning the use operations; a test that BearSSL's refusing `block_engine` carries no specialization marker (ruling 1.1-M10); P-256's cells name the form the engine has (`p256_ecdsa_signing`/`p256_ecdsa_verifying`, the digest form, or `p256_ecdsa_message_signing`/`p256_ecdsa_message_verifying`, the message form), `supports_v` for signing and verifying a message is the OR of the two forms, and for a prehashed digest needs the digest form itself (ruling 1.2-I2); D3's and D6's amendment traits `crypto::exports_secret_keys_v`, `crypto::imports_secret_keys_v` and `detail::exports_secret_keys_v<Backend>` generated and checked both ways against the `*_export` and `*_import` concepts, `ed25519_to_x25519`'s `x25519_secret` counted as an export (ruling 1.2-M1) (D3, D5, D6, D7, R1, R7, R8)
- [ ] 3.2 Every public member asserts the capability it uses, after the primaries' generated refusals; message tests for each area (D9), including D5's diagnostic naming the concept and the operation an engine lacks (owned here by ruling 1.1-M7: task 1.1 proved the requirements with stand-ins, not messages); the export and import traits' refusals (D3's and D6's amendments) speak before D9's capability assertions, and a message test shows that order (ruling 1.2-M2); P-256's sign and verify of a prehashed input assert the digest form, so that a message-only backend refuses it by name (ruling 1.2-I2); secp256k1, whose `secp256k1_engine` has no primary template, shows the same order: a backend other than `backends::secp256k1` is refused by the curve's `secp256k1_refuses_others` before any engine is named, by a message test (review 2.2 M5); the test-only opaque backend's public-type refusals are named refusals with message tests (review 2.3 I2): `from_secret`, `secret()`, `pkcs8` and `raw` on `basic_keypair<opaque>`, and `async_from_secret` on the asynchronous opaque backend, each reusing `test/backends/opaque.hpp`

## 4. The page and the delivery

- [ ] 4.1 The guide's chapter on backends: the catalogue, the contract, the opaque key as a program sees it, no public backend API (D10); `crypto.json`'s generated files; the changelog line; the chapter names `supports_capability_v`, `exports_secret_keys_v` and `imports_secret_keys_v`, what a partial cell means (`supports_v` counts the use operations alone), and P-256's digest and message forms, and `doc/backends.adoc` and `doc/choosing_backend.adoc` stop saying `supports_v` "has the algorithm" (review 3.1 M6)
- [ ] 4.2 Full local verification on every lane, pull requests, merge, one CI at the end
