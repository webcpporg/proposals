## ADDED Requirements

### Requirement: Backend capabilities: one concept per capability
`<webcpp/crypto/detail/backend/*.hpp>` SHALL declare, in namespace `webcpp::crypto::detail::backend` and including no backend, one concept per capability of the catalogue in `design.md` D4 (block cipher, GCM, whose incremental open is GCM's own `start`, `run` and `check` and no concept of its own, each AEAD family, stream cipher, authenticator, authenticated box, box, sealed box, kx, Ed25519 and X25519 and P-256 split into import, generate, public, use and export, Ed25519ph, P-256's point and DER, secp256k1 split as the other curves are, with its protocol capabilities, entropy, and the asynchronous operations: `async_import_secret` for a key pair made from its secret, `async_import_key` for a cipher made from its key, `async_generate`, `async_sign`, `async_verify`, `async_agree`, `async_seal` and `async_open`, and no `async_export`), each requiring static `noexcept` functions of the engine over its `state`, results of `boost::system::result<void>` or `result<T>` (or `bool` for a predicate on public data), outputs into fixed-size spans, and `move` and `reset` for a state that holds anything. Each concept's documentation MUST state its semantic contract: the public function holds the timing guard and the engine none, the engine allocates nothing through the C++ heap or the program's allocators, engine functions are safe on distinct states concurrently, `reset` wipes secrets and releases handles, the backend's canary is read before its first call. Each backend header MUST `static_assert` every concept its table cells promise, after each specialization.

#### Scenario: Every backend checked
- **WHEN** each backend's header is compiled on every target where its library builds
- **THEN** every engine it specializes satisfies the concepts its cells promise, and the build fails naming the concept and the operation otherwise

### Requirement: Backend capabilities: the opaque key
Key capabilities SHALL be split into import (a state from secret bytes), generate (a state whose secret the backend draws), public (the public key of a state), use (sign, verify, agree) and export (the secret bytes back), and no use capability MUST require the secret in memory. A backend that implements generate, public and the uses without import or export MUST be usable through the public key pair types, whose `from_secret(bytes)`, `secret()` and private formats then stop the build with a message naming the secret-key trait that refuses them (see "the secret-key traits"). A test-only opaque backend whose states are handles MUST implement P-256 and X25519 this way, in a synchronous and an asynchronous form, so that the asynchronous concepts are tested; it MUST stay outside the capability table and its checks. `generate()` MUST use a backend's own generation when it has one, and `random_device` with import only for a backend that can only import.

#### Scenario: A key that never leaves its backend
- **WHEN** a P-256 key pair on the test-only opaque backend is generated, signs a message and agrees with a peer
- **THEN** its signature verifies on BearSSL, its agreement equals the peer's, and a call of `secret()` or `from_secret(bytes)` on it does not compile, naming `crypto::exports_secret_keys_v` and `crypto::imports_secret_keys_v`

### Requirement: Backend capabilities: refusals name the missing capability
Each public member that calls an engine SHALL check, in a `static_assert`, the capability it uses, with one message that says "this backend" (a C++20 `static_assert` message is a literal and cannot name its template argument; the compiler's instantiation notes name the backend and the member), names the algorithm and names the missing capability by its tag of `crypto::capabilities`; an asynchronous engine's refusal names its asynchronous concept (`async_import_secret`, `async_sign`, ...), which has no tag. Where the engine is not specialized at all, the generated refusal of the primary engine MUST fire first with its existing message; where a secret-key trait refuses the call, the trait's message MUST speak before the capability's, and alone. A refusal MUST be said once per engine, whatever the call shape.

#### Scenario: Two diagnostics, in order
- **WHEN** a program calls `curves::ed25519::basic_keypair<backends::bearssl>::from_secret(seed)`, and then `secret()` on a key pair of the opaque test backend
- **THEN** the first stops with the generated message naming the backends that have Ed25519, and the second with the message naming `crypto::exports_secret_keys_v`, and no second message, from the `p256_export` capability's assertion

### Requirement: Backend capabilities: the secret-key traits
`<webcpp/crypto/supports.hpp>` SHALL declare `crypto::exports_secret_keys_v<Backend>`, whether a secret key's bytes may leave the backend, and `crypto::imports_secret_keys_v<Backend>`, whether they may enter it, generated from the table and needing no backend's header; both MUST be true for every backend crypto ships and false for a tag outside the table. They cover a key pair's secret: `from_secret`, `async_from_secret`, `secret()`, a key pair's private formats both ways and Ed25519's `to_x25519()`; a cipher's `from_key` MUST NOT consult them. Each call they cover MUST stop the build with the trait's message before any capability's, on a synchronous backend and on one that completes by itself, whatever the backend's engine has.

#### Scenario: A kept key's import, on an engine that could import
- **WHEN** a program calls `async_from_secret` of a P-256 key pair on a backend that completes by itself, whose `imports_secret_keys_v` is false and whose asynchronous engine has `async_import_secret`
- **THEN** the build stops with the import trait's message alone, naming `crypto::imports_secret_keys_v` and `async_generate`

### Requirement: Backend capabilities: the capability tags
`crypto::capabilities` SHALL hold one public tag per capability of the catalogue, named after the capability (`p256_export`, `p256_ecdsa_signing`, `p256_ecdsa_message_signing`, ...) or, for a family whose one capability is a concept other families share, after the family (`capabilities::chacha20_poly1305`, `capabilities::aes_block`), and `supports_capability_v<Capability, Backend>` MUST take them. Each tag's kind (import, generate, public, export, use or auxiliary) MUST decide whether `supports_v` counts it: the use capabilities alone.

#### Scenario: A tag a program asks
- **WHEN** a program evaluates `supports_capability_v<capabilities::p256_export, backends::bearssl>` with no backend's header included
- **THEN** it is `true`, and the guide's generated catalogue lists `p256_export` with BearSSL among its backends

### Requirement: Backend capabilities: P-256's digest and message forms
P-256's ECDSA SHALL have two forms of signing and of verifying: the digest form (`capabilities::p256_ecdsa_signing`, `p256_ecdsa_verifying`, a SHA-256 digest) and the message form (`p256_ecdsa_message_signing`, `p256_ecdsa_message_verifying`, the message hashed inside the backend). `sign` and `verify` of a message MUST give the message to the message form when the engine has it, and otherwise hash it with SHA-256 and use the digest form; the signature MUST be made low S either way, and the verification policy MUST be checked before the engine sees the signature. A digest given as `signing_schemes::prehashed` MUST need the digest form, and `can_sign` and `can_verify` MUST be false for it where the backend lacks that form, as `sign` and `verify` refuse it. `supports_v` MUST be true when either form is present.

#### Scenario: A backend with the message form alone
- **WHEN** a P-256 key pair on a backend whose engine has only the message form signs a message, and a program asks `can_sign` of a `prehashed<32>` marker and then signs one
- **THEN** the message reaches the engine whole and the signature comes back low S, `can_sign` is `false`, and the prehashed `sign` stops the build naming `crypto::capabilities::p256_ecdsa_signing`

### Requirement: Backend capabilities: private formats of a kept key
A key pair's private formats SHALL be refused, before any other reason, on a backend whose secret keys may not enter it or may not leave it: `formats::raw` with `refusal_reason::private_kept_raw`, and `formats::pkcs8` and `formats::pem(formats::pkcs8)` with `private_kept_pkcs8`, each message naming the two secret-key traits, both directions refused since encoding and decoding are one pair; on a backend that is also asynchronous, these reasons MUST speak before `private_on_asynchronous`.

#### Scenario: PKCS#8 of a kept key
- **WHEN** a program encodes a P-256 key pair of the test-only opaque backend as `formats::pkcs8`
- **THEN** the build stops with the `private_kept_pkcs8` message, naming `crypto::exports_secret_keys_v` and `crypto::imports_secret_keys_v`

### Requirement: Backend capabilities: secp256k1 behind engines, split into capabilities
The calls of `curves::secp256k1` and its modules into libsecp256k1 SHALL go through `detail::secp256k1_engine<Capability, backends::secp256k1>`, one specialization per capability (import, generate, public, export, ECDSA signing and verifying, Schnorr signing and verifying, recoverable, ECDH, tweaks, ElligatorSwift, MuSig2, silent payments), each checked against its concept, keeping the static context, the self test, the canary and no allocation; no single concept MUST cover the curve's whole interface.

#### Scenario: Nothing allocates
- **WHEN** the counting tests run secp256k1's verifications through the engine
- **THEN** the counts are zero, as before

### Requirement: Backend capabilities: internal only
The capability concepts, the engines and their states SHALL stay in `webcpp::crypto::detail`; no public backend namespace, header or interface MUST exist, and the guide MUST describe the shipped backends and the refusals a program sees for a key that never leaves its backend, not how to write a backend.

#### Scenario: Nothing public to implement
- **WHEN** the installed headers are listed
- **THEN** no header outside `detail/` declares a backend capability concept, and no `crypto::backend` namespace exists

### Requirement: Backend capabilities: partial support
`supports_v<Algorithm, Backend>` SHALL be true when the backend has the algorithm's use operations (sign and verify, agree, seal and open, or the algorithm's operation), whatever it has of import, generate and export, and `supports_capability_v<Capability, Backend>` SHALL answer each capability of the catalogue from the table's one cell per capability, needing no backend's header. The check of the table against the concepts MUST, in its reverse direction, count only real specializations of the shipped backends, marked as such, never a refusing primary engine.

#### Scenario: P-256 without export
- **WHEN** a backend's P-256 engines implement generate, public, signing, verifying and agreement but not export
- **THEN** `supports_v` of P-256 is true for it and `supports_capability_v<capabilities::p256_export, B>` is false

## MODIFIED Requirements

### Requirement: Capability table: one committed source
The library SHALL hold its capability table in version 0.1's `doc/tables/crypto.json`, listing for every algorithm, by family and name, each backend's targets (native, wasip2, wasip3, emscripten), whether its availability is decided at run time, whether it is constant time on each target, the family's default backend per target with its reason, and the increment that adds it. Version 0.1's generator `doc/tables/generate.py` MUST generate from it, beside version 0.1's pages, `include/webcpp/crypto/detail/capabilities.hpp`, `include/webcpp/crypto/supports.hpp`'s table and `test/capabilities_test.cpp`; a cell MUST be backed by a test that runs on its targets, each family row MUST list the backend capability concepts its cells require, `capabilities_test` MUST check on every target and lane where a backend builds that a present cell's engines satisfy those concepts and that engines satisfying them have their cell present, and `--check` MUST fail when a generated file differs from what the table gives. No `meta/capabilities.json` and no superproject tool of crypto's MAY hold a second copy of these facts.

#### Scenario: A hand edit of the generated header
- **WHEN** a line of `detail/capabilities.hpp` is changed by hand and `python3 libs/crypto/doc/tables/generate.py --check` runs
- **THEN** it fails, naming the file

#### Scenario: A cell without its specialisation
- **WHEN** the table marks `ed25519` present on `backends::botan` and no Botan engine for it exists
- **THEN** `capabilities_test` fails to compile on the targets where the cell is present

#### Scenario: An engine missing an operation
- **WHEN** BearSSL's ChaCha20-Poly1305 engine loses its `open`
- **THEN** `capabilities_test` and BearSSL's header fail to compile, naming `detail::backend::aead` and `open`

### Requirement: Capability table: the supports trait and run-time availability
`webcpp::crypto::supports_v<Algorithm, Backend>` SHALL be `true` exactly where the table marks the backend as having the algorithm on the current target, needing no backend's header, and the table's presence cells MUST equal, on every target where the backend builds, whether the backend's engines satisfy the algorithm's capability concepts. A cell whose availability is decided at run time MUST be present in the trait, and its `from_key`, `from_secret` or their asynchronous forms MUST return `boost::system::errc::not_supported` on a machine or browser that lacks it, before reading a key byte.

#### Scenario: AES256-GCM on libsodium without AES instructions
- **WHEN** `ciphers::aes256_gcm_sodium::from_key(key)` runs where `crypto_aead_aes256gcm_is_available()` returns 0
- **THEN** it returns `not_supported`, and `supports_v<aes256_gcm_sodium, backends::sodium>` is `true` natively and `false` on WebAssembly
