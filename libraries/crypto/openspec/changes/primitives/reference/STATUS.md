# webcpp::crypto primitives: where the implementation stands

2026-12-05: delivered. crypto's branch `crypto/primitives` merged as webcpporg/crypto#30
(`0467566`, head `2453484`), the superproject's as webcpporg/webcpp#69 (`bd1a788`, head `e4c9a8f`,
the gitlink at `0467566`); the one CI on the superproject's `main` at `bd1a788` (run 47526278354)
passed every job. Tasks 1 to 13 of `plan.md` are done, each reviewed clean, and the final
whole-branch review and its fix round approved. `tasks.md` ticks every item. 7.4's two notes, for
backend-concepts and for part B, are in the HANDBACK.

The implementation started from the merged mains below. hpke merged first, so
`error::counter_overflow` takes 22 as the design says (R12). Every file and helper the plan names
existed on these heads; the plan needed no change of substance.

## The heads

| Repository | Branch | Head |
| --- | --- | --- |
| webcpporg/crypto (`libs/crypto`) | `crypto/primitives` | `2453484`, merged as `0467566` (crypto#30) |
| webcpporg/webcpp | `crypto/primitives` | `e4c9a8f` (the gitlink at `0467566`), merged as `bd1a788` (webcpp#69) |
| webcpporg/proposals | `crypto/primitives` | this commit |

## The bases

| Repository | Base |
| --- | --- |
| webcpporg/webcpp | `cb0bf50` (webcpp#65's merge) |
| webcpporg/crypto | `36d1279` (crypto#27's merge) |
| webcpporg/hash | `d7ea49c` |
| webcpporg/codecs | `85061b2` |
| webcpporg/secure | `a88fc50` |
| webcpporg/config | `9fb4210` |
| BearSSL pin | `f8a2f3d` (our fork, bits2int and check_scalar patches) |

At Task 13's start each branch merged its `origin/main` (never rebased): crypto's three
constant-time and c_suites commits at `7576ecc`, the superproject at `5f4ae7c` (the `libs/crypto`
gitlink's conflict resolved to `7576ecc`); the proposals' `main` had not moved.

## The final lanes

On crypto `2453484` / superproject `58d4931` (the merged trees; `0467566` has `2453484`'s tree),
all local, all green; the native lanes, tools and macOS lint ran on `c638dbf`, after which only
comments (`9d66d47`) and `main`'s dudect change (the merge) moved.

| Lane | Result |
| --- | --- |
| clang / gcc-15 / wasip2 / wasip3 / Emscripten (crypto test+example) | 776 / 550 / 723 / 705 / 455 passed, 0 failed |
| report.py over the five XMLs | every test and example passed in 5 lanes |
| agreement at release (2^30 + 64 bytes included), c-suites x4, b2 doc, generate.py --check, generate_test, crypto_jamfiles(_format), third_party, doc_test, matrix_test | pass |
| MSVC 14.3 x64 debug | 470 passed, 0 new failures |
| MSVC 14.5 x64 debug (third-party rebuilt: the VM's full disk had left cache objects corrupt) | 786 passed, 0 new failures |
| MSVC 14.5 arm64 timing_coverage_{sodium,bearssl,openssl,ctaes,secp256k1} | 5 passed, DIT checks ran |
| Constant-time, Linux (memcheck, MemorySanitizer, dudect) | judge exit 0, planted leaks found |
| Mac dudect, release (Apple M5 Max) | chacha20_keystream 2.02, poly1305_authenticate 0.84, poly1305_verify 2.43, every case <= 2.43; planted 194.24 |
| macOS full lint, Linux full lint | clean |
| CI on `main` at `bd1a788` | every job passed |

## Rulings made while building

- **The plan is executed inline by one worker, not by a subagent per task:** the stream runs as a
  worker that may not dispatch subagents; each task still gets its own review pass and the final
  head every lane. Cost: less independence in the per-task review.
- **From Task 8 on, the tasks and every review ran in subagents (coordinator's ruling,
  2026-12-05):** the controller kept the dispatch, the ledger and the lanes, which gave the reviews
  back their independence.
- **The NIP-44 vectors' licence (Task 1):** paulmillr/nip44 at `671a1f0` has no licence at its
  root. Its `nip44.vectors.json` is byte-identical to `javascript/test/nip44.vectors.json`, whose
  directory is under the Unlicense, so the vectors are taken as Unlicense. The checkout also holds
  GPL subtrees (`fsharp`, `haskell`); they are never compiled or redistributed: only the JSON is
  read, as test data.
- **A `secure::secret<32>` reaches `from_key` by `bytes()` (Task 3, Task 8):** a secret converts
  implicitly only to a fixed-extent span, and `from_key` takes a dynamic one (R19); HPKE gives its
  keys the same way. D1, D11 and R19 now say so.
- **`chacha20_header_not_included` goes through `ciphers/stream_cipher.hpp` with libsodium linked
  (Task 3):** `chacha20.hpp` includes the default's header itself, so only the class's own header
  leaves a backend's header out.
- **Operation lists follow the generator (Tasks 3, 8):** the free stream cipher's operation lists
  `apply_keystream` alone, and Poly1305's lists `authenticate` and `verify` unscoped: the generator
  reads functions from Doc Comments, and its `class_body("poly1305")` finds the family struct first.
- **The free asynchronous forms pick the member by a requires-expression (fix round, Tasks 9, 10):**
  the free `async_from_key`, `async_apply_keystream`, `async_authenticate` and `async_verify` call
  the member when it exists, else run `complete_by_post` over the synchronous form; an AEAD or a
  secret box without the member, and a stream cipher without a `noexcept` empty constructor
  (`makes_empty_v`), stop with a `static_assert` of their own, each pinned by a message test. Why: a
  third-party type with only the synchronous members still works, and nothing fails deep.
- **The AEAD branch of `async_from_key` needs `aead::cipher || is_secretbox_v` (fix round):** a
  stream cipher on an asynchronous backend goes to its own member or the fallback, not the AEAD
  refusal. `async_from_key_not_a_cipher` refuses a crypto_box, the case its text names.
- **`agree_large` holds one buffer of 2^30 + 64 bytes, applied in place (fix round):** about 1 GiB
  at peak instead of 3; the backends' keystreams restore the message exactly when they are equal.
- **NIP-44's HMAC state is not wiped (fix round):** Boost.Hash2's `hmac` has no wipe; the
  HKDF-extract digest and the conversation keys are, and the vectors' keys are public.
- **`authenticators::poly1305` has `name_type = families::poly1305` (Task 8):** `supports_v` and the
  capabilities test read it, as ChaCha20's; D11 now lists it.
- **`poly1305_header_not_included` joined in Task 9, not Task 8:** with libsodium the only backend,
  `poly1305.hpp` includes its header whenever libsodium is linked, so the refusal was unreachable
  until OpenSSL's header gave it a case.
- **The synchronous free forms meet the asynchronous-backend refusal through the member (Task 8):**
  the concept names no backend type, so the free form cannot refuse by itself; the message is the
  same one.
- **The constant-time cases check their output with `carries_mark` (Task 7):** the plan said
  `mark_public`; the code checks that the keystream XORed in (and Poly1305's tag) carries the
  secret's mark, as the existing cases do. The plan and D16 follow.
- **`test/support/capabilities.hpp`'s `made()` makes an algorithm that is no object (Task 8):** it
  authenticates the empty message, so Poly1305 joins the capabilities test as the types do.
- **`poly1305_openssl_memory_resource` (Task 9):** a second Jamfile target of
  `poly1305_openssl_test.cpp`, native only, that defines `openssl_memory_resource()` and never
  installs the adapter, so `memory_functions_not_installed` is tested.
- **OpenSSL has no canary (Task 9):** Poly1305's and ChaCha20's OpenSSL engines read none; D4 and
  D14 said each engine reads its canary. An empty message goes to OpenSSL as a pointer to a static
  byte.
- **R26's cost measured (Task 9):** an OpenSSL Poly1305 call makes about 54 allocations through
  OpenSSL's functions, none through `operator new`.
- **Message test names (Tasks 9, 11, final round):** Ed25519 already had
  `verify_asynchronous_backend`, so Poly1305's is `verify_poly1305_asynchronous_backend`. MSVC twins
  take shorter names where the object path would pass Windows' 260 characters
  (`async_authenticate_not_an_authenticator`, `async_verify_not_an_authenticator`,
  `async_from_key_stream_cipher_no_empty`, `from_key_chacha20_poly1305_async_backend`) or to match those siblings
  (`verify_not_an_authenticator`).
- **`check_rfc8439_composition` takes the cases `run_composition_matrix` draws once (Task 9):**
  every backend combination runs the same cases; the plan gave it no argument.
- **`test/support/agreement.hpp`'s locals named `near` are renamed (Task 9):** `<windows.h>`
  defines `near` as a macro, which broke the composition test on MSVC only.
- **Poly1305's dudect case compares two failing tags (Task 10):** the right tag with its last byte
  flipped against it with its first byte flipped, not D16's match against mismatch. Why: on Apple
  M5 Max, release, match against mismatch read |t| 32.71 and 13.97, and the experiments put the
  difference on the public verdict's return path (success against `authentication_failed`, about
  0.4 ns), not on the comparison (two failing classes 0.87, A/A 2.18 and 2.24); the AEAD open case
  already compares two failing classes. D16 and the plan follow.
- **dudect_sodium's Poly1305 cell judges on wasip2 (Task 10):** dudect_sodium judges its cases
  there (only `x25519_agree` is printed unjudged), as Ed25519's and X25519's cells do;
  `poly1305_count` is 2,000,000, the count of calls of tens of nanoseconds.
- **The generator reads a free function's brief from its namespace (Task 11):** crypto.json may name
  `namespace::name`, and a plain name two namespaces declare is a Fault. Why: llms.txt gave
  Ed25519's `async_verify` Poly1305's brief; the Fault also moved `async_gcm`'s `async_seal` and
  `async_open` to `secret_key_encryption::aead::`.
- **The guide's text rules (Task 11):** briefs are one sentence (MrDocs' reference check); a
  possessive on code ("`code`'s") is rephrased, which the rendered check refuses; the changelog's
  libsodium line names the raw pieces within its 30-word cap and no line is added (10 lines).
- **The guide's additions (Task 11):** the `chacha20_keystream` example prints RFC 8439 section
  2.4.2's ciphertext and plaintext in hex, then `counter_overflow` from counter 2^32 - 1 with the
  data untouched; "The namespaces by purpose" gains `unauthenticated_encryption`, `authenticators`
  and `single_use_key_authentication`; test sources the guide quotes gain include tags.
- **`doc/tables/sizes.json` rewritten whole (Task 11):** all seven release tables were re-measured,
  so every row is dated 2026-12-05; throughput stays "not measured yet" for the owner's release
  pass (R16).
- **CODING-GUIDELINES (Task 12):** chapter 17 gains "The primitives change (built, not merged)";
  chapter 19 cites no ChaCha20 or Poly1305 size, so none moved. The formats change and hash's
  Base58Check, merged on 2026-12-02, still read "built, not merged" there; they are now merged.
- **The engines' refusal is silent on a backend that completes by itself (final review):** a kept
  `from_key` (or `from_keys`) result destroys an object, whose destructor names the engine; the
  generated refusal then added "has no backend of that name" after the member's own refusal.
  ChaCha20's, the AEADs', the secret boxes' and the boxes' refusal structs are now empty there, each
  pinned by a message test (`from_key_chacha20_asynchronous_backend` and its three siblings). GCM's
  engine keeps its refusal: WebCrypto has AES-GCM, so part B's browser backend specialises its
  engine, and only a stand-in reaches the primary.
- **OpenSSL's ChaCha20 runs in pieces of 2^30 bytes (final review):** `openssl_update` takes the
  piece size, its default GCM's and ChaCha20-Poly1305's `INT_MAX / 16 * 16`; ChaCha20 gives
  `std::size_t{1} << 30`, whole 64-byte blocks (R18), so the release agreement test's 2^30 + 64
  bytes cross one piece's end. Before, its one piece was larger than the test.
