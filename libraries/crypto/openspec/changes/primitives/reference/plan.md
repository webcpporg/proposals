# crypto primitives (raw ChaCha20 and Poly1305) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** RFC 8439's raw ChaCha20 in webcpp::crypto: `ciphers::basic_chacha20<Family, Backend>`
and `ciphers::chacha20<Backend>` with `from_key` and `apply_keystream(nonce, data,
initial_counter)`, the concept `unauthenticated_encryption::stream_cipher` and its free forms, the error
`counter_overflow`, libsodium (the default), BearSSL and OpenSSL, the four forms, the timing
guard, the constant-time lane and dudect, proven by RFC 8439's vectors, the backends' agreement
and NIP-44 version 2's end-to-end vectors; and RFC 8439's raw Poly1305 (owner decision 6):
`authenticators::poly1305<Backend>` with the static `authenticate(key, message)` and
`verify(key, message, tag)`, the concept `single_use_key_authentication::single_use_key_authenticator`
and its free forms, libsodium (the default) and OpenSSL, BearSSL refused, the four forms, proven by
RFC 8439's section 2.5.2 and Appendix A.3 vectors, the two backends' agreement and a test that
composes RFC 8439 section 2.8's AEAD from the raw ChaCha20 and Poly1305 and finds
`chacha20_poly1305`'s bytes.

**Budget:** about 25 hours in all: about 17 for ChaCha20 (Tasks 1 to 7 and its share of 11 to 13),
about 6 for Poly1305 (Tasks 8 to 10 and its share of 11 to 13), under 1 for the composition test
(Task 9), owner decision 6, and under 1 for the concept that reads the algorithm's shape and its
stand-in test (Tasks 3 and 5), owner decision 7.

**Architecture:** one superproject task first (the NIP-44 vectors as test data), then crypto in
three groups. Group 1 adds the error value, then the type, its contract and its concept on
libsodium with the generated table, then BearSSL and OpenSSL and their agreement. Group 2 adds
the asynchronous forms and the browser's refusal, NIP-44's vectors and the constant-time lane.
Group 3 is Poly1305: its type, its purpose namespace and its concept on libsodium with the
generated table, then OpenSSL, the agreement, the asynchronous forms and the browser's refusal,
then the constant-time lane. Group 4 is the guide, the measurements' programs, the superproject
and the delivery. Every engine
follows ChaCha20-Poly1305's (`detail/engines.hpp`'s traits, a backend's header specialising
them), every public function its guard and its coverage line.

**Tech Stack:** C++20 header-only, b2 5.5.3, Boost 1.92 (System's `result`, Core's
LightweightTest, Hash2, JSON in tests, Asio through webcpp::asio), webcpp::secure, webcpp::hash
(HKDF, HMAC, SHA-256), webcpp::codecs (base64, in one test), libsodium, BearSSL, OpenSSL 3.5.9,
libsecp256k1 (the superproject's pins), clang (Apple), gcc 15, wasi-sdk 34 (wasip2, wasip3),
Emscripten 6.0.11, MSVC 14.3 and 14.5 (the owner's Windows 11 ARM64 VM), Valgrind, clang 18's
MemorySanitizer (Linux container), dudect.

**Spec:** this change, `libraries/crypto/openspec/changes/primitives/` of webcpporg/proposals at
the commit that adds this plan: `proposal.md`, `design.md` (owner decisions 1 to 7, D1 to D17, R1
to R28, all binding), `specs/crypto/spec.md` (binding), `tasks.md`. Read the design
before any task, and ChaCha20-Poly1305's code it mirrors: `include/webcpp/crypto/ciphers/aead.hpp`,
`ciphers/chacha20_poly1305.hpp`, `secret_key_encryption/aead.hpp`, the three backends' `aead_*`
specialisations, `async.hpp`'s ChaCha20-Poly1305 forms, `detail/asynchronous.hpp`,
`test/support/aead_checks.hpp`, `test/support/timing_coverage.hpp`'s `cover_aead`; for Poly1305
also BearSSL's tag comparison in `backends/bearssl.hpp` (`constant_time_equal`, `declassify`, the
wipe), `async.hpp`'s `async_generate` and `async_from_key` (a static member and its free form) and
webcpp::hash's `<webcpp/hash/mac.hpp>`, the reusable-key MAC the page points to.

## Open for the owner

Nothing. The first draft's Q1 (the namespace of the concept and the free forms) is answered by
owner decision 5 (design, 2026-11-30): `crypto::unauthenticated_encryption`, the concept and the
synchronous free form in `<webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp>`, the
asynchronous free form in `async.hpp`; the type stays in `ciphers`. Owner decision 6
(2026-12-01) adds Poly1305 and names its purpose namespace `crypto::single_use_key_authentication`;
the same day the owner added the composition test (D17, R27) and freed the stream cipher's concept
from ChaCha20's shape (owner decision 7, R28: the concept reads the algorithm's own `nonce_size`,
`block_size` and `counter_type`, the counter's end computed by `detail::counter_overflows`, AES-CTR
the motivating later consumer); the design rules the rest (R20 to R27).

**Paths:** `$W` is the owner's workspace directory, the folder that holds `heavy.sh`,
`msvc-lane/`, `linux-lint/` and this stream's folder `primitives/` (a plan in the proposals
repository names no machine path). `$S` is `$W/primitives/webcpp`, the superproject worktree on
branch `crypto/primitives`; its `libs/crypto` is on branch `crypto/primitives` of
webcpporg/crypto; `libs/hash`, `libs/codecs`, `libs/secure` and `libs/config` stay at their merged
`main` and are never touched. Every command runs from `$S`. Never create another worktree or tree.

**Commands:** `B2` means
`env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam`.
The lanes:
- native: `B2 toolset=clang <targets>`; `B2 toolset=gcc-15 <targets>`
- wasip2: `B2 toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh <targets>`
- wasip3: `B2 toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh <targets>`
- Emscripten: `B2 toolset=emscripten <targets>`
- "the five local lanes" means all of the above over the task's targets (incremental while
  iterating; `-a` only in the delivery).
- MSVC, the essential set (owner's rule): `$W/heavy.sh primitives $W/msvc-lane/run-lane.sh <14.3|14.5> --tree $W/primitives/lane-tree [--arch arm64] -- <targets>`,
  read with `$W/msvc-lane/summarize.sh <14.3|14.5> <console>` (`new failures:` empty): x64 debug
  on 14.3 and 14.5 over the task's targets; arm64 on 14.5 only for the DIT and timing tests
  (`libs/crypto/test//timing libs/crypto/test//timing_sodium libs/crypto/test//timing_coverage_sodium libs/crypto/test//timing_coverage_bearssl libs/crypto/test//timing_coverage_secp256k1 libs/crypto/test//timing_coverage_openssl libs/crypto/test/constant_time//dudect`);
  no release. Commit, then `$W/primitives/refresh-tree.sh`, before a run: the lane tree is built
  from committed heads.
- The constant-time lane on Linux: `$W/heavy.sh primitives $W/primitives/ct-run/linux.sh crypto constant-time`;
  dudect natively on this Mac: `B2 toolset=clang variant=release libs/crypto/test/constant_time//dudect`
  then its run as the Jamfile's `dudect` target says.
- The generator: `python3 libs/crypto/doc/tables/generate.py` (and `--check`); the superproject's
  fixtures: `python3 tools/test/crypto_jamfiles_test.py`; the third party's: `python3 tools/test/third_party_test.py`.
- A whole library from scratch, the full lints and the MSVC lane are heavy: only through
  `$W/heavy.sh primitives <command>`.

**Which lanes a task runs (owner's rule):** a task's first implementation runs the five local
lanes over its targets, MSVC 14.3 and 14.5 x64 debug over its targets when its "Lanes" line names
MSVC, arm64 14.5's timing set when it adds or changes a guarded function, and the constant-time
lane or dudect when its "Lanes" line names them. A fix round (review findings, a failing lane)
runs only the affected tests on one lane (native clang debug) and the lint, plus a special lane
(MSVC, constant-time, dudect) only when the fix changed that lane's subject. Every lane runs
again on the final head (Task 13).

**The lint step of every task:** commit, then
`$W/primitives/lint.sh $W/primitives/lint-task<N>.log <every file the task touched, superproject-relative>`
(the macOS half, clang-format's check and clang-tidy from `.local/wasi-sdk/bin/` over the files'
translation units of the compilation database, then the Linux lint, `$W/linux-lint/run.sh --files`
on the lane tree, through heavy.sh); fix every finding of one run in the task's own commit
(`crypto: ... lint fix`), run once more; a task reaches review lint-clean. Format C++ first with
`.local/wasi-sdk/bin/clang-format -i <files>`. Deleted files are not passed.

## Preflight (the controller, before Task 1)

- [ ] crypto's `formats`, codecs' Q1 and crypto's `hpke` are merged: `git -C $W/webcpp fetch origin`
  shows the superproject's `origin/main` with `libs/crypto` at a `main` that holds
  `include/webcpp/crypto/formats.hpp` and `error::message_limit_reached = 21`. If hpke is not
  merged, the stream still takes 22 (design R12) and says so in `reference/STATUS.md`.
- [ ] `$S`: `git -C $W/webcpp worktree add $W/primitives/webcpp -b crypto/primitives origin/main`;
  `git -C $S submodule update --init libs/config libs/secure libs/codecs libs/hash libs/crypto libs/asio`
  and the third-party submodules crypto's tests name (`third_party/libs/wycheproof`, `bips`,
  `secp256k1`, `bearssl`, `libsodium`, `openssl`, `xkcp`, Boost); `ln -sfn $W/webcpp/.local $S/.local`;
  `git -C $S/libs/crypto switch -c crypto/primitives`.
- [ ] Record in a new `reference/STATUS.md` of this change the base SHAs: superproject, crypto,
  hash, codecs, secure, config.
- [ ] The stream's tools (not committed), copied from `$W/formats/` with `formats` -> `primitives`:
  `refresh-tree.sh` (its loop over `crypto` alone), `lint.sh`, `ct-run/linux.sh` and `inside.sh`
  (container `ct-primitives`, volume `ct-primitives-work`). Check `lint.sh` on Task 1's files
  before dispatching Task 2.

## Global Constraints

- English in files; never the em dash character, use "-"; commit messages with no trailer at all;
  never hand-edit CHANGELOG.md or generated files (`doc/generated/*`, `doc/llms.txt`,
  `detail/capabilities.hpp`, `detail/defaults.hpp`, the defaults' aliases in `build.jam`,
  `test/capabilities_test.cpp`: change `doc/tables/crypto.json` or the generator and run it);
  "Copyright (c) 2026 WebCpp.org" BSL-1.0 headers; heavy work only through heavy.sh; flaky tests
  and lint warnings are defects to fix; measurements only from release builds; never contact
  upstream projects; merge origin/main into branches, never rebase; no GitHub CI run until the
  final one.
- Commit subjects in each repository's style: `crypto: ...`; superproject
  `libs/crypto: the gitlink at <what> (<sha>)`, `tools: ...`, `third_party: ...`,
  `guidelines: ...`. Never `git add -A` or `git add libs` in the superproject.
- Names, verbatim from the design: `families::chacha20`, `ciphers::basic_chacha20<Family, Backend>`,
  `ciphers::chacha20<Backend>`, `from_key`, `apply_keystream`, `async_from_key`,
  `async_apply_keystream`, `counter_type`, `block_size`, `max_message_size`, the concept
  `unauthenticated_encryption::stream_cipher` and the free `unauthenticated_encryption::apply_keystream`, `unauthenticated_encryption::async_apply_keystream`
  (owner decision 5; the namespace holds no algorithm), `error::counter_overflow = 22`, `detail::stream_state`, `detail::stream_engine`,
  `detail::stream_family`, `detail::stream_sizes`, `detail::refuse_stream_cipher_on_asynchronous_backend`,
  `detail::counter_overflows` (owner decision 7; the concept's shape members `nonce_size`,
  `block_size`, `counter_type`, never ChaCha20's 12, 64 and `std::uint32_t` in the concept, the free
  forms or the helper), the test-only `webcpp::test::stand_in_stream_cipher`,
  the alias `/webcpp/crypto//chacha20-default`; parameters `key_bytes`, `nonce_bytes`,
  `data_bytes`, `initial_counter`; every public name spelled out; no two-word naming rule.
- Poly1305's names, verbatim from the design (owner decision 6, D11 to D16): `families::poly1305`,
  `authenticators::poly1305<Backend>` (no `basic_poly1305`, no constructor), `key_size`, `tag_size`,
  `result_type` (`boost::hash2::digest<16>`), the static `authenticate`, `verify`,
  `async_authenticate`, `async_verify`; the namespace `single_use_key_authentication` with the
  concept `single_use_key_authenticator` and the free `authenticate<A>`, `verify<A>`,
  `async_authenticate<A>`, `async_verify<A>`; `detail::authenticator_engine`,
  `detail::authenticator_refusal`, `detail::refuse_single_use_key_authenticator_on_asynchronous_backend`;
  the alias `/webcpp/crypto//poly1305-default`; parameters `key_bytes`, `message_bytes`,
  `tag_bytes`. No `from_key` and no keyed object (R21); no new error value (R23).
- `ciphers::chacha20_poly1305` keeps calling each backend's combined function: the composition of
  Task 9 is a test (`test/support/composition_checks.hpp`), never a code path of `include/` (R27).
- Nothing existing changes name or behaviour: ChaCha20-Poly1305, the AEAD contract, the boxes, the
  error values 1 to 21. The only existing text that changes is `crypto::async_from_key`'s refusal
  (it now names a stream cipher too) and its message test; `crypto::from_key`'s refusal, which
  Poly1305 meets, is unchanged.
- Exceptions (the owner's standing rule): every library builds without exceptions and may throw
  where they are available; the cipher's functions are `noexcept` (no allocator is involved);
  every test runs with exceptions on and off (`crypto-run`).
- The guard: every new function holds `secure::timing_guard` first (`secure::timing_guard const
  timing_scope;`) and joins its backend's timing coverage test; every wipe is
  `secure::erase_secret`.
- `nodiscard-results` (crypto's `meta/lint.json`): every function of `include/` that returns
  `boost::system::result` is `[[nodiscard]]`.
- Every new message test has its `crypto.json` entry (`fixes`) and, where MSVC builds it, its
  `test/msvc/` twin, in the same commit; every new test its `crypto.json` operation's `tests`;
  the generator names what is missing.
- NIP-44 stays out of `include/`: its composition lives in `test/support/nip44.hpp` alone.
- A Poly1305 tag is compared only with `secure::constant_time_equal`, never `==`, `memcmp` or a
  backend's own verify; the computed tag is wiped and the verdict declassified where crypto first
  branches on it (D12).
- The owner's VM: never shut it down, suspend or reconfigure it; `$W/msvc-lane/known-failures.txt`
  is never edited.

## Review Focus

1. **The counter's end on libsodium.** 65 bytes at initial counter 2^32 - 1, 64 bytes at
   2^32 - 1, and 192 bytes (3 blocks) at 2^32 - 3. Expected: the first `counter_overflow` with the
   data untouched and no abort (libsodium's `sodium_misuse` has the same bound), the others
   accepted and equal across backends. Task 3 pins it on libsodium,
   Task 4 on BearSSL and OpenSSL and their agreement.
2. **The nonce and the data overlapping.** The nonce a span over the data's first 12 bytes, and
   over bytes 20 to 31. Expected: the keystream of the original nonce on every backend (R5). Task 3
   and Task 4 pin it.
3. **A moved-from object, and an error completion's object.** `apply_keystream` on the source of a
   move, on the empty object `async_from_key` completes with after `invalid_key_size`. Expected:
   `invalid_state`, data untouched. Tasks 3 and 5.
4. **OpenSSL's IV and its pieces.** A call from counter 2^32 - 2 over 128 bytes, a call of more
   than 2^30 bytes on a 64-bit native build (2^30 + 64, two pieces, in the release agreement run
   only, R18), a second call after the first on the same object with another counter. Expected: the
   bytes of libsodium. Task 4.
5. **The browser's refusal is the one error.** `apply_keystream`, the free form, `async_from_key`
   and `async_apply_keystream` on the stand-in backend. Expected: the build stops with the
   stream cipher's refusal alone (`alone` in each message test). Task 5.
6. **Poly1305's `verify` on a mismatch and on a backend's failure.** A tag with its last bit
   flipped, a tag of 15 and 17 bytes, a key of 31 bytes with a tag of 15, and OpenSSL with
   `WEBCPP_CRYPTO_OPENSSL_MEMORY_RESOURCE` and the adapter not installed. Expected:
   `authentication_failed`, `invalid_tag_size`, `invalid_key_size`, `memory_functions_not_installed`
   (never `authentication_failed`); the computed tag wiped in every path. Tasks 8 and 9.
7. **Poly1305's empty message and the key's single copy.** The empty message with a null `data()`
   on both backends gives s; no `std::array` of the key in crypto's code (grep the engine and the
   class). Tasks 8 and 9.
8. **Poly1305 on BearSSL and on the browser.** `poly1305<backends::bearssl>::authenticate` and
   every form on the stand-in backend. Expected: the generated refusal naming libsodium and OpenSSL,
   and the browser's refusal, each alone. Tasks 8 and 9.
9. **The composition matrix against the AEAD.** Section 2.8.2's vector and a random case with aad
   of 17 bytes and a message of 65 bytes in every one of the 18 combinations (BearSSL's raw ChaCha20
   with OpenSSL's Poly1305 against libsodium's AEAD among them), and a deliberately broken cell in a
   scratch run. Expected: the composed ciphertext and tag equal `chacha20_poly1305<A>`'s seal byte
   for byte; the broken cell's message names its three backends; `aead.hpp` and the backends' AEAD engines
   unchanged by the branch (`git diff` names none of their lines). Task 9.

## The files

| File | Holds | Task |
| --- | --- | --- |
| `include/webcpp/crypto/error.hpp` | `counter_overflow = 22` and its message | 2 |
| `include/webcpp/crypto/ciphers/stream_cipher.hpp` | `families::chacha20`'s definition, `detail::stream_family`, `detail::stream_sizes`, the primary `detail::stream_state` and `stream_engine` with the generated refusal, `basic_chacha20`; it includes the concept's header | 3 |
| `include/webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp` | the concept `unauthenticated_encryption::stream_cipher` (the algorithm's own shape, owner decision 7), `detail::counter_overflows`, the free `apply_keystream` and its catch-all; no backend, no cipher | 3 |
| `include/webcpp/crypto/config.hpp` | the namespace `unauthenticated_encryption` declared | 3 |
| `include/webcpp/crypto/ciphers/chacha20.hpp` | the alias `chacha20<Backend>`, the default backend's include, the concept checks | 3 |
| `include/webcpp/crypto/detail/engines.hpp` | the declarations of `stream_state` and `stream_engine` | 3 |
| `include/webcpp/crypto/backends/{sodium,bearssl,openssl}.hpp` | each backend's `stream_state` and `stream_engine` | 3, 4 |
| `include/webcpp/crypto/detail/asynchronous.hpp` | `refuse_stream_cipher_on_asynchronous_backend` | 5 |
| `include/webcpp/crypto/async.hpp` | the members' definitions, the free `unauthenticated_encryption::async_apply_keystream`, `crypto::async_from_key`'s branch | 5 |
| `test/support/stream_cipher_checks.hpp` | RFC 8439's vectors and the contract's checks every backend's test runs | 3 |
| `test/stream_cipher_shape_test.cpp` | the test-only `stand_in_stream_cipher` (8-byte nonce, 16-byte block, `std::uint8_t` counter) through the concept, the free forms and `detail::counter_overflows` (owner decision 7) | 3, 5 |
| `test/support/nip44.hpp` | the tests' NIP-44 composition | 6 |
| `include/webcpp/crypto/authenticators/poly1305.hpp` | `families::poly1305`'s definition, `detail::authenticator_refusal`, the primary `detail::authenticator_engine` with the generated refusal, `authenticators::poly1305`; it includes the concept's header and the default's backend | 8 |
| `include/webcpp/crypto/single_use_key_authentication/authenticator.hpp` | the concept `single_use_key_authenticator`, the free `authenticate` and `verify` and their catch-alls; no backend, no algorithm | 8 |
| `include/webcpp/crypto/config.hpp` | the namespaces `authenticators` and `single_use_key_authentication` declared | 8 |
| `include/webcpp/crypto/detail/engines.hpp` | the declaration of `authenticator_engine` | 8 |
| `include/webcpp/crypto/backends/{sodium,openssl}.hpp` | each backend's `authenticator_engine<families::poly1305, B>` | 8, 9 |
| `include/webcpp/crypto/detail/asynchronous.hpp`, `include/webcpp/crypto/async.hpp` | Poly1305's refusal, its static members' definitions, the free asynchronous forms | 9 |
| `test/support/authenticator_checks.hpp` | RFC 8439's Poly1305 vectors, the portable reference, the contract's checks | 8 |

---

### Task 1: The NIP-44 vectors as test data (superproject)

Model tier: standard. Covers tasks.md 1.1; design D9, R13.

**Files (superproject):**
- Modify: `.gitmodules`, `third_party/Jamfile` (a `nip44` alias after `bips`', the same shape as
  `wycheproof`'s), `CODING-GUIDELINES.md` (the third-party table's row), `tools/test/third_party_test.py`
  (the pin's test, as `test_wycheproof_is_pinned`).
- Create: the submodule `third_party/libs/nip44`.

- [ ] **Step 1: Check the licence and the file before adding anything.** Clone
  `https://github.com/paulmillr/nip44` into a fresh scratch directory (data, never built); read its
  licence file at the commit of its default branch's head and record the commit, its date and the
  licence; compute `shasum -a 256 nip44.vectors.json` and compare it with the SHA-256 that NIP-44's
  text (`44.md` of nostr-protocol/nips, read on github.com) states for the vectors. Stop and report
  to the controller if the licence is not one CODING-GUIDELINES' chapter 5 accepts for test data
  or if the hashes differ; the controller asks the owner.
- [ ] **Step 2: Write the failing test.** `third_party_test.py` gains `test_nip44_is_pinned`: the
  gitlink of `third_party/libs/nip44` is the recorded commit, and `.gitmodules` names it with
  `shallow = true`.
- [ ] **Step 3: Run, expect failure.** `python3 tools/test/third_party_test.py`: the gitlink is
  missing.
- [ ] **Step 4: Add it.** `git submodule add --depth 1 https://github.com/paulmillr/nip44 third_party/libs/nip44`,
  checked out at the recorded commit; `.gitmodules` `shallow = true`. `third_party/Jamfile`:

```jam
# paulmillr/nip44 (<licence>), the vectors NIP-44 version 2's text pins by
# SHA-256: test data, never compiled. A test that names nip44 reads
# nip44.vectors.json from the directory WEBCPP_TEST_NIP44 names, with forward
# slashes, the directory given to wasmtime on WASI (webcpp.data), and runs
# again when the file changes.
path-constant NIP44 : libs/nip44 ;
.nip44 = [ regex.replace $(NIP44) "\\\\" "/" ] ;

rule nip44-checked-out ( properties * )
{
    if ! [ path.exists [ path.native $(NIP44)/nip44.vectors.json ] ]
    {
        errors.user-error "third_party/libs/nip44 is not checked out: it holds no"
            "nip44.vectors.json. Check it out with `git submodule update"
            "--init third_party/libs/nip44`." ;
    }
}

alias nip44 : : <conditional>@nip44-checked-out : :
    <define>"\"WEBCPP_TEST_NIP44=\\\"$(.nip44)\\\"\""
    [ webcpp.data $(NIP44) ]
    <dependency>$(NIP44)/nip44.vectors.json ;
explicit nip44 ;
```

  The guidelines' row: "`nip44` | paulmillr/nip44 at `<commit>` (<date>), shallow, test data:
  crypto's tests read `nip44.vectors.json`, NIP-44 version 2's vectors, whose SHA-256 NIP-44's
  text states, under the directory its define `WEBCPP_TEST_NIP44` gives, on every target (wasmtime
  is given it, `webcpp.data`) | <licence>".
- [ ] **Step 5: Run.** `python3 tools/test/third_party_test.py`; `python3 tools/test/doc_test.py`
  if it checks the guidelines' table. Expected: pass.
- [ ] **Step 6: Commit, lint.** `third_party: NIP-44 version 2's vectors (paulmillr/nip44 at <commit>), test data for crypto's ChaCha20`. Lint step over the Jamfile, the guidelines and the test.

**Lanes:** the tools' tests only (no C++).

---

### Task 2: The error value `counter_overflow`

Model tier: fast. Covers tasks.md 1.2; design D7, R12.

**Files (libs/crypto):** modify `include/webcpp/crypto/error.hpp`, `test/error_test.cpp`,
`doc/errors.adoc`.

**Interfaces:**
- Produces:

```cpp
enum class error : int {
    // ... 1 to 21 unchanged
    /**
     * A stream cipher's data that needs more blocks than its counter has left after the initial
     * counter: RFC 8439's ChaCha20 has a 32-bit block counter, 256 GiB of keystream from counter 0.
     */
    counter_overflow = 22,
};
// message_of: "the data needs more blocks than the stream cipher's counter has left after the initial counter"
```

- [ ] **Step 1: Write the failing test.** `error_test.cpp`: `error::counter_overflow` is 22, its
  message the text above, its category `webcpp.crypto`, and `make_error_code` round-trips it, as
  the test does for the others.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//error`: no member
  `counter_overflow`.
- [ ] **Step 3: Implement** the value, its message, the errors page's row.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test//error`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: error::counter_overflow (22), a stream cipher's counter exhausted`. Lint step.

**Lanes:** the five local lanes over the error test.

---

### Task 3: ChaCha20, its contract and its concept, on libsodium

Model tier: most capable (a new public type, its contract, the generated table). Covers tasks.md
2.1; design D1 to D5, D9, R1 to R9, R15, R17, R19, R28 (owner decision 7).

**Files:**
- Create (libs/crypto): `include/webcpp/crypto/ciphers/stream_cipher.hpp`,
  `include/webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp`,
  `include/webcpp/crypto/ciphers/chacha20.hpp`, `test/support/stream_cipher_checks.hpp`,
  `test/chacha20_sodium_test.cpp`, `test/stream_cipher_concepts_test.cpp`,
  `test/stream_cipher_shape_test.cpp`, the message tests
  `test/messages/{chacha20_not_a_family,chacha20_unknown_backend,chacha20_on_ctaes,chacha20_default_not_linked,chacha20_header_not_included,apply_keystream_not_a_stream_cipher}/`
  and their `test/msvc/` twins.
- Modify (libs/crypto): `include/webcpp/crypto/detail/engines.hpp`,
  `include/webcpp/crypto/config.hpp` (declares `namespace webcpp::crypto::unauthenticated_encryption {}`,
  documented as the home of encryption that authenticates nothing, for protocols that bring their
  own authentication), `meta/include-boundaries.json` (if it lists the purpose namespaces'
  directories: `unauthenticated_encryption/` with `secret_key_encryption/`'s rule, no backend and
  no cipher header),
  `include/webcpp/crypto/backends/sodium.hpp`, `include/webcpp/crypto.hpp` (the convenience header
  includes `ciphers/chacha20.hpp` where it includes `chacha20_poly1305.hpp`), `test/Jamfile`,
  `test/messages/Jamfile`, `test/msvc/Jamfile`, `test/Jamfile`'s header list (the headers that
  compile alone), `test/support/timing_coverage.hpp` (`cover_stream_cipher`,
  `cover_stream_cipher_free_forms`), `test/timing_coverage_sodium_test.cpp`,
  `test/allocation_sodium_test.cpp`, `doc/tables/crypto.json`, `AGENTS.md` (ten traits); then the
  generator's outputs.
- Create (superproject): `tools/test/fixtures/crypto_jamfiles/chacha20_default/` (its `Jamfile`
  and `app.cpp`, as `chacha20_poly1305_default`'s).

**Interfaces:**
- Consumes: Task 2's `counter_overflow`.
- Produces (design D1, D3; the bodies follow `basic_chacha20_poly1305`'s line by line):

```cpp
// <webcpp/crypto/ciphers/stream_cipher.hpp>
namespace webcpp::crypto::families {
struct chacha20 {
    static constexpr std::size_t key_size = 32;
    static constexpr std::size_t nonce_size = 12;
    static constexpr std::size_t block_size = 64;
    using counter_type = std::uint32_t;
    static constexpr std::uint64_t max_message_size = std::uint64_t{1} << 38U;
};
}
namespace webcpp::crypto::detail {
template <class Family> inline constexpr bool stream_family = false;
template <> inline constexpr bool stream_family<families::chacha20> = true;
template <class Family, bool = stream_family<Family>> struct stream_sizes : Family {};
template <class Family> struct stream_sizes<Family, false> { /* placeholders, counter_type std::uint32_t */ };
template <class Family, class Backend> struct stream_state {};
template <class Family, class Backend> struct stream_refusal {};
template <class Backend> struct stream_refusal<families::chacha20, Backend> {
    WEBCPP_CRYPTO_DETAIL_REFUSE_CHACHA20(Backend);
};
template <class Family, class Backend>
struct stream_engine : stream_refusal<Family, Backend> {
    // init, apply -> error::backend_failure (fail closed); move, reset empty: never called.
};
}
namespace webcpp::crypto::ciphers {
template <class Family, class Backend> class basic_chacha20;    // design D1's members
}
// <webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp>, which ciphers/stream_cipher.hpp includes
// (as ciphers/aead.hpp includes secret_key_encryption/aead.hpp); config, secure and System only.
// Nothing in it names ChaCha20's 12, 64 or std::uint32_t (owner decision 7):
namespace webcpp::crypto::detail {
// design D3's body: blocks = ceil(data_size / BlockSize) in 64 bits, true exactly when
// blocks != 0 && blocks - 1 > max(Counter) - initial_counter (no sum that can wrap).
template <std::size_t BlockSize, std::unsigned_integral Counter>
    requires(BlockSize > 0 && std::numeric_limits<Counter>::digits <= 64)
[[nodiscard]] constexpr bool counter_overflows(std::uint64_t data_size, Counter initial_counter) noexcept;
}
namespace webcpp::crypto::unauthenticated_encryption {
// design D3: key_size, nonce_size, block_size (> 0), counter_type (std::unsigned_integral, at most
// 64 bits), from_key, apply_keystream; the algorithm's own shape, never ChaCha20's.
template <class Cipher> concept stream_cipher = /* design D3 */;
template <stream_cipher Cipher>
[[nodiscard]] boost::system::result<void> apply_keystream(Cipher& keyed_cipher,
    std::span<std::uint8_t const> nonce_bytes, std::span<std::uint8_t> data_bytes,
    typename Cipher::counter_type initial_counter) noexcept(noexcept(
        keyed_cipher.apply_keystream(nonce_bytes, data_bytes, initial_counter)));
// The catch-all, so that an AEAD or a block cipher given to it says what it is: its body is one
// static_assert(detail::dependent_false<Cipher>, "webcpp::crypto: unauthenticated_encryption::apply_keystream takes a stream
// cipher (ciphers::chacha20); an AEAD seals and opens through secret_key_encryption::aead.");
template <class Cipher, class... Arguments>
    requires(!stream_cipher<Cipher>)
void apply_keystream(Cipher& keyed_cipher, Arguments&&... arguments) noexcept;
}
// <webcpp/crypto/ciphers/chacha20.hpp>
namespace webcpp::crypto::ciphers {
template <class Backend = default_backend_t<families::chacha20>>
using chacha20 = basic_chacha20<families::chacha20, Backend>;
static_assert(stream_cipher<chacha20<detail::concept_check_backend>>);
static_assert(!secret_key_encryption::aead::cipher<chacha20<detail::concept_check_backend>>);
}
// <webcpp/crypto/detail/engines.hpp>: template <class Family, class Backend> struct stream_state;
//                                     template <class Family, class Backend> struct stream_engine;
//   (apply takes std::span<std::uint8_t const, Family::nonce_size> and typename Family::counter_type)
// <webcpp/crypto/backends/sodium.hpp>:
template <> struct stream_state<families::chacha20, backends::sodium> { std::array<unsigned char, 32> key{}; };
template <> struct stream_engine<families::chacha20, backends::sodium> {
    [[nodiscard]] static boost::system::result<void> init(state&, std::span<std::uint8_t const> key_bytes) noexcept;
    [[nodiscard]] static boost::system::result<void> apply(state&, std::span<std::uint8_t const, 12> nonce_bytes,
        std::uint32_t initial_counter, std::span<std::uint8_t> data_bytes) noexcept;   // crypto_stream_chacha20_ietf_xor_ic, in place
    static void move(state& target, state& source) noexcept;
    static void reset(state&) noexcept;
};
```

  `apply_keystream`'s body (design D2): the guard; (Task 5 inserts here the refusal on a backend
  that completes by itself, with its tests); `invalid_state`; `invalid_nonce_size`; the overflow
  check

```cpp
if (detail::counter_overflows<block_size>(data_bytes.size(), initial_counter)) {
    return error::counter_overflow;      // for ChaCha20: blocks > 2^32 - initial_counter, as before
}
```

  (the helper divides before it rounds up, so no size a span holds wraps it); then empty data
  returns success; then the nonce copied into a `std::array<std::uint8_t, nonce_size>`; then `engine::apply`; on its failure `secure::erase_secret(data_bytes)`.

- [ ] **Step 1: Write the failing tests.**
  - `stream_cipher_checks.hpp`, `template <class Cipher> void check_stream_cipher()`, run by
    `chacha20_sodium_test.cpp` on `ciphers::chacha20<backends::sodium>` (and by Task 4's on the
    others), with RFC 8439's bytes typed in hex in the header: section 2.3.2's key, nonce and
    counter 1 over 64 zero bytes give the section's serialized block; section 2.4.2's plaintext
    (114 bytes) at counter 1 gives its ciphertext and back; Appendix A.1's test vectors 1 to 5
    (keystream of 64 zero bytes at each vector's counter); Appendix A.2's vectors 1 to 3 (counters
    0, 1 and 42). The guards: a 31- and a 33-byte key `invalid_key_size`; nonces of 0, 8, 11, 13
    and 24 bytes `invalid_nonce_size` with the data untouched; a moved-from object
    `invalid_state`; `invalid_state` before `invalid_nonce_size` (both wrong). The counter:
    64 bytes at 2^32 - 1 accepted and equal to the RFC block function's output computed by the
    test's own portable reference (a 30-line ChaCha20 block in the support header, written from
    RFC 8439 section 2.3's pseudocode, used for the boundary cells the RFC has no vector for), 65
    bytes at 2^32 - 1 `counter_overflow` with the data untouched, 128 bytes at 2^32 - 2 accepted;
    0 bytes at 2^32 - 1 accepted. The stream continued: 128 bytes from counter 7 equal 64 from 7
    then 64 from 8. The nonce inside the data (Review Focus 2). Empty data with a null `data()`.
    The key as a `secure::secret<32>` lvalue, given by `bytes()`. Moving: the target works, the
    source refuses, a self-move assignment keeps the key.
  - `stream_cipher_concepts_test.cpp`: `unauthenticated_encryption::stream_cipher<ciphers::chacha20<>>`;
    `!secret_key_encryption::aead::cipher<ciphers::chacha20<>>`;
    `!secret_key_encryption::authenticated_box<ciphers::chacha20<>>`;
    `!unauthenticated_encryption::stream_cipher<ciphers::chacha20_poly1305<>>`, `<ciphers::gcm<ciphers::aes256<>>>`,
    `<ciphers::aes256<>>`, `<secret_key_encryption::secretbox<>>`; `crypto::from_key<ciphers::chacha20<>>(key)`
    and the member give objects whose `apply_keystream` and `unauthenticated_encryption::apply_keystream` give the same
    bytes; a generic function over `stream_cipher` (the guide's tagged snippet, `tag=generic`).
  - `stream_cipher_shape_test.cpp` (owner decision 7; no backend linked): the test-only
    `webcpp::test::stand_in_stream_cipher`, as the other stand-ins of crypto's tests are, with
    `key_size` 16, `nonce_size` 8, `block_size` 16, `counter_type` `std::uint8_t`, `from_key`, and an
    `apply_keystream` that refuses `invalid_nonce_size`, then calls
    `detail::counter_overflows<block_size>` for `counter_overflow`, then XORs a keystream of its own
    (each byte a function of the key, the nonce, the block's counter and the byte's place).
    Compile time: `static_assert(unauthenticated_encryption::stream_cipher<stand_in_stream_cipher>)`;
    a `requires` expression that `unauthenticated_encryption::apply_keystream(cipher, nonce, data,
    std::uint8_t{})` is well formed and gives `result<void>`; `static_assert`s of
    `detail::counter_overflows`: `<16>` with `std::uint8_t` 16 bytes at 255 false, 17 at 255 true,
    4096 from 0 false, 4097 from 0 true; `<64>` with `std::uint32_t` 64 bytes at 2^32 - 1 false, 65
    true, 128 at 2^32 - 2 false, 0 at 2^32 - 1 false; `<64>` with `std::uint64_t` 65 bytes at
    2^64 - 1 true, 2^64 - 1 bytes from 0 false. Run time: the free form and the member give the same
    bytes; 16 bytes at counter 255 accepted; 17 bytes at 255 `counter_overflow` and a 12-byte nonce
    `invalid_nonce_size`, each with the data untouched; `crypto::from_key<stand_in_stream_cipher>`
    makes one. Register `crypto-run stream_cipher_shape : stream_cipher_shape_test.cpp ;` and list it
    in the operation's `tests`.
  - Message tests (each `webcpp.compile-diagnostic ... : native wasip2 wasip3 : alone`, clang's
    `-verify` text on one line): `chacha20_not_a_family` (`basic_chacha20<families::chacha20_poly1305, backends::sodium>`:
    "webcpp::crypto: ciphers::basic_chacha20 takes a stream family: families::chacha20.");
    `chacha20_unknown_backend`, `chacha20_on_ctaes`, `chacha20_default_not_linked`,
    `chacha20_header_not_included` (the generated texts, copied from `capabilities.hpp` after
    Step 3's generator run, as the ChaCha20-Poly1305 twins are); `apply_keystream_not_a_stream_cipher`.
    Each with its `test/msvc/<name>/` twin (`Jamfile`, `app.cpp`) as `chacha_on_ctaes`'s.
  - `timing_coverage_sodium_test.cpp`: `webcpp::test::cover_stream_cipher<crypto::ciphers::chacha20<sodium>>("chacha20", "sodium")`,
    which calls `from_key`, `apply_keystream`, `crypto::from_key` and `unauthenticated_encryption::apply_keystream`
    and checks each entered its guard (`cover_aead`'s pattern; Task 5 adds the asynchronous
    two to it).
  - `allocation_sodium_test.cpp`: `from_key` and `apply_keystream` of 1 KiB allocate nothing.
  - The superproject fixture `chacha20_default`: an `app.cpp` that applies RFC 8439 section 2.4.2
    with `ciphers::chacha20<>` and a Jamfile with `/webcpp/crypto//crypto /webcpp/crypto//chacha20-default`.
  Register the tests in `test/Jamfile` (`crypto-run chacha20_sodium : chacha20_sodium_test.cpp : <library>/third_party//sodium ;`,
  `crypto-run stream_cipher_concepts : stream_cipher_concepts_test.cpp : <library>/third_party//sodium ;`)
  and in `crypto.json` (the operation's `tests`, the `fixes`, the `fixtures`).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//chacha20_sodium`:
  `ciphers/chacha20.hpp` not found.
- [ ] **Step 3: Implement.** `crypto.json` first: the family `chacha20` (design D5; `default`:
  `{"targets": ["native", "wasip2", "wasip3", "emscripten"], "backend": "sodium", "tests":
  ["chacha20_sodium", "default_backend_none_linked"], "why": "ChaCha20-Poly1305's default, so that
  a program that uses both links one library; libsodium's own C code, constant time, the same on
  every target ({libsodium-stream})"}` with the source `libsodium-stream` added; `backends`:
  `sodium` alone in this task, `bearssl` and `openssl` in Task 4), the operation entry in
  `ciphers`, the namespace `unauthenticated_encryption` in `namespaces` (owner decision 5; its
  free forms' operation entry there), the fixture; run the generator, which writes the forward declaration, the refusal
  macro, the default, the alias and the capabilities test. `default_backend_none_linked`'s test
  gains `chacha20`'s cell if the generator asks. Then the headers and the engine; the engine:

```cpp
[[nodiscard]] static boost::system::result<void> apply(
    state& engine_state, std::span<std::uint8_t const, 12> nonce_bytes, std::uint32_t initial_counter,
    std::span<std::uint8_t> data_bytes) noexcept {
    read_canary(WEBCPP_CRYPTO_DETAIL_SODIUM_CANARY);
    // In place: libsodium's xor functions take the output equal to the input. Its own bound on the
    // counter (sodium_misuse) is the one basic_chacha20 checked, so it is never reached.
    if (crypto_stream_chacha20_ietf_xor_ic(data_bytes.data(), data_bytes.data(), data_bytes.size(),
                                           nonce_bytes.data(), initial_counter, engine_state.key.data()) != 0) {
        return error::backend_failure;
    }
    return {};
}
```

  with `#include <sodium/crypto_stream_chacha20.h>` beside the AEAD's includes. `AGENTS.md`'s
  traits line names `stream_state` and `stream_engine`. Rerun the generator.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test//chacha20_sodium
  libs/crypto/test//stream_cipher_concepts libs/crypto/test//stream_cipher_shape
  libs/crypto/test//timing_coverage_sodium
  libs/crypto/test//allocation_sodium libs/crypto/test//capabilities libs/crypto/test/messages`;
  `python3 libs/crypto/doc/tables/generate.py --check`; `python3 libs/crypto/doc/tables/generate_test.py`;
  `python3 tools/test/crypto_jamfiles_test.py`. MSVC 14.3 and 14.5 x64 debug over the new tests
  and `libs/crypto/test/msvc`; arm64 14.5's timing set. Expected: pass.
- [ ] **Step 5: Commit, lint.** crypto: `crypto: ciphers::chacha20, RFC 8439's raw stream cipher, its contract, the concept stream_cipher and its free form, on libsodium`; superproject: `tools: the crypto fixture chacha20_default`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 timing set.

---

### Task 4: BearSSL and OpenSSL, and the backends' agreement

Model tier: standard. Covers tasks.md 2.2; design D4, D9, R18.

**Files:**
- Modify (libs/crypto): `include/webcpp/crypto/backends/bearssl.hpp`,
  `include/webcpp/crypto/backends/openssl.hpp`, `test/Jamfile`, `test/timing_coverage_bearssl_test.cpp`,
  `test/timing_coverage_openssl_test.cpp`, `test/allocation_bearssl_test.cpp`,
  `test/allocation_openssl_test.cpp`, `doc/tables/crypto.json` (the two backends, their tests, the
  `lane` cells as D8 says, OpenSSL's `lane_note` as ChaCha20-Poly1305's); the generator's outputs.
- Create (libs/crypto): `test/chacha20_bearssl_test.cpp`, `test/chacha20_bearssl_portable_test.cpp`
  (the seam `WEBCPP_CRYPTO_DETAIL_BEARSSL_PORTABLE`, as `agreement_chacha_portable`'s Jamfile line
  sets it), `test/chacha20_openssl_test.cpp`, `test/agreement_chacha20_test.cpp`,
  `test/agreement_chacha20_portable_test.cpp`.

**Interfaces:**
- Consumes: Task 3's class, engine traits and `check_stream_cipher`.
- Produces:

```cpp
// backends/bearssl.hpp
template <> struct stream_state<families::chacha20, backends::bearssl> { std::array<std::uint8_t, 32> key{}; };
template <> struct stream_engine<families::chacha20, backends::bearssl> {
    // init: read_canary, copy; apply: read_canary,
    //   bearssl_chacha20()(engine_state.key.data(), nonce_bytes.data(), initial_counter, data_bytes.data(), data_bytes.size());
    //   (its returned counter is discarded); move: copy and wipe; reset: wipe.
};
// backends/openssl.hpp
template <> struct stream_state<families::chacha20, backends::openssl> { EVP_CIPHER_CTX* context = nullptr; };
template <> struct stream_engine<families::chacha20, backends::openssl> {
    // init: openssl_context(made_context, "ChaCha20", key_bytes, ...) as ChaCha20-Poly1305's, with no IV.
    // apply: std::array<unsigned char, 16> iv: bytes 0-3 initial_counter little-endian, 4-15 the nonce;
    //   EVP_CipherInit_ex(context, nullptr, nullptr, nullptr, iv.data(), 1) == 1 (as GCM's engine), else backend_failure;
    //   then EVP_CipherUpdate(context, out, &written, in, piece) over pieces of 2^30 bytes (whole blocks, the last shorter),
    //   each written == piece, else backend_failure; no EVP_CipherFinal (a stream cipher has no final block).
    // move: the pointer; reset: EVP_CIPHER_CTX_free, then wipe the state.
};
```

  Read `openssl_context`'s parameters in `backends/openssl.hpp` (it is GCM's and
  ChaCha20-Poly1305's helper) and pass what a cipher without a tag needs; if it insists on an
  AEAD's IV length, the engine calls `EVP_CIPHER_fetch(nullptr, "ChaCha20", nullptr)`,
  `EVP_CIPHER_CTX_new` and `EVP_CipherInit_ex(context, cipher, nullptr, key, nullptr, 1)` itself,
  with the memory functions' check `openssl_context` does, and frees the fetched cipher.

- [ ] **Step 1: Write the failing tests.** `chacha20_bearssl_test.cpp`, its portable twin and
  `chacha20_openssl_test.cpp` call `check_stream_cipher<ciphers::chacha20<B>>()`.
  `agreement_chacha20_test.cpp` (`test/support/agreement.hpp`'s generator, as `agreement_chacha`):
  2000 random cases per run of key, nonce, initial counter (0, 1, a random 32-bit value capped so
  that the case fits, `2^32 - blocks`) and length (0 to 1024 bytes, 63, 64, 65, 127, 128, 129,
  64 KiB), the three backends' outputs equal and equal to the support header's reference; two
  calls continuing by the counter equal one; the same object reused with several nonces and
  counters (OpenSSL's re-initialised IV); natively at release only, one case of 2^30 + 64 bytes
  (Review Focus 4; skipped where `size_t` is 32 bits or the build is debug). Its Emscripten and
  portable twins as `agreement_chacha`'s (Emscripten without OpenSSL). Timing coverage:
  `cover_stream_cipher<crypto::ciphers::chacha20<bearssl>>` and `<openssl>`. Allocation:
  `apply_keystream` allocates nothing on both; OpenSSL's `from_key` allocates through OpenSSL's
  memory functions only, as its ChaCha20-Poly1305 case says. Register all in `test/Jamfile` and
  `crypto.json`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//chacha20_bearssl`:
  the generated refusal "bearssl's ChaCha20 is in <webcpp/crypto/backends/bearssl.hpp>" is the
  one error, since no engine is specialised yet (or the generator's table still lacks BearSSL:
  "ChaCha20 has no backend of that name").
- [ ] **Step 3: Implement** the two engines and the `crypto.json` cells; rerun the generator.
- [ ] **Step 4: Run.** The five local lanes over the new tests, `libs/crypto/test//timing_coverage_bearssl
  libs/crypto/test//timing_coverage_openssl libs/crypto/test//allocation_bearssl
  libs/crypto/test//allocation_openssl libs/crypto/test//capabilities libs/crypto/test/messages`
  (the generated texts now name three backends: the message tests of Task 3 that pin them are
  updated in this commit); `generate.py --check`. MSVC 14.3 and 14.5 x64 debug over the new tests
  and `libs/crypto/test/msvc`; arm64 14.5's timing set. Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: ChaCha20 on BearSSL and OpenSSL, the three backends' agreement`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 timing set.

---

### Task 5: The asynchronous forms and the browser's refusal

Model tier: standard. Covers tasks.md 3.1; design D6, R10, R11, R28.

**Files:**
- Modify (libs/crypto): `include/webcpp/crypto/ciphers/stream_cipher.hpp` (the declarations, the
  refusal branch in every member), `include/webcpp/crypto/detail/asynchronous.hpp`,
  `include/webcpp/crypto/async.hpp` (its header comment's list, the definitions, the free form,
  `crypto::async_from_key`'s branch and refusal text), `test/support/timing_coverage.hpp`
  (`cover_async_stream_cipher`, called by `cover_stream_cipher`), the three timing coverage tests,
  `test/messages/async_from_key_*` whose text names what `async_from_key` takes,
  `test/stream_cipher_shape_test.cpp` (the stand-in gains `async_apply_keystream`, defined with
  `detail::complete_by_post` over its synchronous member), `test/Jamfile`,
  `doc/tables/crypto.json`.
- Create (libs/crypto): `test/async_stream_cipher_test.cpp`, the message tests
  `test/messages/{apply_keystream_asynchronous_backend,async_apply_keystream_asynchronous_backend,async_from_key_chacha20_asynchronous_backend}/`
  and their MSVC twins.

**Interfaces:**
- Consumes: Tasks 3 and 4.
- Produces:

```cpp
// detail/asynchronous.hpp
template <class Backend>
constexpr void refuse_stream_cipher_on_asynchronous_backend() noexcept {
    static_assert(!asynchronous_backend_v<Backend>,
                  "webcpp::crypto: WebCrypto has no ChaCha20: no form of the raw stream cipher, "
                  "synchronous or asynchronous, runs on the browser's backend; name a native "
                  "backend for it.");
}
// basic_chacha20 (declared in the class, defined in async.hpp with detail::complete_by_post, as
// basic_chacha20_poly1305's async_from_key and async_seal are):
template <class Executor, class CompletionToken>
static auto async_from_key(Executor const& completion_executor, std::span<std::uint8_t const> key_bytes,
                           CompletionToken&& completion_token);       // void(error_code, basic_chacha20)
template <class Executor, class CompletionToken>
auto async_apply_keystream(Executor const& completion_executor, std::span<std::uint8_t const> nonce_bytes,
                           std::span<std::uint8_t> data_bytes, counter_type initial_counter,
                           CompletionToken&& completion_token);       // void(error_code)
// async.hpp, namespace unauthenticated_encryption:
// (owner decision 7: it names no backend and reads only the algorithm's counter_type; it calls the member)
template <class Executor, stream_cipher Cipher, class CompletionToken>
auto async_apply_keystream(Executor const& completion_executor, Cipher& keyed_cipher,
                           std::span<std::uint8_t const> nonce_bytes, std::span<std::uint8_t> data_bytes,
                           typename Cipher::counter_type initial_counter, CompletionToken&& completion_token);
// crypto::async_from_key<Cipher>: accepts secret_key_encryption::aead::cipher, unauthenticated_encryption::stream_cipher
// or a secret box; refusal text: "webcpp::crypto: async_from_key takes an AEAD (a
// secret_key_encryption::aead::cipher), a stream cipher (a unauthenticated_encryption::stream_cipher) or a secret box:
// a crypto_box is made by from_keys."; a stream cipher on an asynchronous backend calls
// detail::refuse_stream_cipher_on_asynchronous_backend.
```

  Every member of `basic_chacha20` (`from_key`, `apply_keystream`, the two asynchronous members)
  checks `detail::asynchronous_backend_v<Backend>` right after its guard and calls the refusal,
  before naming any member of the engine (ruling P12 of part A, as `basic_chacha20_poly1305`
  does). The free synchronous and asynchronous forms name no backend (owner decision 7), so that a
  stream cipher of another shape works through them; they meet the refusal through the member they
  call, and the message tests' `alone` pins that it is still the one error.

- [ ] **Step 1: Write the failing tests.** `async_stream_cipher_test.cpp`, on libsodium (and
  BearSSL, OpenSSL where linked): with an `io_context` and a callback, `use_awaitable` (where the
  build has coroutines, as `async_aead_test`), `deferred`: `async_from_key` gives an object whose
  keystream is RFC 8439 section 2.4.2's; `async_apply_keystream`, member and free, gives the
  synchronous bytes; each completes through the executor, never inside the initiating call; an
  `invalid_key_size` completion's object refuses with `invalid_state`; `counter_overflow` and
  `invalid_nonce_size` complete with the data untouched. `stream_cipher_shape_test`: the free
  `async_apply_keystream` on the stand-in, with a callback, gives its synchronous bytes for 16 bytes
  at counter 255 and completes with `counter_overflow` for 17, the data untouched; a `requires`
  expression that it is well formed with `std::uint8_t`. The three message tests on a stand-in
  backend (`asynchronous_backend_v<stand_in_browser> = true`, the object a parameter, as
  `open_asynchronous_backend`), each `alone`; the updated text of `async_from_key`'s existing
  refusal tests. The timing coverage gains the two asynchronous forms on each backend. Register
  all.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//async_stream_cipher`:
  no member `async_from_key` in `basic_chacha20`.
- [ ] **Step 3: Implement** the declarations, the definitions, the refusal and its calls, the
  free form, `async_from_key`'s branch; `async.hpp`'s header comment lists the stream cipher's
  forms beside the AEADs' and boxes'. Rerun the generator (`crypto.json`'s operation lists
  `basic_chacha20::async_from_key`, `basic_chacha20::async_apply_keystream` and the free
  `async_apply_keystream`).
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test//async_stream_cipher
  libs/crypto/test//stream_cipher_shape libs/crypto/test//async_aead libs/crypto/test//timing_coverage_sodium
  libs/crypto/test//timing_coverage_bearssl libs/crypto/test//timing_coverage_openssl
  libs/crypto/test/messages`; `generate.py --check`. MSVC 14.3 and 14.5 x64 debug over these and
  `libs/crypto/test/msvc`; arm64 14.5's timing set. Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: ChaCha20's asynchronous forms, member and free, and its refusal on a backend that completes by itself`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 timing set.

---

### Task 6: NIP-44's end-to-end vectors

Model tier: standard. Covers tasks.md 4.1; design D9, R13.

**Files:**
- Create (libs/crypto): `test/support/nip44.hpp`, `test/chacha20_nip44_sodium_test.cpp`,
  `test/chacha20_nip44_bearssl_test.cpp`, `test/chacha20_nip44_openssl_test.cpp` (one `.cpp` per
  backend, crypto's rule; each a call of the support's `run_vectors<Cipher>()`).
- Modify (libs/crypto): `test/Jamfile` (each test names `/third_party//nip44`,
  `/third_party//secp256k1`, its backend, `/webcpp/hash//hash`, `/webcpp/codecs//codecs`),
  `doc/tables/crypto.json` (the tests in the operation's lists, the source `nip44` cited).

**Interfaces:**
- Consumes: Tasks 1, 3, 4; secp256k1's `basic_keypair::from_secret`, `public_key::from_bytes`,
  `agree` (the shared x, `secure::secret<32>`); webcpp::hash's `hkdf_extract<hmac_sha2_256>(salt,
  input_key_material)`, `hkdf_expand<hmac_sha2_256>(output, pseudorandom_key, application_info)`,
  `hmac_sha2_256`, `sha2_256`; codecs' `codecs::formats::base64` with `codecs::encode` and
  `codecs::decode`. Read each signature in its header before writing the support.
- Produces (test only, never in `include/`):

```cpp
namespace webcpp::test::nip44 {
// NIP-44 version 2, composed from webcpp's pieces as the NIP says.
template <class Cipher> boost::system::result<std::array<std::uint8_t, 32>> conversation_key(
    std::span<std::uint8_t const, 32> secret_key, std::span<std::uint8_t const, 32> peer_xonly);   // agree on 02||x, HKDF-Extract("nip44-v2")
struct message_keys { std::array<std::uint8_t, 32> chacha_key; std::array<std::uint8_t, 12> chacha_nonce;
                      std::array<std::uint8_t, 32> hmac_key; };                                 // wiped by the caller
message_keys derive_message_keys(std::span<std::uint8_t const, 32> conversation_key,
                                 std::span<std::uint8_t const, 32> nonce);                       // HKDF-Expand, 76 bytes
std::size_t padded_length(std::size_t plaintext_length);                                         // NIP-44's calc_padded_len
template <class Cipher> std::string encrypt(std::span<std::uint8_t const, 32> conversation_key,
    std::span<std::uint8_t const, 32> nonce, std::string_view plaintext);                        // base64 payload
template <class Cipher> boost::system::result<std::string> decrypt(
    std::span<std::uint8_t const, 32> conversation_key, std::string_view payload);               // MAC checked first
template <class Cipher> void run_vectors();   // the four valid sections of nip44.vectors.json
}
```

- [ ] **Step 1: Write the failing tests.** `run_vectors<Cipher>()` reads
  `WEBCPP_TEST_NIP44 "/nip44.vectors.json"` with Boost.JSON (as the Wycheproof readers do) and
  checks: every `v2.valid.get_conversation_key` entry (`sec1`, `pub2` -> `conversation_key`);
  every `v2.valid.get_message_keys.keys` entry under its `conversation_key` (`chacha_key`,
  `chacha_nonce`, `hmac_key`); every `v2.valid.calc_padded_len` pair; every
  `v2.valid.encrypt_decrypt` entry (`encrypt` gives `payload`, `decrypt` gives `plaintext`, and
  `conversation_key(sec2, pub(sec1))` gives the same conversation key); every
  `v2.valid.encrypt_decrypt_long_msg` entry (`pattern` repeated `repeat` times, the SHA-256 of the
  plaintext and of the payload). A count of each section's entries is printed and checked nonzero,
  so that a renamed key in the file fails the test instead of passing it empty. The `invalid`
  sections are not run (R13). The JSON keys are read as the pinned file names them; confirm them
  in the file before writing the reader.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//chacha20_nip44_sodium`:
  `test/support/nip44.hpp` not found.
- [ ] **Step 3: Implement** the support. ChaCha20 is `Cipher::from_key(keys.chacha_key)` and
  `apply_keystream(keys.chacha_nonce, padded, 0)`; the payload is `0x02 || nonce || ciphertext ||
  mac`; every key buffer is wiped with `secure::erase_secret` at the end of its scope.
- [ ] **Step 4: Run.** The five local lanes over the three tests (Emscripten without the OpenSSL
  one). MSVC 14.3 and 14.5 x64 debug over them. Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: NIP-44 version 2's end-to-end vectors through ChaCha20 on the three backends, NIP-44 composed in the tests alone`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug.

---

### Task 7: Constant time: the lane's paths and dudect

Model tier: standard. Covers tasks.md 5.1; design D8.

**Files (libs/crypto):** modify `test/constant_time/paths.hpp` (a path `keystream<Checker,
Cipher>(name)` and its two calls in `common_paths`), `test/constant_time/ctgrind_test.cpp`
(OpenSSL's keystream, memcheck alone), `test/constant_time/dudect_test.cpp` (the case
`chacha20_keystream` and its selection name), `test/constant_time/Jamfile` (its comment's list of
paths), `doc/tables/crypto.json` (the family's `lane` cells: sodium memcheck and msan, bearssl
memcheck, msan and dudect natively and on wasip2, openssl memcheck), the generator's outputs.

- [ ] **Step 1: Write the paths.** `keystream<Checker, Cipher>`: a key and 200 bytes of data
  marked secret (`Checker::mark_secret`), `from_key`, `apply_keystream` from counter 1, the result
  checked with `carries_mark<Checker>(data)`, the keystream XORed in carrying the secret mark, as
  `seal_and_open` checks its outputs (ChaCha20 has no verdict: nothing is marked public); the
  object destroyed (its wipe traced). Calls:
  `keystream<Checker, ciphers::chacha20<crypto::backends::bearssl>>("BearSSL ChaCha20")` and
  `<ciphers::chacha20<sodium>>("ChaCha20 on libsodium")`; in `ctgrind_test.cpp`,
  OpenSSL's `chacha20<crypto::backends::openssl>` as its ChaCha20-Poly1305 seal. dudect: the case
  `chacha20_keystream`, class 0 the all-zero key and class 1 random keys, nonce, counter and 64
  bytes of data fixed, measuring `apply_keystream` on BearSSL, added to the selection list and to
  the program's comment; its A/A control is the program's existing one.
- [ ] **Step 2: Run the planted checks first** (they prove the checkers still see a leak):
  `$W/heavy.sh primitives $W/primitives/ct-run/linux.sh crypto constant-time`. Expected: the
  planted programs fail as designed, every path passes; no new suppression is needed (ChaCha20 has
  no verdict to declassify).
- [ ] **Step 3: dudect natively** at release (`variant=release`), the new case alone through
  `--case chacha20_keystream`, then the whole program; on wasip2 through the lane's own run.
  Expected: |t| under the program's threshold for the case and its control; a reading at or above
  10 is investigated, never suppressed (the harness's hosted-runner rule does not apply locally).
- [ ] **Step 4: Run** `generate.py --check`; the five local lanes over
  `libs/crypto/test/constant_time` where the Jamfile builds them (native and wasip2). Expected:
  pass.
- [ ] **Step 5: Commit, lint.** `crypto: ChaCha20 in the constant-time lane (BearSSL and libsodium under memcheck and MemorySanitizer, OpenSSL under memcheck) and in dudect`. Lint step.

**Lanes:** the constant-time lane, Mac dudect, the native and wasip2 lanes over
`libs/crypto/test/constant_time`.

---

### Task 8: Poly1305, its contract and its purpose namespace, on libsodium

Model tier: most capable (a new public type, a new purpose namespace, the generated table). Covers
tasks.md 6.1; design D11 to D14, R20 to R25.

**Files:**
- Create (libs/crypto): `include/webcpp/crypto/authenticators/poly1305.hpp`,
  `include/webcpp/crypto/single_use_key_authentication/authenticator.hpp`,
  `test/support/authenticator_checks.hpp`, `test/poly1305_sodium_test.cpp`,
  `test/authenticator_concepts_test.cpp`, the message tests
  `test/messages/{poly1305_on_bearssl,poly1305_on_ctaes,poly1305_unknown_backend,poly1305_default_not_linked,poly1305_header_not_included,authenticate_not_a_single_use_key_authenticator,from_key_poly1305}/`
  and their `test/msvc/` twins.
- Modify (libs/crypto): `include/webcpp/crypto/detail/engines.hpp`, `include/webcpp/crypto/config.hpp`
  (declares `namespace webcpp::crypto::authenticators {}`, documented as the algorithms that
  authenticate, and `namespace webcpp::crypto::single_use_key_authentication {}`, documented as the
  home of authenticators whose key is used once), `meta/include-boundaries.json` (if it lists the
  purpose namespaces: `single_use_key_authentication/` with `secret_key_encryption/`'s rule),
  `include/webcpp/crypto/backends/sodium.hpp`, `include/webcpp/crypto.hpp` (includes
  `authenticators/poly1305.hpp` beside `ciphers/chacha20.hpp`), `test/Jamfile`,
  `test/messages/Jamfile`, `test/msvc/Jamfile`, the header list, `test/support/timing_coverage.hpp`
  (`cover_single_use_key_authenticator`), `test/timing_coverage_sodium_test.cpp`,
  `test/allocation_sodium_test.cpp`, `doc/tables/crypto.json`, `AGENTS.md` (eleven traits); the
  generator's outputs.
- Create (superproject): `tools/test/fixtures/crypto_jamfiles/poly1305_default/` (`Jamfile`, `app.cpp`).

**Interfaces:**
- Consumes: crypto's `error::invalid_key_size`, `invalid_tag_size`, `authentication_failed`;
  `secure::constant_time_equal`, `secure::declassify`, `secure::erase_secret`.
- Produces (design D11, D13; bodies as D12 orders them):

```cpp
// <webcpp/crypto/authenticators/poly1305.hpp>
namespace webcpp::crypto::families {
struct poly1305 { static constexpr std::size_t key_size = 32; static constexpr std::size_t tag_size = 16; };
}
namespace webcpp::crypto::detail {
template <class Family, class Backend> struct authenticator_refusal {};
template <class Backend> struct authenticator_refusal<families::poly1305, Backend> {
    WEBCPP_CRYPTO_DETAIL_REFUSE_POLY1305(Backend);
};
template <class Family, class Backend>
struct authenticator_engine : authenticator_refusal<Family, Backend> {
    // authenticate -> error::backend_failure (fail closed): never called.
};
}
namespace webcpp::crypto::authenticators {
template <class Backend = default_backend_t<families::poly1305>> class poly1305;   // design D11's members
}
// <webcpp/crypto/single_use_key_authentication/authenticator.hpp>: config, secure, Hash2's digest, System only
namespace webcpp::crypto::single_use_key_authentication {
template <class Authenticator> concept single_use_key_authenticator = /* design D13 */;
template <single_use_key_authenticator Authenticator>
[[nodiscard]] boost::system::result<typename Authenticator::result_type> authenticate(
    std::span<std::uint8_t const> key_bytes, std::span<std::uint8_t const> message_bytes) noexcept(...);
template <single_use_key_authenticator Authenticator>
[[nodiscard]] boost::system::result<void> verify(std::span<std::uint8_t const> key_bytes,
    std::span<std::uint8_t const> message_bytes, std::span<std::uint8_t const> tag_bytes) noexcept(...);
template <class Authenticator, class... Arguments>
    requires(!single_use_key_authenticator<Authenticator>)
void authenticate(Arguments&&... arguments) noexcept;   // static_assert(detail::dependent_false<Authenticator>, D13's text)
template <class Authenticator, class... Arguments>
    requires(!single_use_key_authenticator<Authenticator>)
void verify(Arguments&&... arguments) noexcept;
}
// <webcpp/crypto/backends/sodium.hpp>:
template <> struct authenticator_engine<families::poly1305, backends::sodium> {
    [[nodiscard]] static boost::system::result<void> authenticate(std::span<std::uint8_t const, 32> key_bytes,
        std::span<std::uint8_t const> message_bytes, std::span<std::uint8_t, 16> tag_bytes) noexcept;
        // read_canary; sodium_ready(); crypto_onetimeauth_poly1305(tag, message or &empty_byte, size, key)
};
```

  `verify`'s tail (design D12), as BearSSL's AEAD open compares:

```cpp
// NOLINTNEXTLINE(misc-const-correctness): the declassifying request must reach a mutable object
bool tag_matches = secure::constant_time_equal(computed_tag, tag_bytes.first<tag_size>());
secure::declassify(tag_matches);
secure::erase_secret(computed_tag);
if (!tag_matches) {
    return error::authentication_failed;
}
return {};
```

- [ ] **Step 1: Write the failing tests.**
  - `authenticator_checks.hpp`, `template <class Authenticator> void check_single_use_key_authenticator()`,
    with RFC 8439's bytes in hex: section 2.5.2 (key, "Cryptographic Forum Research Group", tag
    `a8061dc1305136c6c22b8baf0c0127a9`); Appendix A.3's vectors 1 to 11; each through the static
    members and the free forms, `verify` accepting each tag. A portable reference
    (`reference_poly1305`, about 40 lines from RFC 8439 section 2.5's pseudocode, 130-bit
    arithmetic in 26-bit limbs) checked against the same vectors. The guards: keys of 0, 31 and 33
    bytes `invalid_key_size`; tags of 0, 15 and 17 bytes `invalid_tag_size`; both wrong
    `invalid_key_size`. Forgeries: each of the 16 tag bytes with its low and high bit flipped, a
    message bit flipped, the message one byte shorter, each `authentication_failed`. The empty
    message with a null `data()` gives s. The key as a `secure::secret<32>` lvalue, given by
    `bytes()`. Overlapping key, message and tag spans.
  - `authenticator_concepts_test.cpp`:
    `single_use_key_authenticator<authenticators::poly1305<>>`; not for
    `ciphers::chacha20_poly1305<>`, `ciphers::chacha20<>`, `ciphers::gcm<ciphers::aes256<>>`,
    `secret_key_encryption::secretbox<>`, `hash::macs::hmac<hash::digests::sha2_256>`;
    `!unauthenticated_encryption::stream_cipher<authenticators::poly1305<>>`,
    `!secret_key_encryption::aead::cipher<authenticators::poly1305<>>`,
    `!std::is_default_constructible_v<authenticators::poly1305<>>`; the static and free forms give
    the same tags and errors; a generic function over the concept (`tag=generic`).
  - Message tests (each `webcpp.compile-diagnostic ... : native wasip2 wasip3 : alone`):
    `poly1305_on_bearssl` ("bearssl has no Poly1305", the generated text naming libsodium and
    OpenSSL), `poly1305_on_ctaes`, `poly1305_unknown_backend`, `poly1305_default_not_linked`,
    `poly1305_header_not_included` (texts copied from `capabilities.hpp` after Step 3's run);
    `authenticate_not_a_single_use_key_authenticator` (an HMAC tag type given to the free form);
    `from_key_poly1305` (`crypto::from_key<authenticators::poly1305<>>`, `factories.hpp`'s
    existing text). Each with its `test/msvc/` twin.
  - `timing_coverage_sodium_test.cpp`:
    `webcpp::test::cover_single_use_key_authenticator<crypto::authenticators::poly1305<sodium>>("poly1305", "sodium")`,
    calling the static and free `authenticate`, `verify` with a matching and a mismatching tag,
    each checked to have entered its guard.
  - `allocation_sodium_test.cpp`: `authenticate` and `verify` over 1 KiB allocate nothing.
  - The fixture `poly1305_default`: section 2.5.2 with `authenticators::poly1305<>` and
    `/webcpp/crypto//poly1305-default`.
  Register `crypto-run poly1305_sodium : poly1305_sodium_test.cpp : <library>/third_party//sodium ;`,
  `crypto-run authenticator_concepts : ...`, and the `crypto.json` entries.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//poly1305_sodium`:
  `authenticators/poly1305.hpp` not found.
- [ ] **Step 3: Implement.** `crypto.json` first (design D14: the family, `sodium` alone in this
  task, the default `{"targets": ["native", "wasip2", "wasip3", "emscripten"], "backend": "sodium",
  "tests": ["poly1305_sodium", "default_backend_none_linked"], "why": "ChaCha20's and
  ChaCha20-Poly1305's default, so that a program composing them links one library
  ({libsodium-onetimeauth})"}`, the source `libsodium-onetimeauth`, the namespace
  `single_use_key_authentication` and its operation entries, the fixture); run the generator; then
  the headers and the engine with `#include <sodium/crypto_onetimeauth_poly1305.h>`; `AGENTS.md`;
  rerun the generator.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test//poly1305_sodium
  libs/crypto/test//authenticator_concepts libs/crypto/test//timing_coverage_sodium
  libs/crypto/test//allocation_sodium libs/crypto/test//capabilities libs/crypto/test/messages`;
  `generate.py --check`; `generate_test.py`; `python3 tools/test/crypto_jamfiles_test.py`. MSVC
  14.3 and 14.5 x64 debug over the new tests and `libs/crypto/test/msvc`; arm64 14.5's timing set.
  Expected: pass.
- [ ] **Step 5: Commit, lint.** crypto: `crypto: authenticators::poly1305, RFC 8439's one-time authenticator, the concept single_use_key_authenticator and its free forms, on libsodium`; superproject: `tools: the crypto fixture poly1305_default`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 timing set.

---

### Task 9: Poly1305 on OpenSSL, the agreement, the composition test, the asynchronous forms

Model tier: standard. Covers tasks.md 6.2 and 6.3; design D14 to D17, R26, R27.

**Files:**
- Modify (libs/crypto): `include/webcpp/crypto/backends/openssl.hpp`,
  `include/webcpp/crypto/authenticators/poly1305.hpp` (the refusal branch in every form),
  `include/webcpp/crypto/single_use_key_authentication/authenticator.hpp` (the refusal in the free
  forms), `include/webcpp/crypto/detail/asynchronous.hpp`, `include/webcpp/crypto/async.hpp` (its
  header comment's list, the static members' definitions, the free asynchronous forms),
  `test/support/timing_coverage.hpp` (the asynchronous forms in `cover_single_use_key_authenticator`),
  `test/timing_coverage_sodium_test.cpp`, `test/timing_coverage_openssl_test.cpp`,
  `test/allocation_openssl_test.cpp`, `test/Jamfile`, `doc/tables/crypto.json`; the generator's outputs.
- Create (libs/crypto): `test/poly1305_openssl_test.cpp`, `test/agreement_poly1305_test.cpp`,
  `test/support/composition_checks.hpp`, `test/composition_rfc8439_test.cpp` (the matrix, one
  type-parameterised test linking libsodium, BearSSL and OpenSSL, as the agreement tests do; crypto's
  one-backend-per-file rule does not apply to a cross-backend test) and its Emscripten twin
  `test/composition_rfc8439_emscripten_test.cpp` (libsodium and BearSSL),
  `test/async_authenticator_test.cpp`, the message tests
  `test/messages/{authenticate_asynchronous_backend,verify_poly1305_asynchronous_backend,async_authenticate_asynchronous_backend,async_verify_asynchronous_backend}/`
  and their MSVC twins.

**Interfaces:**
- Consumes: Task 8's class, engine trait and checks; Tasks 3 and 4's `ciphers::chacha20<B>`;
  `ciphers::chacha20_poly1305<B>`'s `from_key` and `seal`.
- Produces:

```cpp
// backends/openssl.hpp (design D14's row)
template <> struct authenticator_engine<families::poly1305, backends::openssl> {
    [[nodiscard]] static boost::system::result<void> authenticate(std::span<std::uint8_t const, 32> key_bytes,
        std::span<std::uint8_t const> message_bytes, std::span<std::uint8_t, 16> tag_bytes) noexcept;
        // (no canary: OpenSSL has none) openssl_memory_guard; ERR_set_mark; EVP_MAC_fetch(nullptr, "POLY1305", nullptr);
        // EVP_MAC_CTX_new; EVP_MAC_init(context, key, 32, nullptr); EVP_MAC_update; EVP_MAC_final(.., &written, 16),
        // written == 16; EVP_MAC_CTX_free; EVP_MAC_free; ERR_pop_to_mark. Every path frees what it made.
};
// detail/asynchronous.hpp
template <class Backend>
constexpr void refuse_single_use_key_authenticator_on_asynchronous_backend() noexcept {
    static_assert(!asynchronous_backend_v<Backend>,
                  "webcpp::crypto: WebCrypto has no Poly1305: no form of the single-use key "
                  "authenticator, synchronous or asynchronous, runs on the browser's backend; name "
                  "a native backend for it.");
}
// poly1305 (declared in the class, defined in async.hpp with detail::complete_by_post):
template <class Executor, class CompletionToken>
static auto async_authenticate(Executor const& completion_executor, std::span<std::uint8_t const> key_bytes,
                               std::span<std::uint8_t const> message_bytes, CompletionToken&& completion_token);
                               // void(error_code, result_type), the zeroed tag on an error
template <class Executor, class CompletionToken>
static auto async_verify(Executor const& completion_executor, std::span<std::uint8_t const> key_bytes,
                         std::span<std::uint8_t const> message_bytes, std::span<std::uint8_t const> tag_bytes,
                         CompletionToken&& completion_token);                                   // void(error_code)
// async.hpp, namespace single_use_key_authentication (as crypto::async_generate<Keypair> calls Keypair::async_generate):
template <class Authenticator, class Executor, class CompletionToken>
auto async_authenticate(Executor const&, std::span<std::uint8_t const> key_bytes,
                        std::span<std::uint8_t const> message_bytes, CompletionToken&&);
template <class Authenticator, class Executor, class CompletionToken>
auto async_verify(Executor const&, std::span<std::uint8_t const> key_bytes, std::span<std::uint8_t const> message_bytes,
                  std::span<std::uint8_t const> tag_bytes, CompletionToken&&);
// test/support/composition_checks.hpp (test only, design D17):
template <class StreamBackend, class AuthenticatorBackend, class AeadBackend>
void check_rfc8439_composition();                     // reports "<stream>/<authenticator>/<aead>" on failure
template <class... Combinations> void run_composition_matrix();   // over std::tuple<S, P, A> combinations
```

- [ ] **Step 1: Write the failing tests.**
  - `poly1305_openssl_test.cpp`: `check_single_use_key_authenticator<authenticators::poly1305<openssl>>()`;
    with `WEBCPP_CRYPTO_OPENSSL_MEMORY_RESOURCE` and the adapter not installed,
    `memory_functions_not_installed` from both members (Review Focus 6).
  - `agreement_poly1305_test.cpp` (`test/support/agreement.hpp`'s generator): 2000 random keys and
    messages (0 to 1024 bytes, 15, 16, 17, 64 KiB), libsodium's and OpenSSL's tags equal and equal
    to the reference; its Emscripten twin compares libsodium with the reference alone.
  - The composition matrix (owner decision 6, design D17): `check_rfc8439_composition<S, P, A>()`
    builds RFC 8439 section 2.8's AEAD from the raw pieces: `poly_key` the first 32 bytes of
    `ciphers::chacha20<S>`'s keystream at counter 0 (64 zero bytes through `apply_keystream`);
    the ciphertext the plaintext through `apply_keystream` from counter 1;
    the tag `authenticators::poly1305<P>::authenticate(poly_key, aad || pad16 || ciphertext ||
    pad16 || le64(aad_len) || le64(ct_len))`; and asserts byte-for-byte equality of the ciphertext
    and the tag with `ciphers::chacha20_poly1305<A>`'s `seal` of the same key, nonce, aad and
    plaintext. `composition_rfc8439_test.cpp` runs it over the 18 combinations, S in {sodium,
    bearssl, openssl}, P in {sodium, openssl}, A in {sodium, bearssl, openssl}; its Emscripten twin
    over the 4 without OpenSSL. Every combination gets the same cases, drawn once: section 2.8.2's
    vector (its ciphertext and tag also checked against the RFC's bytes), then random keys and
    nonces over every pair of message lengths 0, 1, 15, 16, 17, 63, 64, 65, 255, 1024 and aad
    lengths 0, 1, 12, 16, 17. Each assertion's message names the combination, the case and the
    lengths. The `poly_key` is wiped after each case.
  - `async_authenticator_test.cpp` as `async_stream_cipher_test`: callback, `use_awaitable` where the
    build has coroutines, `deferred`; both forms, static and free, give the synchronous tag and
    errors (`invalid_key_size`, `invalid_tag_size`, `authentication_failed`), each completing
    through the executor, never inside the initiating call; an error's tag is zeroed.
  - The four message tests on the stand-in backend, each `alone`.
  - Timing coverage: `cover_single_use_key_authenticator<crypto::authenticators::poly1305<openssl>>`,
    and the asynchronous forms on both backends. Allocation: on OpenSSL nothing through
    `operator new`, the MAC context through OpenSSL's memory functions only (R26).
  Register all in `test/Jamfile` and `crypto.json`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//poly1305_openssl`: the
  generated refusal (no OpenSSL engine yet) is the one error.
- [ ] **Step 3: Implement** the engine and its `crypto.json` cells, the refusal and its calls (after
  each form's guard, before naming the engine, ruling P12 of part A), the asynchronous definitions
  and free forms, `async.hpp`'s header comment; rerun the generator.
- [ ] **Step 4: Run.** The five local lanes over the new tests and `libs/crypto/test//timing_coverage_sodium
  libs/crypto/test//timing_coverage_openssl libs/crypto/test//allocation_openssl
  libs/crypto/test//capabilities libs/crypto/test/messages` (the generated texts now name two
  backends: Task 8's message tests that pin them are updated in this commit); `generate.py --check`.
  MSVC 14.3 and 14.5 x64 debug over these and `libs/crypto/test/msvc`; arm64 14.5's timing set.
  Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: Poly1305 on OpenSSL, the backends' agreement, RFC 8439's AEAD composed from the raw pieces as an 18-cell cross-backend test, the asynchronous forms and the refusal on a backend that completes by itself`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 timing set.

---

### Task 10: Poly1305 in the constant-time lane and dudect

Model tier: standard. Covers tasks.md 6.4; design D16.

**Files (libs/crypto):** `test/constant_time/paths.hpp` (a path `one_time_tag<Checker,
Authenticator>(name)`, its call on libsodium in `common_paths`), `test/constant_time/ctgrind_test.cpp`
(OpenSSL's, memcheck alone), `test/constant_time/dudect_sodium_test.cpp` (the cases
`poly1305_authenticate` and `poly1305_verify`), `test/constant_time/Jamfile` (its comment's
list), `doc/tables/crypto.json` (the family's `lane` cells: sodium memcheck, msan and dudect
natively and on wasip2, openssl memcheck); the generator's outputs.

- [ ] **Step 1: Write the paths.** `one_time_tag`: a key, 200 bytes of message and a tag marked
  secret; `authenticate`, then `verify` with the right tag and with a tag differing in its last
  byte; the tag checked with `carries_mark<Checker>(tag)`; `verify`'s verdict needs no
  suppression (crypto declassifies it, D12). dudect: `poly1305_authenticate`, class 0 the all-zero
  key and class 1 random keys, 64 bytes of message fixed; `poly1305_verify`, class 0 the right tag
  with its last byte flipped and class 1 the right tag with its first byte flipped, both failing,
  key and message fixed (a matching tag against a mismatching one measures the public verdict's
  return path, |t| 32.71, not the comparison; the AEAD open case also compares two failing
  inputs); both added to the selection list and the program's comment.
- [ ] **Step 2: Run the planted checks first**, then the lane:
  `$W/heavy.sh primitives $W/primitives/ct-run/linux.sh crypto constant-time`. Expected: the planted
  programs fail as designed, every path passes, no new suppression.
- [ ] **Step 3: dudect natively** at release, each case alone (`--case`), then the whole program;
  on wasip2 through the lane's run. Expected: |t| under the threshold; a reading at or above 10 is
  investigated, never suppressed.
- [ ] **Step 4: Run** `generate.py --check`; the native and wasip2 lanes over
  `libs/crypto/test/constant_time`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: Poly1305 in the constant-time lane (libsodium under memcheck and MemorySanitizer, OpenSSL under memcheck) and in dudect`. Lint step.

**Lanes:** the constant-time lane, Mac dudect, the native and wasip2 lanes over
`libs/crypto/test/constant_time`.

---

### Task 11: The guide, the examples and the measurements' programs

Model tier: standard. Covers tasks.md 7.1; design D10, D16, R16.

**Files (libs/crypto):** modify `doc/chacha.adoc` (the section "ChaCha20, the raw stream cipher"
after ChaCha20-Poly1305's: what it is not, the call, the counter and `counter_overflow`, the
nonce, the backends and the default from the generated tables, the four forms, the browser, the
pitfalls of design D10), the new page `doc/unauthenticated_encryption.adoc` (included by `doc/crypto.adoc` after
`secret_key_encryption.adoc`: when to use the namespace, a protocol that brings its own
authentication such as NIP-44 with its HMAC, never a program's own messages, for which
`secret_key_encryption` is the normal path; the concept, the free forms, the generic function of
`stream_cipher_concepts_test.cpp`'s `tag=generic`, the generated
`namespace-unauthenticated_encryption.adoc`), `doc/secret_key_encryption.adoc` (the table "The
namespaces by purpose" gains the row), `doc/ciphers.adoc` (ChaCha20 among the algorithms, a link
to the page), `doc/tables/crypto.json`'s `namespaces` (the entry `unauthenticated_encryption`,
whose generated table the page includes; Task 3 adds the entry, this task its text),
`doc/async.adoc` (the forms of both), the new page `doc/single_use_key_authentication.adoc` (included after
`unauthenticated_encryption.adoc`; design D16: it opens with the rule that the key is used once,
for one message; for a reusable key `hash::mac` (HMAC); one-time passwords (HOTP, TOTP) are not what
this namespace does, and the page points to no library for them; then the calls, `verify`'s
constant-time comparison, the backends and BearSSL's absence, the four forms, the browser, the
generated `namespace-single_use_key_authentication.adoc`, the generic function of
`authenticator_concepts_test.cpp`; and RFC 8439 section 2.8's AEAD composed from the two raw pieces
as the composition test does it, with the remark that `chacha20_poly1305` is the call to use),
`doc/p2p.adoc` (NIP-44 composed from webcpp's pieces, with the
tests as the worked example, NIP-44 not in crypto), `doc/errors.adoc` (if Task 2 left it short),
`doc/tables/crypto.json` (the rules "ChaCha20 authenticates nothing" and "A Poly1305 key
authenticates one message" in `rules`, the use cases "Apply ChaCha20's keystream for a protocol that
fixes its own construction (NIP-44)" and "Authenticate one message under a one-time key", the
examples in the operations), `bench/operations.hpp` (`keystream<Cipher>`, 16 KiB from counter 1; `one_time_tag<Authenticator>`,
16 KiB), `bench/throughput.cpp` (three cells, `chacha20` on libsodium, BearSSL, OpenSSL; two,
`poly1305` on libsodium and OpenSSL),
`test/sizes/Jamfile`, the changelog's source entry as crypto's `AGENTS.md` names it (never a
`CHANGELOG.md`); create `example/chacha20_keystream.cpp` and `.expected` (RFC 8439 section 2.4.2,
the ciphertext in hex, then the plaintext back), `example/poly1305_one_time_tag.cpp` and `.expected`
(RFC 8439 section 2.5.2's tag, then `verify` accepting it and refusing a flipped tag),
`test/sizes/chacha20_{sodium,bearssl,openssl}.cpp`, `test/sizes/poly1305_{sodium,openssl}.cpp`
(as `chacha20_poly1305_*`'s); then the generator.

- [ ] **Step 1: Write the failing check.** The example's `.expected` first; `generate_test.py`
  needs no new test (the family and the rule are data the existing tests cover); the doc build's
  check.
- [ ] **Step 2: Run** `B2 toolset=clang libs/crypto/example//chacha20_keystream`: not found.
- [ ] **Step 3: Write** the example, the pages, the bench cells, the sizes programs; rerun the
  generator (the family's performance cells read "not measured yet" until the owner's release
  measurement pass, R16).
- [ ] **Step 4: Run** `B2 libs/crypto/doc doc`, `python3 tools/doc/doc-check.py` over crypto's
  pages, the five local lanes over `libs/crypto/example libs/crypto/bench` (the bench built, not
  measured), and the sizes lane at release over the three new programs
  (`B2 toolset=clang variant=release libs/crypto/test/sizes`) with `generate.py --sizes` writing
  `doc/tables/sizes.json`. Expected: pass; every example's `.expected` matches.
- [ ] **Step 5: Commit, lint.** `crypto: the guide's ChaCha20 section and Poly1305 page, the examples, the sizes and bench programs`. Lint step.

**Lanes:** the doc build, the five local lanes over the examples and benches, the sizes lane
(release).

### Task 12: The superproject

Model tier: fast. Covers tasks.md 7.2.

**Files (superproject):** `CODING-GUIDELINES.md` (chapter 17's crypto state: the raw ChaCha20 and Poly1305;
the roadmap's crypto line; chapter 19's sizes only from the sizes lane's release build, if it cites
a ChaCha20 size), the gitlink of `libs/crypto`.

- [ ] Commit the guidelines (`guidelines: crypto's raw ChaCha20 and Poly1305`) and the gitlink
  (`libs/crypto: the gitlink at the primitives change (<sha>)`). Lint step over the guidelines.

**Lanes:** none beyond the lint.

### Task 13: The delivery (a checklist the controller runs)

Covers tasks.md 7.3 and 7.4.


Model tier: the controller; the final review by the most capable model.

- [ ] Every repository: `git fetch origin`; if `origin/main` moved (crypto, superproject,
  proposals), merge it into the branch (never rebase), re-run the lanes it touches, commit.
- [ ] Commit everything; `$W/primitives/refresh-tree.sh`.
- [ ] Lanes, each from scratch, one build directory each, through heavy.sh, over
  `libs/crypto/test libs/crypto/example libs/crypto/bench`:

```bash
B2="env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam"
H="$W/heavy.sh primitives"; T="libs/crypto/test libs/crypto/example libs/crypto/bench"
$H $B2 -a --dump-tests --build-dir=bin/lane-clang --out-xml=clang.primitives.xml toolset=clang $T
$H $B2 -a --dump-tests --build-dir=bin/lane-gcc-15 --out-xml=gcc-15.primitives.xml toolset=gcc-15 $T
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip2 --out-xml=wasip2.primitives.xml toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh $T
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip3 --out-xml=wasip3.primitives.xml toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh $T
$H $B2 -a --dump-tests --build-dir=bin/lane-emscripten --out-xml=emscripten.primitives.xml toolset=emscripten $T
```
  (wasip2 and wasip3 with `WEBCPP_WASIP2_TEST_TIMEOUT=1800 WEBCPP_WASIP3_TEST_TIMEOUT=1800`);
  every test with its `_no_exceptions` twin; the agreement test once more at `variant=release`
  natively for its 2^30-byte case.
- [ ] The own lanes: `$H $W/primitives/ct-run/linux.sh crypto constant-time`; crypto's `c-suites`
  lane as its Jamfile names it; natively on this Mac the dudect programs (release).
- [ ] MSVC on the VM, the essential set: `run-lane.sh 14.3` and `14.5`, x64 debug, over
  `libs/crypto/test libs/crypto/example`; `14.5 --arch arm64` debug over the timing set. Each
  `summarize.sh`: `new failures:` empty.
- [ ] Docs and tools: `$B2 doc`; `generate.py --check`; `generate_test.py`;
  `python3 tools/test/crypto_jamfiles_test.py`, `crypto_jamfiles_format_test.py`,
  `third_party_test.py`, `doc_test.py`; `python3 tools/ci/matrix_test.py`.
- [ ] The report: `python3 tools/report/report.py` over the XML files, every cell green.
- [ ] Lints: macOS full `$H tools/lint/lint.sh --clang-format .local/wasi-sdk/bin/clang-format --clang-tidy .local/wasi-sdk/bin/clang-tidy`;
  Linux full `$H $W/linux-lint/run.sh --full $W/primitives/lane-tree`. Clean.
- [ ] The final whole-branch review (most capable model) over crypto and the superproject; fixes
  in their own commits; the lanes a fix touches re-run (scoped), then the final head's lanes above
  again if a fix touched a header.
- [ ] The proposals: this change's `tasks.md` ticked, `.openspec.yaml` status `implementing` with
  `implementation:` the repository, design and spec true to the build,
  `reference/STATUS.md` dated; `python3 tools/proposals.py readme` and `check` (0 problems);
  OpenSpec 1.10.0's `openspec validate --all --strict` in `libraries/crypto`.
- [ ] Pull requests, in merge order: crypto (`crypto/primitives`), the superproject (the
  submodule, the gitlink at crypto's merged `main`, the fixture, the guidelines), then the
  proposals; each merged with a merge commit by the stream under the owner's autopilot
  instruction; no CI gates them; one CI at the end on the superproject's `main`, every job green,
  and its failures fixed in follow-up commits as the autopilot rule says.
- [ ] HANDBACK: `$W/primitives/HANDBACK.md` with the merged SHAs, the lanes' results, dudect's
  readings, the findings of the final review and their fixes, and two messages: for
  the backend-concepts stream (its catalogue gains `detail::backend::stream_cipher<Engine,
  Family>` for `stream_engine<families::chacha20, B>` on libsodium, BearSSL and OpenSSL, and its
  `crypto.json` capability cell, and `detail::backend::authenticator<Engine, Family>` for
  `authenticator_engine<families::poly1305, B>` on libsodium and OpenSSL; tasks.md 7.4), and for
  part B (ChaCha20 and Poly1305 are among the constructions WebCrypto lacks; their refusals are
  `refuse_stream_cipher_on_asynchronous_backend` and
  `refuse_single_use_key_authenticator_on_asynchronous_backend`).

## Self-review (the planner's)

- Spec coverage: the type and its contract (Tasks 3, 4), the counter and its overflow (Tasks 2,
  3, 4), the concept and the four forms (Tasks 3, 5), the backends, the default and the refusals
  (Tasks 3, 4), the guard, constant time and no heap (Tasks 3, 4, 5, 7), NIP-44's vectors (Tasks
  1, 6); Poly1305's contract (Tasks 8, 9), its namespace, concept and four forms (Tasks 8, 9), its
  backends and refusals (Tasks 8, 9), its guard, constant time and no heap (Tasks 8, 9, 10), the
  composition (Task 9). No requirement without a task.
- Names checked against crypto's `main` (`origin/main` at the plan's writing, 7b2c776, plus the
  formats plan): `basic_chacha20_poly1305<Family, Backend>`, `detail::aead_state`, `aead_engine`,
  `aead_refusal`, `aead_family`, `aead_sizes`, `detail::concept_check_backend`,
  `detail::asynchronous_backend_v`, `refuse_aead_on_asynchronous_backend`,
  `detail::complete_by_post`, `detail::async_access`, `detail::dependent_false` (engines.hpp), `detail::bearssl_chacha20`,
  `WEBCPP_CRYPTO_DETAIL_BEARSSL_PORTABLE`, `sodium_ready`, `read_canary`,
  `WEBCPP_CRYPTO_DETAIL_SODIUM_CANARY`, `WEBCPP_CRYPTO_DETAIL_BEARSSL_CANARY`, `openssl_context`,
  `crypto::from_key`, `webcpp::test::cover_aead`, `secure::secret<N>`'s `bytes()` (its implicit
  conversion is to a fixed-extent span only);
  libsodium's `crypto_stream_chacha20_ietf_xor_ic` and its `sodium_misuse` bound
  (`stream_chacha20.c`), BearSSL's `br_chacha20_ct_run` (`chacha20_ct.c`, 32-bit counter returned),
  OpenSSL's ChaCha20 counter carry (`cipher_chacha20_hw.c`) at the superproject's pins; webcpp::hash's
  `hkdf_extract`, `hkdf_expand`, `hmac_sha2_256`, `sha2_256`; codecs' `formats::base64`.
- Poly1305's names checked against crypto's `main` and its pins: `boost::hash2::digest<16>` as the
  AEADs' `result_type`, `secure::constant_time_equal` and `secure::declassify` as BearSSL's AEAD
  open uses them, `openssl_memory_guard`, `factories.hpp`'s `crypto::from_key` refusal,
  `crypto::async_generate<Keypair>` calling the static `Keypair::async_generate`; libsodium's
  `crypto_onetimeauth_poly1305`, BearSSL's `br_poly1305_ctmul_run` (keyed from ChaCha20 itself).
- Not checked here (each task's first step reads it): OpenSSL's "POLY1305" `EVP_MAC` in the
  superproject's wasip2 and wasip3 OpenSSL builds (Task 9: if a configuration drops it, the
  family's OpenSSL targets narrow to native in `crypto.json`, and the design says so); `openssl_context`'s exact parameters for a
  cipher without a tag (Task 4), the JSON keys of the pinned `nip44.vectors.json` (Task 6), the
  generator's handling of a family with a `counter_type` (it reads none: the sizes are C++'s).
