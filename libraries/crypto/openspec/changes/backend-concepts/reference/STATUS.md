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
- **No implementer or reviewer subagents in this run**: the stream ran as a fork that may not start
  subagents, so task 1.1 has no independent review yet. Cost: the review is owed before delivery.

## Verification

- Task 1.1 (crypto `c0e05f4`, superproject `53ea243`): `backend_concepts_symmetric` (with and
  without exceptions) and the three headers compiled alone, green on Clang, GCC 15, wasip2 and
  Emscripten; the macOS clang-tidy and the Linux lint clean. MSVC not run yet.
