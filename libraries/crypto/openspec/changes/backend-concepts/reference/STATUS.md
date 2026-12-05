# webcpp::crypto backend-concepts: where the implementation stands

2026-12-05: tasks 1.1 (reviewed clean) and 1.2 built, on the primitives change's head; tasks
2.1 to 4.2 not started. Nothing is pushed: the primitives change merges first.

## The bases

| Repository | Branch | Base |
| --- | --- | --- |
| webcpporg/crypto | `crypto/backend-concepts` | `c638dbf` (primitives, `crypto/primitives`) |
| webcpporg/webcpp | `backend-concepts` | `34ea790` (primitives' superproject) |
| webcpporg/proposals | `crypto/backend-concepts` | `origin/main`, with this change's text from `629bfb3` (the device-backends planning branch, the newest) |

## Rulings made while building

- **The plan's text is the device-backends planning branch's (`629bfb3`)**: the newest, carrying
  browser-backend's and device-backends' amendments to D3 and D6; `origin/main` has the 2026-11-23
  text without them. Cost if wrong: two amendment notes to drop.
- **`stream_cipher` and `authenticator` join D4** (the primitives change's 7.4 note), with the
  engines' operations as built. Cost: none.
- **`gcm_incremental_open` is not a concept of its own**: the incremental open is GCM's `start`,
  `run` and `check`, which `gcm` already requires. Cost: none.
- **No `base64` concept**: base64 moved to webcpp::codecs and the PEM engine is gone; R4's
  `base64_engine` is not built. Cost if wrong: one concept to add if crypto takes an encoding
  engine back.
- **The `box` concept names the sizes as constants** (24-byte nonce, 16-byte tag): the box family
  types are tags without sizes. Cost: none.
- **Task 1.1's "message tests for a missing operation" are a run test of stand-ins**: a compiler's
  concept-failure notes differ between Clang, GCC and MSVC versions, so `-verify` on them would
  pin one compiler's wording; `backend_concepts_symmetric_test` and `backend_concepts_boxes_test`
  prove each requirement with a stand-in that lacks it. The plain-words messages are task 3.2's, which name the capability.
  Cost if wrong: message tests to add in 3.2.
- **1.1-I2: `block_cipher` and `gcm` take no `KeySize`** (D4 wrote `block_cipher<E, KeySize>`,
  `gcm<E, KeySize>`): `init` takes the key as a dynamic span the public type has sized, so no
  expression of the concept could check a key size; the engine is one class per key size and the
  tests assert the concept for each (16, 24, 32). Cost if wrong: a `key_size` member on every block
  and GCM engine, and the parameter back.
- **1.1-M1: `box` takes no family**: both families share the sizes and their types are tags without
  them, so a `Family` parameter would be unchecked. Cost: none.
- **1.1-M2: kx and the sealed box follow the engines' names** (`seed_keypair`, `client`, `server`,
  the four-argument `open`), not D4's (`derive_from_seed`, `client_session_keys`,
  `server_session_keys`, `open(recipient, sealed, out)`): the concepts are written against the real
  engines (D1). Cost if wrong: renaming three engine functions in task 2.1.
- **1.1-I1: every requirement has a negative stand-in**: `test/support/backend_stand_in.hpp` makes a
  stand-in a class template over a defect (one operation missing, not noexcept or of another
  result; one parameter of another size or type), and `rejects_every_defect` and
  `rejects_every_shape` assert the concept refuses each. A by-value counter of any integer type
  converts, wider or narrower, so `stream_cipher` checks only that the family's `counter_type`
  converts to the engine's; the width is the family's, pinned by the public type.
  Cost: none.
- **1.1-M7: D5's diagnostic is task 3.2's**: tasks.md 3.2 now owns a message test of the
  diagnostic naming the concept and the missing operation.
- **1.1-M10: BearSSL's refusing `block_engine` already satisfies `block_cipher`** (its templated
  members have explicit return types, and the requires-expression never instantiates the refusal's
  body), so task 3.1's specialization marker (R7) is load-bearing, not a convenience; 3.1 adds a
  test that `block_engine<bearssl, N>` carries no marker. The `Engine::state&` without `typename`
  in requires parameters needs the MSVC 14.3/14.5 run before delivery.
- **1.2: the key concepts live in one header per curve** (`ed25519.hpp`, `x25519.hpp`,
  `p256.hpp`) over the shared `keys.hpp` (`key_import`, `key_generate`, `key_public`,
  `key_export`), with the same operation names on every curve: `import_secret`, `generate`,
  `public_key`, `export_secret`. `public_key` and `export_secret` return `result<void>`: an opaque
  key's backend may fail or refuse at run time. Cost: none.
- **1.2: the key engines are reshaped in task 2.1, not now**: P-256's `public_point` and `scalar`
  become `public_key` and `export_secret` and it gains `move`; Ed25519's `seed_keypair` and `seed`
  become `import_secret` and `export_secret`, its `public_key` returns `result<void>` and it gains
  `move`; X25519's stateless `base` and `agree` become a state-based engine (`import_secret`,
  `generate`, `public_key`, `export_secret`, `agree(state, peer, out)`), which the opaque key of
  D3 needs. Until then the test asserts the shipped engines whose shape already matches
  (Ed25519's verifying and Ed25519ph on libsodium; P-256's points, verifying and DER on BearSSL).
  Cost if wrong: none, the rename is the plan's 2.1.
- **1.2: a use concept requires a `stateful_engine`** (a key engine has `move` and `reset`), but
  Ed25519ph's hashing state, which holds no secret and no handle, needs no `move`. Cost: none.
- **1.2: the asynchronous concepts take the executor and token types as parameters** and constrain
  neither noexcept nor the result (both the token's `async_result`), so `asynchronous.hpp` needs no
  asio include; the test shows each operation's absence and a wrong executor type are refused; a
  real asynchronous engine is asserted in task 2.3's opaque backend. Cost: none.
- **1.2: `entropy_source` is a concept over a type with a static `fill`**; today's source is the
  free function `fill_from_system`, which task 2.1 wraps in `detail::system_entropy` and asserts.
  Cost: one small struct.
- **1.2: every curve size is a named constant** in its header (`ed25519_signature_size`,
  `p256_point_size`, ...); `x25519_key_size` moved from `boxes.hpp` to `x25519.hpp`, which
  `boxes.hpp` includes. Cost: none.
- **1.2: `p256_point` has `valid_point` and `decompress`, no `compress`** (D4 listed validate,
  compress, decompress): compressing is the parity of y in a prefix byte, which the public type
  does on bytes it has, with no backend call. Cost if wrong: one operation to add.
- **2.1: the formats engines dissolve into `detail::rfc8410`**: RFC 8410's SubjectPublicKeyInfo
  and PKCS#8 for Ed25519 and X25519 are a fixed prefix and the 32-byte key, so encoding and
  decoding need no backend; the SPKI codecs lose their `Backend` parameter, and PKCS#8's encoding
  reads the secret through the key engine's `export_secret`, so a backend that refuses export
  refuses PKCS#8 too (D6's export trait). `ed25519_formats_engine` and `x25519_formats_engine` and
  their refusals are gone. Cost: none.
- **2.1: X25519's engine is state-based**: `x25519_state<Name, Backend>` holds the key (libsodium's
  `secret_key`), and the key pair calls `import_secret`, `public_key`, `export_secret`,
  `agree(state, peer, out)`, `move` and `reset`. `x25519_access::secret_bytes`, which crypto_kx
  and crypto_box read, reads `state_.secret_key`: those constructions are libsodium's alone, whose
  state holds the bytes. Cost if wrong: kx and box read through `export_secret` instead.
- **2.1: an engine's `move` copies the state, then wipes the source**; a key pair's move
  constructor is the engine's `move`, its move assignment `reset` then `move`, and its destructor
  `reset`, on every curve. Cost: none.
- **2.1: a crypto_kx key pair on a backend without crypto_kx holds no X25519 key pair**: X25519's
  special members now call its engine, whose refusal would follow kx's own (ruling C22 wants the
  one message), so the refused key pair holds an empty placeholder. Cost: none.
- **2.1: the shipped backends have no engine `generate`**: a key is still drawn from
  `random_device` and imported (`import_secret`), the entropy policy of one source and no backend
  generator; a backend's own generation is task 2.3's (R3), for a backend that keeps its keys.
  Cost: none.
- **2.1: the sized symmetric families live in `detail/families.hpp`** (ChaCha20-Poly1305 and its
  two variants, ChaCha20, Poly1305, both secret boxes), which their public headers include: a
  backend header includes none of those, and D5's assertions read the families' sizes. The names
  and the public headers are unchanged. Cost: none.
- **2.1: `detail::system_entropy`** wraps `fill_from_system` as an `entropy_source`, asserted in
  `detail/entropy.hpp`; `random_device::fill` draws through it. The concept's contract names
  `errc::not_supported` beside `entropy_unavailable` (an Emscripten audio worklet has no source).
  Cost: none.
- **2.1 review: a public key's RFC 8410 formats are a row of their own, on no backend**
  (`ed25519_public_formats`, `x25519_public_formats` in `crypto.json`), beside the key pair's
  formats on libsodium; `generate.py` names no default for an operation that runs on no backend,
  and `rfc8410_no_backend` links none and round-trips both SPKIs (review M1, M2). Cost: none.
- **2.1 review: `x25519_access::secret_bytes` refuses a backend whose state lacks `secret_key`**
  by name (`x25519_state_holds_secret_key`), so a kx or box key pair of another backend stops with
  that sentence, not a member-access error (review M3). Cost: none.
- **2.1 review: libsodium's header includes each concept header in the section that asserts it**
  (review M4). Cost: none.
- **2.1 lint: the `<windows.h>` max-macro parentheses in `counter_overflows` (primitives' code,
  unchanged on main) carry the suppression with its reason, as `random_device` does**, and
  `system_entropy`'s Doc Comment names no entropy API (the lint's clock, disk and network rule).
  Cost: none.
- **No implementer or reviewer subagents in this run**: the stream ran as a fork that may not start
  subagents, so task 1.1 has no independent review yet. Cost: the review is owed before delivery.

## Verification

- Task 1.1 (crypto `c0e05f4`, superproject `53ea243`): `backend_concepts_symmetric` (with and
  without exceptions) and the three headers compiled alone, green on Clang, GCC 15, wasip2 and
  Emscripten; the macOS clang-tidy and the Linux lint clean. MSVC not run yet.
- Task 1.1's review fixes (crypto `1106124`, superproject `0678e27`): `backend_concepts_symmetric`
  and `backend_concepts_boxes` (with and without exceptions) green on Clang, GCC 15, wasip2 and
  Emscripten; the three headers compiled alone; the macOS clang-tidy clean.
- Task 1.2 (crypto `834ed23`, superproject `a869c00`): `backend_concepts_keys` and
  `backend_concepts_asynchronous` (with and without exceptions), with the symmetric and boxes tests
  and the ten `detail/backend` headers compiled alone, green on Clang, GCC 15, wasip2 and
  Emscripten; the macOS clang-tidy clean.
- Task 2.1 (crypto `4f35e9d`, `f9123d3`, `669165c`; superproject `5042a34`, `9967677`,
  `da064d5`): every crypto test, the four backend headers' D5 assertions and the new
  `backend_concepts_keys` assertions on the shipped engines, green on Clang (the whole suite), GCC
  15, wasip2 and Emscripten; the macOS clang-tidy and the Linux lint clean.
- Task 2.1's review fixes (crypto `96ae0bd`, superproject `fcc1b0a`): the whole suite on Clang,
  with `keypair_engine_failure` and `rfc8410_no_backend` new and mutation-checked; the generated
  table files regenerated and `generate_test.py` passing; the macOS clang-tidy and the Linux lint
  clean.
