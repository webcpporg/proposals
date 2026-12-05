# webcpp::crypto backend-concepts: where the implementation stands

2026-12-05: task 1.1 built (the symmetric and box concepts and their test), on the primitives
change's head; tasks 1.2 to 4.2 not started. Nothing is pushed: the primitives change merges first.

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
  pin one compiler's wording; `backend_concepts_symmetric_test` proves each requirement with a
  stand-in that lacks it. The plain-words messages are task 3.2's, which name the capability.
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
  `rejects_every_shape` assert the concept refuses each. A by-value counter of a wider integer
  converts, so `stream_cipher` checks that the family's `counter_type` converts to the engine's.
  Cost: none.
- **1.1-M7: D5's diagnostic is task 3.2's**: tasks.md 3.2 now owns a message test of the
  diagnostic naming the concept and the missing operation.
- **1.1-M10: BearSSL's refusing `block_engine` already satisfies `block_cipher`** (its templated
  members have explicit return types, and the requires-expression never instantiates the refusal's
  body), so task 3.1's specialization marker (R7) is load-bearing, not a convenience; 3.1 adds a
  test that `block_engine<bearssl, N>` carries no marker. The `Engine::state&` without `typename`
  in requires parameters needs the MSVC 14.3/14.5 run before delivery.
- **No implementer or reviewer subagents in this run**: the stream ran as a fork that may not start
  subagents, so task 1.1 has no independent review yet. Cost: the review is owed before delivery.

## Verification

- Task 1.1 (crypto `c0e05f4`, superproject `53ea243`): `backend_concepts_symmetric` (with and
  without exceptions) and the three headers compiled alone, green on Clang, GCC 15, wasip2 and
  Emscripten; the macOS clang-tidy and the Linux lint clean. MSVC not run yet.
- Task 1.1's review fixes (crypto `1106124`, superproject `0678e27`): `backend_concepts_symmetric`
  and `backend_concepts_boxes` (with and without exceptions) green on Clang, GCC 15, wasip2 and
  Emscripten; the three headers compiled alone; the macOS clang-tidy clean.
