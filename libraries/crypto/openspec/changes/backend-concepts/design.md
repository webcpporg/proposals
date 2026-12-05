## Context

This change comes after crypto/sign-unified, crypto/uniform-types and crypto/formats, which reshape
the engines it describes (typed keys and signatures, X25519's key pair, the boxes and kx in
`public_key_encryption` and `key_exchange`, the format codecs). The engines as they are, read in
`include/webcpp/crypto/backends/*.hpp` and `detail/engines.hpp`:

- **The pattern** (`detail/engines.hpp`): per algorithm, a state an object stores, which never
  refuses, and an engine of static functions used only inside the algorithm's member functions.
  The family header defines both primaries: an empty state, and an engine whose body is the
  family's generated refusal (`detail/capabilities.hpp`), which fires where a backend has no
  specialization: a backend without the algorithm is refused naming the backends that have it, the
  default not linked names the Jamfile line, a backend whose header is not included is told to
  include it.
- **The engines**: `block_engine<B, KeySize>` (`init`, `encrypt`, `decrypt`, `move`, `reset`) on
  OpenSSL, BearSSL (a refusal of its own) and ctaes; `gcm_engine<B, KeySize>` (`init`, `start`,
  `run`, `tag`, `check`, `move`, `abandon`, `reset`) on BearSSL, OpenSSL and ctaes;
  `aead_engine<Family, B>` (`init`, `seal`, `open`, `move`, `reset`) for ChaCha20-Poly1305 on
  BearSSL, OpenSSL and libsodium and for libsodium's other AEAD families and secretbox;
  `p_curve_engine<families::p256, backends::bearssl>` (`make`, `valid_point`, `sign`, `ecdh_x`,
  `verify`, `to_der`, `from_der`, `public_point`, `scalar`, `reset`); on libsodium
  `ed25519_engine`, `ed25519ph_engine`, `x25519_engine` (`base`, `agree`), `box_engine`,
  `sealed_box_engine`, `kx_engine`, `pem_engine` and the formats engines; libsecp256k1 has no
  engine: `curves/secp256k1*.hpp` call it directly; the entropy source is `detail/entropy.hpp`;
  `async.hpp` declares `async_engine<Backend>` (`make`, `generate`, `seal`, `open`, `sign`,
  `verify`, `agree`, each with the executor first and the token last), which only part B's browser
  backend will specialize.
- **The contract** lives in comments: what each engine provides, that the public function holds
  `detail::timing_guard` and the engine none, that `reset` wipes, that `move` leaves the source
  empty.
- **The table**: `doc/tables/crypto.json` lists every (family, algorithm, backend) cell with its
  targets, whether it is decided at run time, its constant-time lanes; `generate.py` writes
  `detail/capabilities.hpp` (the families, `detail::supported`, the refusals),
  `test/capabilities_test.cpp` and the pages. `supports_v<Algorithm, Backend>` reads
  `detail::supported` and needs no backend header, so a program can ask about a backend it does not
  link. `capabilities_test` checks that a present cell has a specialization; nothing checks the
  specialization's operations.

## As built from (2026-12-05)

The implementation starts from crypto `c638dbf` (the primitives change, branch `crypto/primitives`,
not yet merged) and the superproject `34ea790`; formats, codecs, HPKE, api-gaps and async part A are
merged. What that changes in the context above, ruled while building (`reference/STATUS.md`):

- **Two engines more**: the primitives change added `stream_engine<families::chacha20, B>` (`init`,
  `apply(state, nonce, initial_counter, data)`, `move`, `reset`) on libsodium, BearSSL and OpenSSL,
  and `authenticator_engine<families::poly1305, B>` (one static `authenticate(key, message, tag)`,
  no state) on libsodium and OpenSSL. D4 gains `stream_cipher<E, Family>` and
  `authenticator<E, Family>`.
- **GCM is on BearSSL and OpenSSL only**, and the AES block cipher on ctaes and OpenSSL (BearSSL's
  `block_engine` is a refusal of its own); the incremental open is today's `start`, `run` and
  `check`, so `gcm_incremental_open` is not a concept of its own.
- **base64 left crypto**: the codecs library (webcpp::codecs) encodes and decodes base64, and the
  PEM engine is gone; the encoding area of D4 has no concept, and R4's `base64_engine` is not built.
- **The box families are tags without sizes**: both crypto_box families have a 24-byte nonce and a
  16-byte tag, which the `box` concept names as constants; `box` therefore takes no family (D4's
  `box<E, Family>` is `box<E>`).
- **The key size is the engine class's, not the concept's**: `block_engine<B, KeySize>` and
  `gcm_engine<B, KeySize>` are one class per key size and `init` takes a dynamic span the public
  type has sized, so D4's `block_cipher<E, KeySize>` and `gcm<E, KeySize>` are `block_cipher<E>`
  and `gcm<E>`, asserted once per key size.
- **kx and the sealed box keep the engines' names**: D4's `derive_from_seed`,
  `client_session_keys`, `server_session_keys` and the three-argument sealed-box `open` are the
  engines' `seed_keypair`, `client`, `server` and `open(recipient_public, recipient_secret, sealed,
  out)`.
- **The key engines take one set of names in task 2.1**: `import_secret`, `generate`,
  `public_key` (fallible), `export_secret` (fallible) and `move` on every curve; X25519's engine,
  stateless today, becomes state-based so that an opaque X25519 key has a state. P-256's
  `p256_point` has no `compress` (the public type's, on bytes it has).
- **The formats engines** are `ed25519_formats_engine` and `x25519_formats_engine` on libsodium;
  P-256's and secp256k1's formats call the curve's engine or library directly. Task 2.1 dissolves
  the two into `detail::rfc8410`, a fixed prefix and the key, with no backend: PKCS#8 reads the
  secret through the key engine's `export_secret`.
- **The key concepts take their review's shape (task 1.2's review)**: P-256 signs and verifies
  in a digest form or a message form (WebCrypto's); the asynchronous concepts mirror
  `async.hpp`'s calls exactly (const executor, const lvalues, the token forwarded) and are
  `async_import_secret` and `async_import_key`, with no `async_export`; `ed25519ph` takes the key
  engine as a second parameter.
- **The sized families move to `detail/families.hpp`**, so that a backend header, which includes
  no public header, can assert D5's concepts after each specialization.
- **HPKE** composes the curves' and webcpp::hash's public types and has no engine of its own.

## Intent (owner, 2026-11-22)

Put the library's capabilities into concepts; a backend implements only the concepts it has. The
concepts are internal (`detail`), an implementation contract between crypto's public types and its
own backends, written against the real engines (names, minimal operations, error contract, no
exceptions, timing-guard expectations, allocation rules, thread safety, the opaque key). The first
draft planned to publish them later ("2 built to become 1"); on 2026-11-23 the owner decided that
there will be no public backend API (owner decision 5).

## Owner decisions (2026-11-22, binding)

1. *(Concepts internal now, shaped for publication and promoted when the first external backend
   appears: superseded by decision 5.)*
2. **`supports_v` works without the backend's header**, reading the generated table, which is
   checked against the concepts in both directions (R1 confirmed, D7).
3. **secp256k1 moves behind engines like the other curves and is split into capabilities like
   them** (import, generate, public, export, ECDSA, Schnorr, recoverable, ECDH, tweaks,
   ElligatorSwift, MuSig2, silent payments), not one core concept (D8). (The hardware wallet named
   then as the motivating second backend is no longer expected, decision 5; the split stays for
   uniformity with the other curves.)
4. **`generate()` uses the backend's own generation when it has one**, mandatory for opaque keys;
   `random_device` and import is the path for engines that can only import (R3 confirmed).

2026-11-23:

5. **There will be no public backend API**: the capability concepts stay in `detail` as an
   implementation contract, with no promotion to `crypto::backend`, no stability policy, no
   documentation for third parties and no example external backend. The reason: the owner sees no
   external backend coming. The opaque-key shape stays, because the WebCrypto (browser) backend of
   part B needs it, and so does the test-only opaque backend that proves it.

## Goals / Non-Goals

**Goals:** one concept per capability, checked against every backend's engines; the opaque key as a
first-class shape, for the browser backend; one source of truth for what a backend implements, with
the table checked against it; refusals that name the missing capability; secp256k1 behind the same
engine seam.

**Non-goals:** a public backend API, now or later (owner decision 5), and what only publication
would need: a stability policy, documentation for third parties, an example external backend; new backends (part B's browser backend is its own
change and the first real consumer of the opaque and asynchronous shapes); changing any public
name, result or error; a run-time plugin or provider mechanism.

**Anti-goals:** a concept that encodes one backend's accidents (BearSSL's lack of point
compression, OpenSSL's contexts) instead of the capability; a concept that requires secret bytes in
memory for an operation that does not need them.

## Approaches

**A. Public concepts now (`crypto::backend`).** The interface would be right only by luck: no
external backend exists to test it against, every later correction becomes a breaking change, and
the documentation and stability policy would be written for nobody. OpenSSL 3's providers show the
cost of a public backend interface: the dispatch tables and parameter passing are a large stable
surface the project must carry for years. Rejected for now.

**B. Tables only (today).** The table and the generated refusals say what exists; nothing says what
an engine must provide, an incomplete engine fails inside a public function, and the opaque key has
no shape. Rejected.

**C. Internal concepts as an implementation contract (chosen by the owner).** The concepts are real,
checked against every engine on every lane, and used by the public API's constraints, and they stay
in `detail`, free to change with the backends crypto ships. The first draft shaped them for a later
publication, as RustCrypto's public traits (`aead::Aead`, `signature::Signer`) serve many
implementors at the cost of ecosystem-wide churn when one changes; owner decision 5 drops
publication, so nothing is spent on it.

## Decisions

### D1. Where the concepts live and how they are named

`<webcpp/crypto/detail/backend/*.hpp>`, namespace `webcpp::crypto::detail::backend`, one header
per area (`symmetric.hpp`, `boxes.hpp`, `ed25519.hpp`, `x25519.hpp`, `p256.hpp`, `secp256k1.hpp`,
`encoding.hpp`, `entropy.hpp`, `asynchronous.hpp`) and `concepts.hpp` including them all. They are
internal, as everything in `detail` is. Each concept takes the engine type it checks and the parameters that select
it, and is named after the capability, never after a backend: `backend::aead<Engine, Family>`,
`backend::p256_ecdsa_signing<Engine>`. Each family header includes its area's header, and no
concept header includes a backend.

> **As built (`reference/STATUS.md`)**: no `encoding.hpp` (base64 moved to webcpp::codecs and the
> PEM engine is gone, ruling "No `base64` concept"); `common.hpp` holds the shared contract and the
> requirements every capability reuses, and `keys.hpp` the four key concepts that take no curve
> (`key_import`, `key_generate`, `key_public`, `key_export`, ruling 1.2-M3), which each curve's
> header names (`p256_import = key_import<Engine>`).

### D2. The contract every capability shares

What a concept checks (C++ requirements):

- static member functions of the engine, on a state the engine names (`typename Engine::state`), as
  today;
- every function `noexcept`;
- results: `boost::system::result<void>` for an operation that can fail, `result<T>` where it
  returns a value, `bool` only for a predicate on public data (`valid_point`, `verify` keeps
  `bool` where today's engine has it, D7); every output written into a caller's fixed-size span;
- error codes from `crypto::error` only (`backend_failure` for a backend's unexplained failure,
  `invalid_*` for a refused input, `weak_public_key`, `authentication_failed`, `not_supported`
  for a run-time absence), never an exception;
- `move(target, source)` and `reset(state)` for every state type that holds anything.

What a concept states and the tests check (semantic requirements, in each concept's documentation
and in `capabilities_test`, the coverage tests and the lanes):

- **Timing guard**: the public function holds `detail::timing_guard`; an engine function never
  holds one and never calls a public function (the coverage tests of the data-independent-timing
  change already prove the first guard a call enters is its own).
- **Allocation**: an engine never allocates through the C++ global heap or any allocator of the
  program; a backend library's own internal allocations (OpenSSL's contexts) are the backend's,
  named in its table row; a failed allocation inside the library is `backend_failure` or
  `errc::not_enough_memory`, never an exception or a termination.
- **Thread safety**: engine functions may run concurrently on distinct states; one state is never
  shared between threads without the caller's synchronization; any global initialization a backend
  needs (`sodium_init`, libsecp256k1's self test) is idempotent and thread-safe, done by the engine.
- **Wiping**: `reset` wipes every secret the state holds and releases any handle; `move` leaves the
  source as `reset` does; a function that writes a secret into a caller's span writes it only on
  success.
- **Canary**: an engine reads its backend's canary before its first library call, so a program
  without the backend's library fails to link naming it.
- **Constant time** where the table marks the cell constant time on a target: the lanes trace it.

### D3. The opaque key

> **Amended on 2026-11-30 by device-backends**: "a backend whose keys never leave it implements
> neither `*_import` nor `*_export`" is now said by two public traits generated from the table:
> `crypto::exports_secret_keys_v` (no `*_export`, browser-backend's D16) and
> `crypto::imports_secret_keys_v` (no `*_import`), whose refusals speak before the capability
> assertions of D9; a backend may also keep `*_import` and refuse one key at run time (a PKCS#11 token,
> `not_supported`). The text below is as approved.

A key capability is split by what it does to the key:

| Capability | Meaning | Needs the secret in memory |
|---|---|---|
| `*_import` | make a state from secret bytes the program gives | yes, briefly |
| `*_generate` | make a state whose secret the backend draws | no |
| `*_public` | give the public key of a state | no |
| use (`*_signing`, `*_agreement`, ...) | operate with the state | no |
| `*_export` | give the secret bytes back | yes |

A state may be an opaque handle (a WebCrypto `CryptoKey` reference, for part B's browser backend,
or the test-only opaque backend's index); every use capability is written so that it reads the state only through
the engine. Today's `p_curve_engine::scalar` and the Ed25519 seed copy become `*_export`, and
today's `generate()`, which draws bytes with `random_device` then imports them, becomes: the
engine's `*_generate` when it has one, else `random_device` and `*_import` (R3). A backend whose
keys never leave it implements `*_generate`, `*_public` and the uses, and neither `*_import` nor
`*_export`; then `from_secret(bytes)` and `secret()` are refused at compile time naming the missing
capability, and the formats change's private formats (`pkcs8`, a key pair's `raw`) are refused the
same way (its D7, now expressed by `*_export`). A non-extractable WebCrypto key is such a key; an
extractable one adds `*_export` through `exportKey`, which is asynchronous, hence D6.

A test-only stand-in opaque backend (`test/backends/opaque.hpp`) implements P-256 and X25519 with
handles into a table of keys it owns, `*_generate`, `*_public` and the uses only, so that the opaque
shape is proven before part B exists; it has a synchronous form and an asynchronous one
(`opaque_async`, whose `asynchronous_backend_v` is true and whose `async_engine` completes through
`asio::post`), so that the `async_*` concepts are tested in this change (a coordinator ruling, R9).
It is a test tool, not a shipped backend: outside the table, `supports_v` and the two-way check
(R6). Part B's browser backend is the first real consumer of both shapes.

> **As built (task 2.3, `reference/STATUS.md`)**: `test/backends/opaque.hpp`, backends `opaque`
> and `opaque_async` of `webcpp::test::opaque_backend`, whose table holds BearSSL's P-256 and
> libsodium's X25519 states; `generate()` on Ed25519, X25519 and P-256 calls the engine's
> `generate` when it has one. The asynchronous engine reaches a key pair's work through
> `detail::async_access` (`generated`, `agreed`, `signed_digest`).

### D4. The catalogue

| Area | Concept (`detail::backend::`) | Operations | Engines checked |
|---|---|---|---|
| Symmetric | `block_cipher<E, KeySize>` | `init`, `encrypt`, `decrypt`, `move`, `reset` | `block_engine` on OpenSSL, ctaes |
| | `gcm<E, KeySize>` | `init`, `start`, `run`, `tag`, `check`, `move`, `abandon`, `reset` | `gcm_engine` on BearSSL, OpenSSL |
| | `gcm_incremental_open<E, KeySize>` | the incremental open's `start`, `authenticate`, `decrypt`, `verify`, `finish` | as GCM where offered |
| | `aead<E, Family>` | `init`, `seal(iv, ad, data, tag)`, `open(iv, ad, data, tag)`, `move`, `reset` | `aead_engine` for each family on BearSSL, OpenSSL, libsodium |
| | `authenticated_box<E, Family>` | `init`, `seal(iv, data, tag)`, `open(iv, data, tag)`, `move`, `reset` | secretbox on libsodium |
| | `stream_cipher<E, Family>` | `init`, `apply(nonce, initial_counter, data)`, `move`, `reset`; the nonce the family's `nonce_size`, the counter its `counter_type` | `stream_engine<families::chacha20, B>` on libsodium, BearSSL, OpenSSL |
| | `authenticator<E, Family>` | one static `authenticate(key, message, tag)`, no state; `verify` is crypto's own constant-time comparison | `authenticator_engine<families::poly1305, B>` on libsodium, OpenSSL |
| Public-key encryption | `box<E, Family>` | `init(own, peer)`, `seal`, `open`, `move`, `reset` | `box_engine` on libsodium |
| | `sealed_box<E>` | `seal(recipient, data, out)`, `open(recipient, sealed, out)` | `sealed_box_engine` on libsodium |
| Key exchange | `kx<E>` | `derive_from_seed`, `client_session_keys`, `server_session_keys` over X25519 states | `kx_engine` on libsodium |
| Ed25519 | `ed25519_import`, `ed25519_generate`, `ed25519_public`, `ed25519_signing`, `ed25519_verifying`, `ed25519_export`, `ed25519_to_x25519` | per D3 | `ed25519_engine` on libsodium |
| | `ed25519ph<E>` | `begin`, `update`, `sign`, `verify` | `ed25519ph_engine` on libsodium |
| X25519 | `x25519_import`, `x25519_generate`, `x25519_public`, `x25519_agreement`, `x25519_export` | per D3; `agree` refuses an all-zero result | `x25519_engine` on libsodium |
| P-256 | `p256_import`, `p256_generate`, `p256_public`, `p256_point` (validate, decompress), `p256_ecdsa_signing` and `p256_ecdsa_verifying` (over a digest), `p256_ecdsa_message_signing` and `p256_ecdsa_message_verifying` (over a message, hashed inside), `p256_ecdh`, `p256_export`, `ecdsa_der` | per D3 | `p_curve_engine<families::p256, B>` on BearSSL (and OpenSSL where the table has it) |
| secp256k1 | `secp256k1_import`, `secp256k1_generate`, `secp256k1_public`, `secp256k1_export`, `secp256k1_ecdsa_signing`, `secp256k1_ecdsa_verifying`, `secp256k1_schnorr_signing`, `secp256k1_schnorr_verifying`, `secp256k1_recoverable` (sign and recover), `secp256k1_ecdh`, `secp256k1_tweak`, `secp256k1_ellswift`, `secp256k1_musig`, `secp256k1_silent_payments` | per D3 for the keys; one per protocol for the rest | `secp256k1_engine<Capability, backends::secp256k1>` (D8) |
| Entropy | `entropy_source<E>` | `fill(span)` returning `result<void>` (`entropy_unavailable`) | the platform sources of `detail/entropy.hpp` |
| Asynchronous | `async_import_secret<E, K>` (behind `async_from_secret`), `async_import_key<E, C>` (behind `async_from_key`), `async_generate<E, K>`, `async_seal<E, A>`, `async_open<E, A>`, `async_sign<E, K, S>`, `async_verify<E, S, P>`, `async_agree<E, K>`, each over the executor and token types | the shapes `async.hpp` documents: executor first, token last, completion signatures as the public functions' | `async_engine<backends::browser>` (part B), the stand-in |

> **As built (task 1.2 and its review, `reference/STATUS.md`)**; the rows above are corrected in
> place, and this note keeps what the approved text said: `ed25519ph<E, KeyEngine>` takes
> the key engine whose state `sign` reads; P-256's signing and verifying come in two forms, the
> digest one above (`sign(state, digest, signature)`, BearSSL's) and a message one,
> `p256_ecdsa_message_signing` (`sign_message(state, message, signature)`) and
> `p256_ecdsa_message_verifying` (`verify_message(point, message, signature)`), for a backend that
> hashes inside as WebCrypto does (browser-backend's D3 signs the message); a backend has either or
> both. The asynchronous row is `async_import_secret<E, K>` (behind `async_from_secret`) and
> `async_import_key<E, C>` (behind `async_from_key`), `async_generate`, `async_seal`, `async_open`,
> `async_sign`, `async_verify`, `async_agree`, each over the executor and token types, and no
> `async_export` (browser-backend's owner decision 6: a backend that completes by itself keeps its
> keys). There is no `base64` (base64 left crypto), and `p256_point` has no `compress`. The approved
> rows read `p256_point` (validate, compress, decompress), an Encoding row `base64<E>` on the PEM
> engine, and an Asynchronous row of `async_import<E, A>` behind both imports and `async_export<E, K>`.

The formats change's per-curve formats engines dissolve into these: a format codec needs a key's
`*_public`, `*_import`, `*_export`, `p256_point` and `ecdsa_der` (base64 is webcpp::codecs'), and holds no engine of
its own.

### D5. Every engine is checked

Each backend header, after each specialization, asserts the concepts its table cells promise:
`static_assert(backend::aead<aead_engine<families::chacha20_poly1305, backends::bearssl>,
families::chacha20_poly1305>)`, and so on. `generate.py` writes, beside each cell, the list of
concepts the cell requires (from a map in `crypto.json`'s family rows: `"capabilities": ["aead"]`),
and `capabilities_test` checks both directions on every target where the backend's library
builds: a present cell's engine satisfies its concepts, and an engine that satisfies a capability's
concept has its cell present. The reverse direction runs over the fixed list of shipped backends
(`detail::shipped_backends`, generated from the table) and counts only real specializations: each
backend's specialization carries a marker (`static constexpr bool is_specialization = true`), which
the refusing primary engines never have, so a primary whose body happens to satisfy a concept never
counts as a capability (a coordinator ruling, R7). The test-only opaque backend is neither in the
list nor in the table (R6). A missing operation is a diagnostic naming the concept and the
operation (each concept is a conjunction of named sub-requirements, so compilers print which one
failed).

> **As built (task 3.1, `reference/STATUS.md`)**: the marker is a variable template beside each
> specialisation, `detail::specialized_engine_v<Engine>`, not a member, since reading a member
> would instantiate a refusing primary; a family row lists its capabilities (`"capabilities"`,
> each with its kind, concept and engines) and a backend's cell those its engines have;
> `capabilities_test` folds over `detail::shipped_backends` and checks each capability's engines,
> counted only where marked, against its cell, and the secret-key traits against the export and
> import engines.

### D6. Asynchronous and opaque together

> **Amended on 2026-11-30 by browser-backend** (owner decision of 2026-11-23): a backend that
> completes by itself may also implement the synchronous concepts by waiting for its own
> completion; `backends::browser` does, its synchronous engine functions suspending the
> WebAssembly stack (and refusing with `error::cannot_suspend` where it cannot suspend). The
> public synchronous forms refuse only where the engine lacks the synchronous capability. Whether a
> backend lets secret key bytes leave it is the trait `detail::exports_secret_keys_v<Backend>`
> (browser-backend's D16, owner decision of 2026-11-30), checked against the `*_export` concepts.
> The paragraph below is the text as approved, corrected in place by task 1.2's review (the note
> after it keeps the approved sentence).

A backend that completes by itself (`asynchronous_backend_v`) implements the `async_*` concepts and
none of the synchronous ones; the public synchronous forms keep refusing with the name of their
`async_` form (crypto/sign-unified's D9). Such a backend keeps every key non-extractable: there is
no asynchronous export, and the private formats are refused by type.

> **As built (task 1.2's review)**: there is no `async_export` (the paragraph above is corrected in
> place; the approved text said: "Export of an extractable opaque key is `async_export`, the
> operation the formats change left to part B; a non-extractable key has none"). Browser-backend's owner decision 6
> keeps every key of a backend that completes by itself non-extractable, so no caller exists; the
> concept comes back with the first backend that exports asynchronously.

### D7. One source of truth, and the table (a ruling, R1)

The concepts are the truth of what a backend implements: a backend implements a capability exactly
when its engine satisfies the concept. The table stays, as the header-free declaration:

- `detail::supported` and `supports_v` stay generated from `crypto.json`, so that `supports_v` needs
  no backend header and can be asked of a backend the program does not link (a property the
  foundation requires and programs use to choose a backend). Deriving them from the concepts would
  need every backend's header, which a target without that library cannot include (OpenSSL on
  Emscripten, whose header refuses inclusion).
- The table's presence cells are **checked against** the concepts, not generated from them: D5's
  two-way check runs in `capabilities_test` on every target and lane where the backend builds, so
  the table cannot drift from the engines. Generating the cells would mean compiling every backend
  on every target at generation time, which the generator (a Python script run on one machine)
  cannot do.
- **Run-time cells** (availability decided by the CPU or the browser at run time: the foundation's
  `"runtime": true`) are present in the concepts and in `supports_v` (the code exists), and the
  table's `runtime` annotation says that `from_key` or `from_secret` returns `not_supported` where the machine lacks it,
  as the foundation requires; the concept cannot express it, and a run-time test does.
- **Targets without a backend's library**: the cell is absent for that target; the backend header's
  inclusion refusal is the check (a message test), since no engine exists there to test.
- **Partial capability** (a coordinator ruling, R8): `supports_v<Algorithm, Backend>` is true when
  the backend has the algorithm's use operations (sign and verify for a signature algorithm, agree
  for an agreement, seal and open for an AEAD or a box, the operation of the rest), whatever it has
  of import, generate and export; the finer `supports_capability_v<Capability, Backend>`, with a tag
  per capability of the catalogue (`capabilities::p256_export`, ...), answers each capability, from
  the table's one cell per capability. An opaque backend thus supports P-256 without export, and a
  program asks `supports_capability_v<capabilities::p256_export, B>` before it calls `secret()`.
  Both stay header-free and both are checked against the concepts.

> **As built (task 3.1)**: the capability tags are `crypto::capabilities::<name>`, and a capability
> is of a kind, `use` among them, which `supports_v` counts; P-256's digest and message forms each
> count for signing and verifying. `exports_secret_keys_v` and `imports_secret_keys_v` are public
> in `<webcpp/crypto/supports.hpp>` beside `supports_capability_v`, generated into `detail`.

### D8. secp256k1 behind an engine

The curve's headers call libsecp256k1 directly today. Their calls move, unchanged, behind
`detail::secp256k1_engine<Capability, backends::secp256k1>`, one specialization per capability of
D4 (import, generate, public, export, ECDSA, Schnorr, recoverable, ECDH, tweaks, ElligatorSwift,
MuSig2, silent payments), in `backends/secp256k1.hpp`, so that the curve uses the seam every other
curve uses and is split as they are (owner decision 3). The static context, the self test, the canary and the no-allocation verification stay as they
are; the memory option's workspace for MuSig2 and silent payments is part of those concepts.

> **As built (task 2.2, `reference/STATUS.md`)**: one specialization per tag of
> `detail::backend::secp256k1_capabilities`, the key pair's four capabilities one `key` engine, with
> two engines more than the list above, `point` (parsing, serializing and comparing points and
> x-only keys) and ECDSA's signature forms in the `ecdsa` engine (`secp256k1_ecdsa_forms`). The
> curve's headers reach them through `secp256k1_engine_of<Capability>`, fixed to
> `backends::secp256k1`. The key pair keeps allocating the context's storage from its memory
> resource; the engine creates the context in it (`context_size`, `start`).

### D9. The public API's constraints

Each public type checks, in the member that needs it, the capability it uses: `basic_keypair<B>::from_secret`
checks `*_import`, `generate` checks `*_generate` or `*_import` with entropy, `secret()` checks
`*_export`, `sign` checks `*_signing`, `agree` checks `*_agreement`, `ciphers::gcm<C>::seal` checks
`gcm`, and so on. The check is a `static_assert` whose message names the missing capability:
"webcpp::crypto: <backend> implements P-256 but not p256_export: its keys never leave it; secret()
is not available". Order of diagnostics: where the engine is not specialized at all (a backend
without the algorithm, not linked, header missing), the generated refusal of the primary fires
first, with today's messages (which name the backends that have it, the Jamfile line or the
header); the capability assertion speaks only to a specialized engine that lacks a capability. The
uniform-types concepts (`crypto::keypair`, `crypto::aead`, ...) are the public algorithm concepts;
the backend concepts are what their members require of a backend, and the names never collide
(`crypto::aead` versus `detail::backend::aead`).

> **As built (task 3.2, `reference/STATUS.md`)**: a message says "this backend", not the
> backend's name (a C++20 `static_assert` message is a literal; the instantiation notes name the
> backend), and names the capability by its public tag: "webcpp::crypto: this backend has P-256
> but not crypto::capabilities::p256_ecdsa_signing: ...". Before any capability, the secret-key
> traits speak, each by its own message and alone (D3's and D6's amendments): `from_secret`,
> `async_from_secret`, `secret()`, the private formats and `to_x25519()` on a backend that keeps
> its keys name `crypto::imports_secret_keys_v` or `exports_secret_keys_v`, whatever its engine
> has. `can_sign` and `can_verify` agree with `sign` and `verify` on P-256's two forms (final
> review M4).

### D10. No public backend API (owner decision 5)

The concepts, the engines and the states stay in `detail`; no `crypto::backend` namespace, no
`<webcpp/crypto/backend/*.hpp>`, no stability policy, no third-party documentation and no example
external backend are planned. The guide's chapter on backends describes the backends crypto ships
and the opaque-key behaviour a program sees (which calls a key that never leaves its backend
refuses), not how to write a backend. The concepts may change with any change to crypto's own
backends.

## Rulings

The public factories are named by their input (uniform-types' owner decision 9: `from_secret`,
`from_bytes`, `from_key`); the capabilities behind them keep their internal names, `*_import` and
`*_generate`.


- **R1 (owner decision 2): the table is checked against the concepts, `supports_v` stays
  header-free** (D7): deriving it from the concepts would require the backend's header to ask, which
  breaks asking about a backend the program does not link and cannot work where the backend's
  header refuses inclusion; the two-way check makes the concepts the single source of truth.
- **R2 (owner decision 3): secp256k1 moves behind engines, split into capabilities** (D8).
- **R3 (owner decision 4): `generate()` uses the engine's `*_generate` when the backend has one**,
  mandatory for opaque keys; else `random_device` and `*_import`.
- **R4: the formats engines dissolve** (D4) into key capabilities; the PEM family's engine is gone
  with base64, which left crypto for webcpp::codecs, so no `base64_engine` is built.
- **R5: the concepts' headers live in `detail/backend/`**, not `detail/capabilities/`, which would
  sit beside the generated `detail/capabilities.hpp` and read as its part.
- **R6 (coordinator): the test-only opaque backend lives outside the table and the two-way check**;
  it is a test tool, not a shipped backend.
- **R7 (coordinator): the reverse check counts only real specializations** of the shipped backends,
  by a marker the refusing primaries never carry (D5).
- **R8 (coordinator): partial capability**: `supports_v` means the algorithm's use operations;
  `supports_capability_v<Capability, Backend>` answers each capability, one table cell each (D7).
- **R9 (coordinator): the stand-in has an asynchronous form**, so the `async_*` concepts are tested
  here (D3).

## Before and after

```cpp
// Before: a backend engine, its contract in a comment.
template <>
struct aead_engine<families::chacha20_poly1305, backends::bearssl> {
    using state = aead_state<families::chacha20_poly1305, backends::bearssl>;
    [[nodiscard]] static boost::system::result<void> init(state&, std::span<std::uint8_t const, 32>) noexcept;
    [[nodiscard]] static boost::system::result<void> seal(state&, /* iv, ad, data, tag */) noexcept;
    [[nodiscard]] static boost::system::result<void> open(state&, /* iv, ad, data, tag */) noexcept;
    static void move(state&, state&) noexcept;
    static void reset(state&) noexcept;
};

// After: the same engine, checked against the capability its cell promises.
template <>
struct aead_engine<families::chacha20_poly1305, backends::bearssl> { /* unchanged */ };
static_assert(detail::backend::aead<aead_engine<families::chacha20_poly1305, backends::bearssl>,
                                    families::chacha20_poly1305>);

// The concept, an internal contract.
template <class Engine, class Family>
concept aead = requires(typename Engine::state& s, typename Engine::state& other,
                        std::span<std::uint8_t const, Family::key_size> key,
                        std::span<std::uint8_t const> iv, std::span<std::uint8_t const> ad,
                        std::span<std::uint8_t> data, std::span<std::uint8_t, Family::tag_size> tag,
                        std::span<std::uint8_t const, Family::tag_size> expected) {
    { Engine::init(s, key) } noexcept -> std::same_as<boost::system::result<void>>;
    { Engine::seal(s, iv, ad, data, tag) } noexcept -> std::same_as<boost::system::result<void>>;
    { Engine::open(s, iv, ad, data, expected) } noexcept -> std::same_as<boost::system::result<void>>;
    { Engine::move(s, other) } noexcept;
    { Engine::reset(s) } noexcept;
};

// Before: supports_v, generated from the table, checked by nothing but a specialization's existence.
template <class Algorithm, class Backend>
inline constexpr bool supports_v =
    detail::supported<typename Algorithm::family_type, typename Algorithm::name_type, Backend>;

// After: the same header-free trait, and the generated test proves it equals the concepts.
static_assert(detail::supported<families::p256, families::p256, backends::bearssl> ==
              (detail::backend::p256_import<p256_engine_bearssl> &&
               detail::backend::p256_ecdsa_signing<p256_engine_bearssl> && /* the row's list */ true));

// Before: an opaque backend could not be written (sign reads the scalar from the state).
// After: an opaque P-256 engine, its state a handle.
struct opaque_p256_engine {
    struct state { std::uint32_t handle = 0; };
    static boost::system::result<void> generate(state&) noexcept;                      // p256_generate
    static void public_point(state const&, std::span<std::uint8_t, 65>) noexcept;      // p256_public
    static boost::system::result<void> sign(state const&, std::span<std::uint8_t const, 32>,
                                            std::span<std::uint8_t, 64>) noexcept;     // p256_ecdsa_signing
    static void move(state&, state&) noexcept;
    static void reset(state&) noexcept;                                                // releases the handle
};  // no import, no export: from_secret(bytes) and secret() refuse, naming p256_import and p256_export
```

> **As built (`reference/STATUS.md`)**: the block above is the approved sketch. `supports_v`
> counts the use operations alone (R8, ruling 3.1 "a capability's kind decides what `supports_v`
> counts"): BearSSL's P-256 row is its signing, verifying and agreement, never `p256_import`, and
> the generated `capabilities_test` checks each capability's cell against its concept both ways.
> An opaque engine's public key is the fallible `public_key(state, point)` (the concept
> `key_public`), not `void public_point`; and `from_secret(bytes)` and
> `secret()` on it refuse by the secret-key traits, `crypto::imports_secret_keys_v` and
> `exports_secret_keys_v`, before `p256_import` and `p256_export` (`test/backends/opaque.hpp`,
> message test `opaque_keys_kept`).

## Risks / Trade-offs

- **Concepts too narrow for the browser backend**: mitigated by the opaque stand-in now, synchronous
  and asynchronous; being internal, a concept that part B finds wrong is changed with part B.
- **Diagnostics**: a failed concept's message can be long; each concept is a conjunction of named
  sub-concepts so the first failing operation is named, and the public assertion's text names the
  capability in plain words.
- **Churn**: every backend header changes, and the formats engines dissolve; the change is internal
  and covered by the existing tests, the coverage tests and the lanes, plus the two-way check.
- **secp256k1's seam** is a mechanical move of calls; the no-allocation and constant-time tests of
  its modules guard it.

## Migration Plan

crypto/sign-unified, then crypto/uniform-types, then crypto/formats, then this change, on branches
`crypto/backend-concepts` of webcpporg/crypto, webcpporg/proposals and the superproject. Part B's
browser backend implements the asynchronous and opaque concepts when it is written. Local
verification on every lane, merged by the controller, one CI at the end. webcpp::trystero's phase 3
does not depend on it: no public name changes.

## Open Questions

None: the owner answered O1 to O3 on 2026-11-22 (owner decisions 2 to 4).
