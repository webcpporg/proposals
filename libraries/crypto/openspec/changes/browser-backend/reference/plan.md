# crypto browser backend (async part B) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `crypto::backends::browser`, the browser's WebCrypto as a backend of webcpp::crypto on
Emscripten: AES-GCM, Ed25519, X25519 and P-256 in all four forms of each operation, the
synchronous forms suspending the WebAssembly stack (JSPI or Asyncify) and refusing with
`error::cannot_suspend` where it cannot suspend, keys that never leave WebCrypto, HPKE on it,
native backends beside it, Cobalt's example and test, and crypto's own lanes `asyncify` and
`browser`.

**Architecture:** group 1 builds the two foundations every algorithm needs: the suspension
(a JavaScript library that tracks where the stack can suspend, a pre-js until T12, one suspending import that waits for a settled
promise, the two new errors and the static initializer's message test) and the backend's
skeleton (the tag, the target, the JavaScript library of the key table and the envelopes, the two
waits `wait` and `async_settle`). Group 2 adds the algorithms one engine at a time, each in the
four forms through backend-concepts' seams, then the capability table. Group 3 hardens the errors
and lifetimes and composes HPKE. Group 4 is Cobalt, the mixing example and the lanes; group 5 the
guide, the superproject and the delivery.

**Tech Stack:** C++20 header-only, b2 5.5.3, Boost 1.92 (System's `result`, Core's
LightweightTest, Cobalt through `/webcpp/cobalt//cobalt`), webcpp::asio (`browser::async_await`,
the run family, `webcpp-suspend`), webcpp::secure, webcpp::hash, webcpp::codecs (merged),
libsodium, BearSSL, OpenSSL 3.5.9 (native oracle only), Emscripten 6.0.11 (JSPI and Asyncify),
node 26.13.0 (its WebCrypto), headless Chrome through puppeteer (webrtc's `run.mjs` model), clang
(Apple), gcc 15, wasi-sdk 34 (wasip2, wasip3), MSVC 14.3 and 14.5 (the owner's Windows 11 ARM64
VM), the Linux container's clang 18 (constant-time and fuzz lanes).

**Spec:** this change, `libraries/crypto/openspec/changes/browser-backend/` of
webcpporg/proposals at the commit that adds this plan: `proposal.md`, `design.md` (owner decisions
1 to 10, D1 to D16, R1 to R15),
`specs/crypto/spec.md` (binding), `tasks.md`. Read with it: crypto/backend-concepts' design (the
concepts this change implements; design "What this change assumes"), hpke's design (D3, D7, D8,
R8, R9), formats' design (D7, D9, D10), the foundation's D13, asio's guide pages on the run
family, promises and suspension (`libs/asio/doc/run.adoc`, `browser.adoc`, `building.adoc`), hash's
`backends/webcrypto.hpp` (R73, R74) and webrtc's `test/browser/` (the Chrome lane's model).

## Decided by the owner

Nothing is open. The owner answered the design's five questions on 2026-11-30 (design, owner
decisions 6 to 10): non-extractable keys only, with the trait `detail::exports_secret_keys_v`
driving every refusal of a call that hands out a secret key's bytes (Task 2); the refusal where the
stack cannot suspend is the error value `error::cannot_suspend` (Task 1); an imported key pair's
public key is computed by the family's native default backend, whose link line the refusal names
(Tasks 4 to 6); hash's browser backend is a later small hash change, outside this plan; P-256's
scalar is drawn in C++ and imported twice (Task 6).

**Paths:** `$W` is the owner's workspace directory, the folder that holds `heavy.sh`,
`msvc-lane/`, `linux-lint/` and this stream's folder `browser-backend/` (a plan in the proposals
repository names no machine path). `$S` is `$W/browser-backend/webcpp`, the superproject worktree
on branch `crypto/browser-backend`; its `libs/crypto` is on branch `crypto/browser-backend` of
webcpporg/crypto; every other library stays at its merged `main` and is never touched. Every
command runs from `$S`. Never create another worktree or tree.

**Commands:** `B2` means
`env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam`.
The lanes:
- native: `B2 toolset=clang <targets>`; `B2 toolset=gcc-15 <targets>`
- wasip2: `B2 toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh <targets>`
- wasip3: `B2 toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh <targets>`
- Emscripten (node 26, JSPI, the ordinary lane): `B2 toolset=emscripten <targets>`
- Emscripten under Asyncify (crypto's own lane, declared in the review 7 fold, T89; Task 12 adds
  the rest of it): `B2 toolset=emscripten libs/crypto/test//asyncify`, or a task's own
  `<name>_asyncify` and `<name>_asyncify_no_exceptions` targets.
- Chrome (crypto's own lane, Task 12): `B2 toolset=emscripten libs/crypto/test/browser//browser`.
- the doc: `B2 libs/crypto/doc`; `python3 libs/crypto/doc/tables/generate.py --check`.
- "the five local lanes" means native clang, gcc 15, wasip2, wasip3 and Emscripten over the
  task's targets (incremental while iterating; `-a` only in the delivery). A browser-only target
  is declared for Emscripten alone and is skipped by the others.
- MSVC, the essential set: `$W/heavy.sh browser-backend $W/msvc-lane/run-lane.sh <14.3|14.5> --tree $W/browser-backend/lane-tree [--arch arm64] -- <targets>`,
  read with `$W/msvc-lane/summarize.sh <14.3|14.5> <console>` (`new failures:` empty): x64 debug
  on 14.3 and 14.5 over the task's targets when its "Lanes" line names MSVC; arm64 14.5's timing set
  (`libs/crypto/test//timing libs/crypto/test//timing_sodium libs/crypto/test//timing_coverage_sodium libs/crypto/test//timing_coverage_bearssl libs/crypto/test//timing_coverage_secp256k1 libs/crypto/test//timing_coverage_openssl libs/crypto/test/constant_time//dudect_bearssl libs/crypto/test/constant_time//dudect_sodium`)
  only where a task adds or changes a guarded native function, and on the final head. No release.
  Commit, then `$W/browser-backend/refresh-tree.sh`, before a run.
- The constant-time and fuzz lanes on Linux: `$W/heavy.sh browser-backend $W/browser-backend/ct-run/linux.sh crypto <constant-time|fuzz>`.
- Heavy work (a whole library from scratch, the full lints, the MSVC lane, the Chrome lane): only
  through `$W/heavy.sh browser-backend <command>`.

**Which lanes a task runs (owner's rule):** a task's first implementation runs the five local
lanes over its targets, the Asyncify build of its browser targets, and the special lanes its
"Lanes" line names. A fix round runs only the affected tests on one lane (native clang, or the
Emscripten lane for a browser-only test) and the lint, plus a special lane only when the fix
changed its subject. Every lane runs on the final head (Task 15).

**The lint step of every task:** commit, then
`$W/browser-backend/lint.sh $W/browser-backend/lint-task<N>.log <every file the task touched, superproject-relative>`
(the macOS half: clang-format's check and clang-tidy from `.local/wasi-sdk/bin/`; then the Linux
lint, `$W/linux-lint/run.sh --files` on the lane tree, through heavy.sh); the implementer runs it
before reporting DONE, so a task reaches review lint-clean; after the review the lint runs in the
background beside the re-review, every finding of one run fixed in one commit
(`crypto: ... lint fix`), then one final run. Format C++ first with
`.local/wasi-sdk/bin/clang-format -i <files>`; the JavaScript files follow the superproject's
`tools/lint` rules for `.js` (as asio's and webrtc's `.mjs` do).

## Preflight (the controller, before Task 1)

- [ ] crypto/backend-concepts, hpke and primitives are merged: `git -C $W/webcpp fetch origin`
  shows the superproject's `origin/main` with `libs/crypto` at a commit holding
  `include/webcpp/crypto/detail/backend/concepts.hpp`, `public_key_encryption/hpke.hpp` and
  `ciphers/chacha20.hpp`.
- [ ] `$S`: `git -C $W/webcpp worktree add $W/browser-backend/webcpp -b crypto/browser-backend origin/main`;
  `git -C $S submodule update --init libs/config libs/secure libs/codecs libs/hash libs/crypto libs/asio libs/cobalt`
  and the third-party submodules crypto's tests name (`wycheproof`, `bearssl`, `libsodium`,
  `openssl`, `secp256k1`, `ed25519-speccheck`, the CFRG HPKE vectors, Boost);
  `ln -sfn $W/webcpp/.local $S/.local`; `git -C $S/libs/crypto switch -c crypto/browser-backend`.
- [ ] Read the merged names the plan assumes and record any difference as a ruling in
  `reference/STATUS.md` before Task 1: backend-concepts' concepts (`detail::backend::gcm`,
  `ed25519_import`, ..., `async_sign`), `detail::shipped_backends`, the marker
  `is_specialization`, `supports_capability_v` and `capabilities::*`; hpke's `suite`,
  `hpke::backends`, `detail::hpke_access`; the last value of `crypto::error` (hpke's
  `message_limit_reached = 21`; primitives may have taken 22).
- [ ] Record in a new `reference/STATUS.md` of this change the base SHAs: superproject, crypto,
  asio, cobalt, hash, codecs, secure, config.
- [ ] The stream's tools (not committed), copied from `$W/formats/` with `formats` ->
  `browser-backend`: `refresh-tree.sh`, `lint.sh`, `ct-run/linux.sh` and `inside.sh` (container
  `ct-browser-backend`, volume `ct-browser-backend-work`).
- [ ] Puppeteer for the Chrome lane: `libs/crypto/test/browser/package.json` and its lock are
  written by Task 12 from webrtc's; `npm ci` there runs once Task 12 lands.

## Global Constraints

- English in files; never the em dash character, use "-"; commit messages with no trailer at all;
  never hand-edit CHANGELOG.md or generated files (`doc/generated/*`, `doc/llms.txt`,
  `detail/capabilities.hpp`, `detail/defaults.hpp`, the defaults' aliases in `build.jam`,
  `test/capabilities_test.cpp`: change `doc/tables/crypto.json` or the generator and run it);
  "Copyright (c) 2026 WebCpp.org" BSL-1.0 headers (in the `.js` files too); heavy work only
  through heavy.sh; flaky tests and lint warnings are defects to fix; measurements only from
  release builds; never contact upstream projects; merge origin/main into branches, never rebase;
  no GitHub CI run until the final one.
- Commit subjects: `crypto: ...`; superproject `libs/crypto: the gitlink at <what> (<sha>)`,
  `tools: ...`, `guidelines: ...`. Never `git add -A` or `git add libs` in the superproject.
- Names, verbatim from the design: `crypto::backends::browser`, `/webcpp/crypto//browser`,
  `crypto::error::cannot_suspend`, `crypto::error::key_on_another_thread`,
  `detail::browser::require_suspension`, `detail::browser::wait`, `detail::browser::async_settle`,
  `detail::browser::envelope`, the engines `detail::browser_gcm_engine<KeySize>`,
  `browser_ed25519_engine`, `browser_x25519_engine`, `browser_p256_engine`, the imports
  `webcpp_crypto_wait` and `webcpp_crypto_can_suspend`, the files `src/browser/webcrypto.js` and
  `src/browser/suspension.js`, the example `example/async_cobalt.cpp` and
  `example/browser_and_native.cpp`, the lanes `asyncify` and `browser`. Every public name spelled
  out; no two-word naming rule.
- No JavaScript exception crosses a C++ frame (R2): every JavaScript function C++ calls catches
  and returns a value or a settled envelope; no `emscripten::val` call in crypto may throw (the one
  `emscripten::val` crypto makes is the promise handed to `async_await`, built from a handle by
  `emscripten::val::take_ownership`).
- Every secret copied into JavaScript is zeroed when its promise settles; every C++ buffer of a
  secret is a `secure::secret` or wiped with `secure::erase_secret`.
- Exceptions (the owner's standing rule): every library builds without exceptions and may throw
  where they are available; crypto's functions stay `noexcept` with errors as values; every test
  runs with exceptions on and off (`crypto-run`), every browser test also under Asyncify.
- The guard: every public function that calls a backend holds `secure::timing_guard` first, as
  every backend's; the engines hold none.
- `nodiscard-results`: every function of `include/` that returns `boost::system::result` is
  `[[nodiscard]]`.
- Every new message test has its `crypto.json` entry (`fixes`) and, where MSVC builds it, its
  `test/msvc/` twin, in the same commit.
- The Cobalt target is `/webcpp/cobalt//cobalt` only; never `/webcpp/asio//cobalt`.
- The owner's VM: never shut it down, suspend or reconfigure it; `$W/msvc-lane/known-failures.txt`
  is never edited.

## Review Focus

1. **A synchronous call where the stack cannot suspend.** A static initializer, a plain export
   from `setTimeout` while `main` waits in `run` and after `main` returned, a
   `main_thread_context` handler, a worker thread, each under JSPI and Asyncify. Expected:
   `cannot_suspend`, outputs untouched, no WebCrypto call (the table's call counter unchanged),
   never a `SuspendError`, a trap or an early return. Tasks 1 and 8 pin it.
2. **A WebCrypto call that throws instead of rejecting.** An AES-GCM import with 15 bytes, a P-256
   public key with a wrong prefix given to `importKey`, `crypto.subtle` removed. Expected: the
   envelope's error mapped by D8 (`invalid_key_size`, `invalid_public_key`, `not_supported`), the
   program goes on, every destructor runs (a counting guard in the test). Tasks 2, 3, 6 and 8 pin it.
3. **A small-order Ed25519 key verified in Chrome.** The speccheck cases with a small-order A or a
   non-canonical R. Expected: `invalid_signature` before WebCrypto runs, in node and Chrome alike.
   Tasks 4 and 12 pin it.
4. **A key destroyed, moved or used on another thread while an operation is in flight.** Expected:
   the operation completes right, the table empty at the end, `key_on_another_thread` before any
   call on the other thread. Tasks 2 and 8 pin it.
5. **HPKE's composed operation cancelled between two steps.** Cancelled after `async_agree`
   completed and before `async_from_key` did. Expected: `operation_aborted` once, the shared
   secret and the key schedule's intermediates wiped, no second completion. Task 9 pins it.

## The files

| File | Holds | Task |
| --- | --- | --- |
| `src/browser/suspension.js` | a second JavaScript library (a pre-js until T12): the JSPI activation stack, Asyncify's state and stack of exports | 1 |
| `include/webcpp/crypto/detail/browser/suspension.hpp` | `require_suspension`, `wait`, the two imports' declarations | 1 |
| `include/webcpp/crypto/error.hpp` | `cannot_suspend`, `key_on_another_thread` | 1 |
| `src/browser/webcrypto.js` | the JS library: `webcpp_crypto_can_suspend`, `webcpp_crypto_wait`, the key table, the envelopes, one function per operation | 1 to 6 |
| `include/webcpp/crypto/backends/browser.hpp` | the tag's engines and `async_engine<backends::browser>`; refuses off Emscripten | 2 to 6 |
| `include/webcpp/crypto/detail/browser/envelope.hpp` | `envelope`, `async_settle`, the error mapping, the executor's check | 2 |
| `include/webcpp/crypto/detail/browser/public_keys.hpp` | an imported key pair's public key from its secret on the native default, target-independent | 4 to 6 |
| `include/webcpp/crypto/detail/ed25519_canonical.hpp` | `canonical`'s checks on public bytes, target-independent | 4 |
| `test/browser_*_test.cpp`, `test/support/browser.hpp` | the browser tests and their helpers | 1 to 9 |
| `test/browser/` | the Chrome lane: `Jamfile`, `run.mjs`, `page.html`, `package.json`, `browser_oracle_test.cpp` | 12 |
| `example/async_cobalt.cpp`, `example/browser_and_native.cpp` | the examples | 10, 11 |

---

### Task 1: The suspension, its refusal and the static initializer's message test

Model tier: most capable (the mechanism every synchronous browser call stands on). Covers tasks.md
1.1; owner decision 2, D4, D5, D8, R4 to R7.

**Files:**
- Create (libs/crypto): `src/browser/suspension.js` (the detector's JavaScript library; a pre-js until T12), `src/browser/webcrypto.js`
  (the JS library, here with its first two imports, `webcpp_crypto_can_suspend` and
  `webcpp_crypto_wait`, and the pending-promise table; Task 2 adds the rest),
  `include/webcpp/crypto/detail/browser/suspension.hpp`, `test/support/browser.hpp`,
  `test/browser_suspension_test.cpp`, `test/browser_static_initializer_test.cpp` and its
  `.expected`, `test/browser_entries.mjs` (the driver of the entries' cases).
- Modify: `include/webcpp/crypto/error.hpp` (two values, their messages), `test/error_test.cpp`,
  `build.jam` (a private alias `browser-suspension` with the suspension's files, each a
  `--js-library` since T12 and `<library>/webcpp/asio//asio`, folded into `/webcpp/crypto//browser` by
  Task 2), `test/Jamfile`, `doc/tables/crypto.json` (the two errors' rows), `meta/include-boundaries.json`
  (only `detail/browser/*.hpp` and `backends/browser.hpp` include `<emscripten.h>`).

**Interfaces:**
- Consumes: asio's `webcpp-suspend` usage requirements; Emscripten's `__async` JS library
  functions.
- Produces:

```cpp
// <webcpp/crypto/error.hpp>: the next two free values (22 and 23 unless primitives took one)
cannot_suspend = 22,          // "this call waits for the browser's WebCrypto, but the WebAssembly stack
                              //  cannot suspend here (a static initializer before main, a plain export
                              //  called from a JavaScript event, a main_thread_context handler, a worker
                              //  thread); call it on main's stack or an export listed for suspension,
                              //  or call its async_ form"
key_on_another_thread = 23,   // "this key lives in another thread's WebCrypto: use it on the thread that made it"

// <webcpp/crypto/detail/browser/suspension.hpp>: Emscripten only (an #error elsewhere, naming the fix)
extern "C" int webcpp_crypto_can_suspend() noexcept;                  // webcrypto.js, a plain import
extern "C" int webcpp_crypto_wait(int promise_handle) noexcept;      // webcrypto.js, __async: true;
                                                                     // returns an envelope's handle
namespace webcpp::crypto::detail::browser {
[[nodiscard]] inline boost::system::result<void> require_suspension() noexcept;  // cannot_suspend or success
// Waits for a promise (a handle of webcrypto.js's table of pending promises) by suspending;
// the promise never rejects (it is an envelope's), so the wait never throws.
[[nodiscard]] inline std::uint32_t wait(std::uint32_t promise_handle) noexcept;
}
```

```js
// src/browser/suspension.js, the pre-js as first planned (T12 replaced it with a JavaScript
// library of its own, design D5): the bookkeeping of design D5.
(() => {
  const state = { initialized: false, running: [], asyncCcall: 0 };
  globalThis.__webcppCryptoSuspension = state;   // read by webcpp_crypto_can_suspend
  // JSPI: patched while this module instantiates (R5), restored after its exports are instrumented.
  const originalPromising = WebAssembly.promising, OriginalSuspending = WebAssembly.Suspending;
  if (typeof originalPromising === 'function') {
    WebAssembly.promising = (f) => { const p = originalPromising(f); return (...args) => {
      const activation = {}; state.running.push(activation);
      const result = p(...args);
      if (state.running.at(-1) === activation) state.running.pop();       // returned without suspending
      return result.finally(() => { const i = state.running.indexOf(activation); if (i >= 0) state.running.splice(i, 1); });
    }; };
    WebAssembly.Suspending = function (f) { return new OriginalSuspending((...args) => {
      const r = f(...args);
      if (r && typeof r.then === 'function') { const a = state.running.pop();
        return r.finally(() => { if (a) state.running.push(a); }); }       // resumes before WebAssembly does
      return r; }); };
    Module['preRun'] = [].concat(Module['preRun'] || [], () => {          // exports instrumented by now (spike-checked)
      WebAssembly.promising = originalPromising; WebAssembly.Suspending = OriginalSuspending; });
  }
  Module['onRuntimeInitialized'] = ((previous) => () => { state.initialized = true; previous?.(); })(Module['onRuntimeInitialized']);
})();
```

  `webcpp_crypto_can_suspend` (in `webcrypto.js`, reading `globalThis.__webcppCryptoSuspension`): under JSPI
  `state.running.length > 0`; under Asyncify `state.initialized && Asyncify.currData === null &&
  Asyncify.state === Asyncify.State.Normal && (Asyncify.exportCallStack[0] is main's wrapper ||
  state.asyncCcall > 0)`, `ccall` wrapped to count `{async: true}` calls; a worker thread (an
  `ENVIRONMENT_IS_PTHREAD` build's worker) answers 0.

- [ ] **Step 1: Write the failing tests.** `browser_suspension_test.cpp` (Emscripten only, both
  variants, exceptions on and off): `require_suspension()` succeeds in `main`, before and after an
  `io_context` run's suspension and inside a handler; `wait` of a promise that resolves after a
  10 ms timer returns its envelope with the value; a plain export `refused_from_event` called by
  `browser_entries.mjs` from `setTimeout` while `main` is suspended in `run` returns
  `cannot_suspend`, and a JSPI-listed export `allowed_from_event` (`-sJSPI_EXPORTS=...`,
  `ccall(..., {async: true})` under Asyncify) succeeds; the counter of WebCrypto calls the test's
  JavaScript keeps stays 0 after a refusal. `browser_static_initializer_test.cpp`: a static
  object's constructor calls `require_suspension()` (Task 6 changes it to
  `p256::basic_keypair<backends::browser>::generate()`), stores the result; `main` checks
  `error::cannot_suspend`, prints `static initializer: ` and the `message()`; its `.expected`
  holds that line. `error_test`: the two values' messages and categories. Register the four
  builds of each (JSPI and Asyncify, exceptions on and off) in `test/Jamfile` under a local rule
  `browser-run` (Emscripten only; the Asyncify twins collected into `.asyncify` for Task 12's
  lane).
- [ ] **Step 2: Run, expect failure:** `B2 toolset=emscripten libs/crypto/test//browser_suspension`:
  `detail/browser/suspension.hpp` does not exist.
- [ ] **Step 3: Implement** the two files and the errors as above. Before writing the C++, rerun
  the design's spike (its table) with the pre-js as written, in both variants, from a scratch
  program in the stream's folder (not committed): if `preRun` comes before the exports'
  instrumentation in Emscripten 6.0.11, restore in `Module['instantiateWasm']`'s completion
  instead, and record the hook in `reference/STATUS.md`.
- [ ] **Step 4: Run.** The Emscripten lane and the Asyncify builds over `libs/crypto/test//browser_suspension
  libs/crypto/test//browser_static_initializer libs/crypto/test//error`; the five local lanes over
  `libs/crypto/test//error` (the new values everywhere). Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: the browser's suspension, where the stack can suspend and the error where it cannot, with the static initializer's message test`. Lint step.

**Lanes:** the five local lanes (error), Emscripten JSPI and Asyncify, exceptions on and off;
MSVC 14.3 and 14.5 x64 debug over `libs/crypto/test//error`.

---

### Task 2: `backends::browser`: the tag, the target, the key table and the two waits

Model tier: most capable. Covers tasks.md 1.2; D1, D3, D6, D9, R1 to R3, R10.

**Files:**
- Create: `include/webcpp/crypto/backends/browser.hpp`, `include/webcpp/crypto/detail/browser/envelope.hpp`,
  `src/browser/webcrypto.js`, `test/browser_backend_test.cpp`, `test/messages/{browser_off_emscripten,browser_async_main_thread_context}/`.
- Modify: `include/webcpp/crypto/detail/asynchronous.hpp` (`asynchronous_backend_v<backends::browser>`
  true, declared beside the tag), `doc/tables/generate.py` and `generate_test.py` (a backend row's
  `"exports_secret_keys"`, default true, written as `detail::exports_secret_keys_v` into
  `detail/capabilities.hpp`; a non-boolean value is a fault), `include/webcpp/crypto/detail/secret_keys.hpp`
  (new: `detail::refuse_secret_key_export<Backend>()`, the one `static_assert` and text of design
  D16), every key pair's `secret()` (Ed25519, X25519, P-256, secp256k1), Ed25519's conversion to
  X25519, the private value codecs' `encode` and crypto's pair check in `formats.hpp` (each calls
  the refusal first), `test/secret_keys_test.cpp` and
  `test/messages/{secret_on_keeping_backend,pkcs8_on_keeping_backend,raw_on_keeping_backend}/`
  over the test-only opaque backend, which declares the trait false in `test/backends/opaque.hpp` (it is outside the table, backend-concepts' R6) (owner decision 6), `include/webcpp/crypto/config.hpp` (`backends::browser`
  declared), `build.jam` (`alias browser`, its usage requirements: `browser-suspension`,
  `--js-library src/browser/webcrypto.js`, `-lembind` unless asio gives it; refused off Emscripten
  by the generator's message), `doc/tables/crypto.json` (the backend `browser`: targets
  `emscripten`, asynchronous, its Jamfile line, its fixes; no cell yet), the generator's output,
  `include/webcpp/crypto.hpp`'s comment (leaves out `backends/browser.hpp`, webcpp::asio).

**Interfaces:**
- Consumes: Task 1; asio's `browser::async_await`.
- Produces:

```cpp
// <webcpp/crypto/detail/browser/envelope.hpp>
namespace webcpp::crypto::detail::browser {
struct envelope {                       // a settled promise, read from webcrypto.js's table
    std::uint32_t handle = 0;           // released by the destructor (webcpp_crypto_envelope_release)
    [[nodiscard]] bool ok() const noexcept;
    [[nodiscard]] dom_error error_name() const noexcept;     // OperationError, NotSupportedError, DataError,
                                                             // InvalidAccessError, other, no_subtle
    std::size_t copy_bytes(std::span<std::uint8_t> output) const noexcept;  // the value's bytes, at most output.size()
    [[nodiscard]] std::uint32_t key_handle() const noexcept; // for an import or a generation
};
enum class dom_error : unsigned char { none, operation, not_supported, data, invalid_access, other, no_subtle };
enum class operation_kind : unsigned char { seal, open, sign, verify, agree_x25519, agree_p256, import, generate };
[[nodiscard]] boost::system::error_code map_error(operation_kind, dom_error) noexcept;   // design D8's table

// The asynchronous wait (D9): async_initiate; start() gives the promise's handle; on settlement
// finish(envelope, value) fills the completion's value; cancellation completes at once with
// operation_aborted and the empty value. Executor: an io_context's (static_assert for a concrete
// one, errc::invalid_argument posted for a type-erased one).
template <class Value, class Executor, class Start, class Finish, class Token>
auto async_settle(Executor const& executor, Start start, Finish finish, Token&& token);
template <class Executor, class Start, class Finish, class Token>      // a completion without a value
auto async_settle_void(Executor const& executor, Start start, Finish finish, Token&& token);
}

// <webcpp/crypto/backends/browser.hpp>: Emscripten only
namespace webcpp::crypto::backends { struct browser { static constexpr std::string_view name = "browser"; }; }
namespace webcpp::crypto::detail {
template <> inline constexpr bool asynchronous_backend_v<backends::browser> = true;
struct browser_key_state { std::uint32_t handle = 0; std::uint32_t thread = 0; };  // reset deletes the entry
template <> struct async_engine<backends::browser>;   // its members added by Tasks 3 to 6
}
```

```js
// src/browser/webcrypto.js (addToLibrary): the table and the envelopes; each operation's
// function joins in Tasks 3 to 6, each `(inputs...) => promise handle`.
//   $webcppCrypto: { keys: Map<handle, {key, thread}>, pending: Map<handle, Promise<envelope>>,
//                    envelopes: Map<handle, {ok, value, name}>, next: 1, calls: 0 }
//   webcpp_crypto_settle(promise) -> handle: wraps a promise into one that always fulfils with
//     an envelope, catching a synchronous throw too; every secret Uint8Array given to it in
//     `wipe` is filled with 0 when it settles.
//   webcpp_crypto_wait(handle) (__async: true): awaits pending[handle], stores the envelope,
//     returns its handle.
//   webcpp_crypto_promise_value(handle) -> emscripten::val handle, for async_await (D9).
//   webcpp_crypto_key_delete(handle), webcpp_crypto_key_thread(handle), webcpp_crypto_thread_id().
```

- [ ] **Step 1: Write the failing tests.** `secret_keys_test.cpp` (native and every target):
  the trait true for every shipped native backend; its three message tests over the opaque test
  backend with the trait false (the refusal's text naming the backend, before any capability
  assertion), and an agreement's shared secret and a decode of `pkcs8` still compiling there.
  `browser_backend_test.cpp` (four builds): the tag's
  name; `asynchronous_backend_v<backends::browser>`; a test-only operation `echo` (in
  `test/support/browser.hpp`, a JS function of the test's own `--js-library` that resolves after a
  timer, rejects, or throws synchronously by its argument) through `wait` and `async_settle`:
  the value, `backend_failure` for a rejection and for a throw (and the test's C++ destructor
  counter shows every frame unwound normally), `operation_aborted` and the empty value on a
  cancellation, the completion never inline (`io_context`'s callback flag), a type-erased
  `any_io_executor` over a `main_thread_context` refused with `errc::invalid_argument` (pthreads
  build); the key table empty after a key's `reset`, `key_on_another_thread` from a pthread
  (`<threading>multi` build). `browser_off_emscripten`: including `backends/browser.hpp`
  natively stops with D1's text. `browser_async_main_thread_context`: a concrete
  `main_thread_context` executor stops with "the browser's asynchronous calls need an
  io_context's executor".
- [ ] **Step 2: Run, expect failure:** `backends/browser.hpp` does not exist.
- [ ] **Step 3: Implement** as above. The envelope's handle is released by `envelope`'s destructor;
  the pending map holds a promise until its envelope is read. Rerun the generator.
- [ ] **Step 4: Run.** The Emscripten lane and the Asyncify builds over `browser_backend`; the
  five local lanes over `libs/crypto/test//capabilities libs/crypto/test//convenience_header` and
  the messages; MSVC 14.3 and 14.5 x64 debug over `libs/crypto/test` (config and the table
  changed).
- [ ] **Step 5: Commit, lint.** `crypto: backends::browser, its target, its key table and the two waits for a settled promise`. Lint step.

**Lanes:** the five local lanes, Emscripten JSPI and Asyncify, MSVC 14.3 and 14.5 x64 debug.

---

### Tasks 3 to 6: each algorithm (one pattern)

Each adds one engine to `backends/browser.hpp` and its functions to `webcrypto.js`, through
backend-concepts' seams, so that the public members, which do not change, reach it in all four
forms:

1. **The JavaScript function per operation** returns `webcpp_crypto_settle(<WebCrypto's promise>)`
   with D2's call; its inputs copied (`HEAPU8.slice`), secrets in its `wipe` list.
2. **The engine** (`detail::browser_<algorithm>_engine`), a specialization with the marker
   `is_specialization`, its `state` a `browser_key_state` (plus the public bytes for a key pair),
   each operation as three pieces: `start_<op>` (calls the JS function, returns the promise's
   handle), `finish_<op>(envelope const&, outputs...)` (copies the value, maps the error by D8), and
   the synchronous engine function `<op>` = `require_suspension()`, then the thread check, then
   `finish_<op>(envelope{wait(start_<op>(...))}, ...)`.
3. **`async_engine<backends::browser>`'s member** of the same name: `async_settle` over the same
   `start_<op>` and `finish_<op>`.
4. **The concepts asserted** beside the engine: `static_assert(detail::backend::<capability><engine>)`
   for each of the table's cells (Task 7 adds the cells and the two-way check).
5. **The test** `browser_<algorithm>_test.cpp`, four builds: every form against the native
   backend's results (byte for byte where deterministic), Wycheproof's file of the algorithm on the
   browser, the errors of D8 for the operation, a refusal in a plain export (`cannot_suspend`), a
   moved-from object's `invalid_state`, a destroyed object during an asynchronous operation.

### Task 3: AES-GCM on the browser

Model tier: standard. Covers tasks.md 2.1; D2, D8, R14.

**Files:** modify `backends/browser.hpp` (`browser_gcm_engine<KeySize>`, 16, 24, 32),
`webcrypto.js` (`webcpp_crypto_gcm_import`, `_seal`, `_open`), `ciphers/gcm.hpp` (the incremental
open's refusal on an asynchronous backend: "WebCrypto's AES-GCM is one-shot: seal and open the
whole message, or use a native backend for the incremental open"); create
`test/browser_gcm_test.cpp`, `test/messages/gcm_incremental_on_browser/`.

**Interfaces:** the engine satisfies `detail::backend::gcm<E, KeySize>` (one-shot) and the
asynchronous `async_import`, `async_seal`, `async_open`; `seal` writes the ciphertext in place
from WebCrypto's `ciphertext || tag` and the tag into its span; `open` passes `data || tag`.

- [ ] **Step 1:** `browser_gcm_test.cpp`: Wycheproof's `aes_gcm_test.json` (12-byte nonces, 16-byte
  tags, keys of 16 and 32 bytes; 24 bytes where the engine has them, else `not_supported` at
  `from_key`), each case through `seal` and `async_seal` and equal to BearSSL's; `open` of a
  flipped tag `authentication_failed` with `data` zeroed; trystero's 16-byte nonce refused as on
  every backend (`invalid_nonce_size`) before WebCrypto. The message test.
- [ ] **Step 2:** run, expect failure (no specialization: the primary's generated refusal).
- [ ] **Step 3:** implement.
- [ ] **Step 4:** the Emscripten lane and Asyncify over `browser_gcm`; the five local lanes over
  `libs/crypto/test//gcm libs/crypto/test//async_gcm` and the message; MSVC 14.3 and 14.5 x64 debug
  over the same (gcm.hpp changed).
- [ ] **Step 5:** `crypto: AES-GCM on the browser in its four forms`. Lint step.

**Lanes:** the five local lanes, Emscripten JSPI and Asyncify, MSVC 14.3 and 14.5 x64 debug.

### Task 4: Ed25519 on the browser

Model tier: most capable (the first key pair; the policy's checks). Covers tasks.md 2.2; D2, D6,
D7, D10, owner decision 8.

**Files:** create `include/webcpp/crypto/detail/browser/public_keys.hpp` (target-independent:
`ed25519_public_from_seed(seed) -> result<std::array<uint8_t, 32>>` on libsodium, `x25519_...`,
`p256_...` on BearSSL, each holding no guard, called by the engine inside the public function's),
`include/webcpp/crypto/detail/ed25519_canonical.hpp` (target-independent:
`[[nodiscard]] bool ed25519_canonical(std::span<uint8_t const, 64> signature, std::span<uint8_t const, 32> public_key) noexcept`,
S below L, R's and A's y below p, A not in the 14-entry small-order blocklist, constant time over
public data), `test/browser_ed25519_test.cpp`, `test/ed25519_canonical_test.cpp` (native and every
target), `test/fuzz/ed25519_canonical_fuzz.cpp`, `test/messages/{browser_secret_ed25519,browser_pkcs8_encode_ed25519}/`;
modify `backends/browser.hpp` (`browser_ed25519_engine`), `webcrypto.js` (`_ed25519_generate`,
`_import_pkcs8`, `_ed25519_sign`, `_ed25519_verify`, `_public_raw`), `curves/ed25519/formats.hpp`
(the private encodes' refusal text of design D10 for a backend without `ed25519_export`),
`test/fuzz/Jamfile`, `test/timing_coverage_sodium_test.cpp` (the public-key helper entered
through `from_secret`'s guard).

**Interfaces:** the engine satisfies `ed25519_import`, `ed25519_generate`, `ed25519_public`,
`ed25519_signing`, `ed25519_verifying` and their asynchronous concepts; `verify` runs
`ed25519_canonical` first (`invalid_signature` without a call), then imports the public key
(cached by its bytes in the table, R8) and verifies.

- [ ] **Step 1:** `ed25519_canonical_test.cpp`: the ed25519-speccheck cases (the twelve) and
  Wycheproof's `ed25519_test.json`, `ed25519_canonical`'s verdict equal to libsodium's strict
  verification's on every case where the signature is otherwise valid. `browser_ed25519_test.cpp`:
  RFC 8032's vectors (from_secret, sign, both equal byte for byte in the four forms); generate,
  sign, verify on libsodium; the speccheck cases on the browser equal libsodium's; `public_key()`'s
  `spki` equal to libsodium's for the same seed; `decode<basic_keypair<browser>>(formats::pkcs8, ...)`
  of libsodium's PKCS#8; `eddsa_prehashed` on the browser stops the build (existing message,
  reworded by Task 7); `not_supported` with `Ed25519` deleted from `crypto.subtle` in a test-only
  pre-js. The two message tests (`secret()` and the private encode, the trait's text).
- [ ] **Step 2:** run, expect failure.
- [ ] **Step 3:** implement; `from_secret` writes the PKCS#8 with formats' encoder into a
  `secure::secret<48>`, computes the public key with `detail::browser::ed25519_public_from_seed`
  (owner decision 8; links `/webcpp/crypto//ed25519-default`, which `/webcpp/crypto//browser` does not bring:
  the generated refusal names the line), imports; `generate` uses `generateKey` and reads the public
  key with `exportKey("raw")`.
- [ ] **Step 4:** the Emscripten lane and Asyncify over `browser_ed25519`; the five local lanes over
  `ed25519_canonical` and the curve's tests and messages; the fuzz lane
  (`ed25519_canonical_fuzz`); the constant-time lane (`ed25519_canonical` on public data and the
  public-key helper on the secret, natively); MSVC 14.3 and 14.5 x64 debug over the curve's tests;
  arm64 14.5's timing set (the helper is entered under a guard).
- [ ] **Step 5:** `crypto: Ed25519 on the browser, canonical checked before WebCrypto, keys that never leave it`. Lint step.

**Lanes:** the five local lanes, Emscripten JSPI and Asyncify, fuzz, constant-time, MSVC 14.3 and
14.5 x64 debug, arm64 14.5's timing set.

### Task 5: X25519 on the browser

Model tier: standard. Covers tasks.md 2.3; D2, D6, D8, D10.

**Files:** modify `backends/browser.hpp` (`browser_x25519_engine`), `webcrypto.js`
(`_x25519_generate`, `_x25519_agree`), `detail/browser/public_keys.hpp` (X25519's),
`curves/x25519/formats.hpp` (the refusal text); create `test/browser_x25519_test.cpp`,
`test/messages/browser_secret_x25519/`.

- [ ] **Step 1:** RFC 7748's vectors (from_secret and agree, equal to libsodium's in the four forms);
  Wycheproof's `x25519_test.json` (a low-order peer `weak_public_key` from WebCrypto's
  `OperationError`, as libsodium's); generate on both sides, equal secrets; `not_supported` with
  `X25519` removed; the message test.
- [ ] **Step 2 to 5:** as the pattern; commit `crypto: X25519 on the browser in its four forms`.

**Lanes:** the five local lanes, Emscripten JSPI and Asyncify, MSVC 14.3 and 14.5 x64 debug.

### Task 6: P-256 on the browser

Model tier: most capable (two keys per key pair, low S, lazy imports). Covers tasks.md 2.4; D2,
D6, D7, D10, R8, R9, owner decision 10.

**Files:** modify `backends/browser.hpp` (`browser_p256_engine`: the state holds the ECDSA and the
ECDH handles and the 65 public bytes; `browser_p256_public_engine` for
`basic_public_key<backends::browser>`, its state the 65 bytes and a lazily imported handle per
use), `webcrypto.js` (`_p256_import_twice`, `_p256_sign`, `_p256_verify`, `_p256_agree`,
`_import_public_raw`), `detail/browser/public_keys.hpp` (P-256's on BearSSL),
`curves/p256/formats.hpp` (the refusal text); `test/browser_static_initializer_test.cpp` (the
constructor now calls `p256::basic_keypair<backends::browser>::generate()`); create
`test/browser_p256_test.cpp`, `test/messages/browser_secret_p256/`.

**Interfaces:** the key pair satisfies `p256_import`, `p256_public`,
`p256_ecdsa_message_signing`, `p256_ecdh` and the asynchronous ones; no `p256_generate`:
`generate()` takes backend-concepts' path (`random_device`, then `p256_import`) (owner decision
10); the public key type satisfies `p256_ecdsa_message_verifying`; no digest forms
(`p256_ecdsa_signing`, `p256_ecdsa_verifying`): WebCrypto's ECDSA hashes the message itself (T68). `sign` returns `ecdsa_signature{...}.low_s()`; `verify` under
`low_s_only` refuses a high S before WebCrypto.

- [ ] **Step 1:** RFC 6979 A.2.5's key (from_secret): its signature of "sample" verifies on BearSSL
  and BearSSL's on the browser, under both policies; 200 random messages, every browser signature
  low S; RFC 6979's high-S signature under `any_s` accepted and under `low_s_only`
  `invalid_signature` with no WebCrypto call (the call counter); Wycheproof's
  `ecdsa_secp256r1_sha256_p1363_test.json` (every case, the browser's verdict under `any_s`
  equal to BearSSL's) and `ecdh_secp256r1_ecpoint_test.json` (shared x equal to the file's);
  generate, sign, agree with a BearSSL peer, equal secrets; a public key decoded from `spki`
  imported only at its first `verify` (the call counter); the static initializer's test now
  exercises `generate()`. The message test.
- [ ] **Step 2 to 3:** as the pattern.
- [ ] **Step 4:** the Emscripten lane and Asyncify over `browser_p256` and
  `browser_static_initializer`; the five local lanes over P-256's tests and messages; the
  constant-time lane (the public-key helper); MSVC 14.3 and 14.5 x64 debug over P-256's tests.
- [ ] **Step 5:** `crypto: P-256 on the browser, one key for ECDSA and one for ECDH, low S, the public key imported when first used`. Lint step.

**Lanes:** the five local lanes, Emscripten JSPI and Asyncify, constant-time, MSVC 14.3 and 14.5
x64 debug.

### Task 7: The capability table and the refusals for both forms

Model tier: standard. Covers tasks.md 2.5; D14, R11.

**Files:** modify `doc/tables/crypto.json` (the browser's cells of D14 with their capabilities and
`runtime` annotations, the asynchronous operations' browser entries, the fixes), the generator's
outputs (rerun), `detail/asynchronous.hpp` (`refuse_aead_on_asynchronous_backend`'s text: "...
no form of them runs on the browser's backend; name a native backend for them"), `signing.hpp`
and `curves/ed25519.hpp` (the prehashed and Ed25519ph refusals worded for both forms),
`async.hpp` (every "backends::browser is asynchronous: call async_<name>" text removed, R11), the
message tests whose texts change, `test/capabilities_test.cpp` (generated).

- [ ] **Step 1:** `capabilities_test` (generated) gains the browser's cells; `supports_v` and
  `supports_capability_v` probes in a new `test/browser_capabilities_test.cpp`
  (`supports_v<p256, browser>`, `!supports_capability_v<capabilities::p256_export, browser>`,
  `!supports_capability_v<capabilities::p256_generate, browser>`, AES-192 present with its
  `runtime` note, `!detail::exports_secret_keys_v<browser>` and the trait true for every native
  backend; `capabilities_test` (generated) checks that no engine of a backend whose trait is false
  satisfies an `*_export` concept) and a run-time case of every `runtime` cell in node with the algorithm removed.
- [ ] **Step 2:** run, expect failure (no cells).
- [ ] **Step 3:** write the cells; rerun the generator; reword the refusals and their message tests.
- [ ] **Step 4:** the five local lanes over `libs/crypto/test` (the generated test everywhere);
  Emscripten Asyncify over the browser tests; MSVC 14.3 and 14.5 x64 debug over `libs/crypto/test`.
- [ ] **Step 5:** `crypto: the browser's capability cells checked both ways, the refusals of what WebCrypto lacks worded for both forms`. Lint step.

**Lanes:** the five local lanes, Emscripten Asyncify, MSVC 14.3 and 14.5 x64 debug.

---

### Task 8: Errors, cancellation, lifetime and the detector's table

Model tier: standard. Covers tasks.md 3.1; D5, D6, D8, D9.

**Files:** create `test/browser_errors_test.cpp`, `test/browser_keys_test.cpp`,
`test/browser_entries_test.cpp` (the spike's table as a test: static initializer, plain export
during and after `main`'s suspension, listed export, `main_thread_context` handler in a pthreads
build, worker thread), `test/support/browser_faults.js` (a test-only pre-js that removes
algorithms from `crypto.subtle`, makes `importKey` throw synchronously, counts calls).

- [ ] **Step 1:** every row of D8's table on each operation (forced through the faults pre-js);
  `crypto.subtle` absent (`not_supported`); cancellation of each asynchronous operation (outputs
  zeroed, one completion, the key kept until the promise settles); a key moved, destroyed, used
  from another pthread; the entries' table with its expected outcome per variant.
- [ ] **Step 2 to 3:** fix what fails at its cause.
- [ ] **Step 4:** the Emscripten lane and Asyncify over the three tests, with `<threading>multi`
  twins where a pthread is used; the five local lanes over nothing new (no shared header changed;
  skip if so).
- [ ] **Step 5:** `crypto: the browser's errors, cancellation and key lifetime pinned, and the entries that cannot suspend tested on both variants`. Lint step.

**Lanes:** Emscripten JSPI and Asyncify (single- and multi-threaded builds).

### Task 9: HPKE on the browser

Model tier: most capable (a composed asynchronous operation). Covers tasks.md 3.2; D11.

**Files:** modify `public_key_encryption/hpke.hpp` and `hpke/context.hpp` (the browser suites;
ChaCha20-Poly1305's refusal on a browser suite), `async.hpp` (hpke's asynchronous members: on a
suite with a browser step, `detail::hpke_async_chain`, an `asio::async_compose` state machine over
`async_generate`, `async_agree` (one or two), the labeled HKDF inline, `async_from_key`, then
`async_seal` or `async_open`; R8's refusal removed); `test/hpke_async_test.cpp` (the stand-in
`opaque_async` suite composes instead of refusing); create `test/browser_hpke_test.cpp`,
`test/messages/hpke_chacha_on_browser/`.

**Interfaces:**

```cpp
namespace webcpp::crypto::public_key_encryption::hpke::detail {
// One composed operation per asynchronous HPKE entry on a suite with an asynchronous step; its
// steps run in order, each awaited; a cancellation reaches the step in flight; every secret<N>
// of the chain lives in the operation's state and is wiped when the state is destroyed.
template <class Suite, class Operation> struct hpke_async_chain;   // Operation: begin_sending, begin_receiving,
                                                                   // seal_single_shot, open_single_shot,
                                                                   // derive_from_seed
}
```

- [ ] **Step 1:** the CFRG entries of DHKEM(X25519) and DHKEM(P-256) with HKDF-SHA256 and
  AES-128-GCM, AES-256-GCM and export-only, every mode, through `detail::hpke_access::
  begin_sending_with_ephemeral_seed` on the browser, synchronous and asynchronous, every
  ciphertext and export equal to the file's; `hpke::backends<browser, sodium>` with
  ChaCha20-Poly1305 against the CFRG ChaCha entries; a cancellation between `async_agree` and
  `async_from_key` (Review Focus 5); a static-initializer call of `Suite::seal` gives
  `cannot_suspend`; the message test.
- [ ] **Step 2 to 3:** as above.
- [ ] **Step 4:** the Emscripten lane and Asyncify over `browser_hpke`; the five local lanes over
  hpke's tests (`hpke_async` changed) and the message; MSVC 14.3 and 14.5 x64 debug over hpke's
  tests.
- [ ] **Step 5:** `crypto: HPKE on the browser, its asynchronous forms composed from the browser's steps`. Lint step.

**Lanes:** the five local lanes, Emscripten JSPI and Asyncify, MSVC 14.3 and 14.5 x64 debug.

---

### Task 10: Cobalt: the example and the test

Model tier: standard. Covers tasks.md 4.1; owner decision 3, D13, R12.

**Files:** create `example/async_cobalt.cpp` and `.expected`, `test/async_cobalt_test.cpp`;
modify `example/Jamfile`, `test/Jamfile` (the builds below), `doc/tables/crypto.json` (the
example's use case).

**Interfaces:** none new; the code is design D13's, with `test/async_cobalt_test.cpp` adding the
error path and a cancellation (`cobalt::race` of an `async_sign` against a timer of 0 on the
browser, the sign losing: `operation_aborted`).

The builds (Cobalt's own Jamfile model, `libs/cobalt/test/Jamfile`):

```jam
for local handling in on off
{
    local requirements = <library>/webcpp/cobalt//cobalt <library>/webcpp/crypto//p256-default
                         <exception-handling>$(handling)
                         <toolset>emscripten:<library>/webcpp/crypto//browser ;
    crypto-cobalt-run async_cobalt_exceptions_$(handling) : async_cobalt_test.cpp
      : $(requirements) <conditional>@native-main-supported : native wasip2 wasip3 emscripten ;
    crypto-cobalt-run async_cobalt_exceptions_$(handling)_asyncify : async_cobalt_test.cpp
      : $(requirements) <webcpp-suspend>asyncify : emscripten ;
    .asyncify += async_cobalt_exceptions_$(handling)_asyncify ;
}
```

  (`native-main-supported` is Cobalt's rule, copied: no MSVC build without exceptions.)

- [ ] **Step 1:** the test and the example as in D13, with checks of every value and error.
- [ ] **Step 2:** run, expect failure (missing files).
- [ ] **Step 3:** write them; the example's `.expected` is the same on every target (it prints no
  signature bytes).
- [ ] **Step 4:** the five local lanes and Asyncify over `async_cobalt*` and the example; MSVC 14.3
  and 14.5 x64 debug (exceptions on only, per the rule).
- [ ] **Step 5:** `crypto: crypto's asynchronous calls with Cobalt, an example and a test on every target`. Lint step.

**Lanes:** the five local lanes, Emscripten Asyncify, MSVC 14.3 and 14.5 x64 debug.

### Task 11: The browser beside native backends

Model tier: fast. Covers tasks.md 4.2; D12.

**Files:** create `example/browser_and_native.cpp` and `.expected` (Emscripten only: a browser
P-256 key pair and a native secp256k1 key pair sign; native ChaCha20-Poly1305 and browser
AES-256-GCM seal; the browser signature verified on BearSSL, BearSSL's on the browser; a public key
carried between backends by `formats::raw`), `test/messages/{secp256k1_on_browser,chacha20_on_browser}/`;
modify `example/Jamfile`.

- [ ] **Step 1 to 5:** the example and the two message tests (the generated refusals name the
  native backends); the Emscripten lane and Asyncify; commit
  `crypto: an example of the browser beside native backends`. Lint step.

**Lanes:** Emscripten JSPI and Asyncify; native clang for the messages.

### Task 12: The lanes `asyncify` and `browser`, the stack and the sizes

Model tier: standard. Covers tasks.md 4.3; D15, R13; the foundation's task 4.4.

**Files:** create `test/browser/Jamfile`, `test/browser/run.mjs`, `test/browser/page.html`,
`test/browser/package.json` and `package-lock.json` (puppeteer, pinned as webrtc's),
`test/browser/browser_oracle_test.cpp`, `test/browser_asyncify_stack_test.cpp`,
`example/sizes` entries (`webcpp.size-table` of the two examples); modify `test/Jamfile`
(`build-project browser ;`; `webcpp.lane asyncify : $(.asyncify) : emscripten ;` is there
since the review 7 fold, T89),
`meta/` (the lanes' descriptions if crypto lists them), `doc/tables/crypto.json` (the lanes);
the superproject's `AGENTS.md`, whose crypto row names only the lane `c-suites`: it names all of
crypto's own lanes, `c-suites`, `constant-time`, `fuzz`, `sizes`, `asyncify` and `browser` (T90).

**Interfaces:** `test/browser/Jamfile` is webrtc's model: a local rule `program` that declares,
for each twin (exceptions on and off), `webcpp.variants` (both suspension variants) and a
`webcpp.drive` of `run.mjs` (`--program`, `--expected "browser oracle: ok"`, bound 240 s);
`webcpp.lane browser : $(.drives) : emscripten ;`. `browser_oracle_test.cpp` runs, for AES-GCM,
Ed25519, X25519 and P-256, the vectors and 200 seeded random cases against every native backend
that has the algorithm on Emscripten (libsodium, BearSSL), byte for byte where deterministic and
by cross-verification where not, and prints the line. In the real browsers (Chrome, and Firefox
where the lane drives it) the oracle also runs Wycheproof's `x25519_test.json` through the four
forms of `agree`, each verdict libsodium's (T64): a browser that refuses some peer keys at import
breaks the parity with libsodium that node's run shows.

- [ ] **Step 1:** the oracle test (node first, as a `browser-run` in the ordinary lane, then the
  Chrome drive); the Asyncify stack test (debug and release, exceptions on and off; reads the
  deepest unwind of `sign`, `seal` and HPKE's `begin_sending` and fails above 4096 bytes, asio's
  `asyncify_stack` reader).
- [ ] **Step 2 to 3:** as needed; `npm ci` in `test/browser/` (not committed: `node_modules`).
- [ ] **Step 4:** `$W/heavy.sh browser-backend B2 toolset=emscripten libs/crypto/test/browser//browser`;
  `B2 toolset=emscripten libs/crypto/test//asyncify`; the size tables in release
  (`variant=release`), their numbers on the page by Task 13.
- [ ] **Step 5:** `crypto: the lanes asyncify and browser, the oracle against the native backends in node and Chrome, and Asyncify's stack measured`. Lint step.

**Lanes:** Emscripten JSPI (node), `asyncify`, `browser` (Chrome); the sizes in release.

---

### Task 13: The guide

Model tier: standard. Covers tasks.md 5.1.

**Files:** create `doc/browser.adoc` (the backend and its algorithms, the four forms, where the
stack can suspend and the error, the two undetected cases, the keys that never leave, the formats
on browser keys, the policies, ECDSA's randomness, mixing with native backends and its example,
HPKE on the browser, the sizes of JSPI and Asyncify, the lanes; the Cobalt paragraph of D13
verbatim); modify `doc/async.adoc` (the browser rows, the Cobalt paragraph, the example
`async_cobalt`), `doc/formats.adoc` (D10), `doc/errors.adoc` (the two errors), `doc/backends.adoc`,
`doc/choosing_backend.adoc`, `doc/hpke.adoc` (the browser suites), `doc/index.adoc` or the nav
(the chapter), `doc/tables/crypto.json` (use cases, the browser's notes), the changelog's source
entry as crypto's `AGENTS.md` names it; rerun the generator.

The guide also says (review 7's ⚠️, T83): the browser's synchronous forms need a build that can
suspend (JSPI, or Asyncify through `/webcpp/crypto//browser`), and a call site that cannot
gives `cannot_suspend` at run time; this beside the refusal of AES-GCM's default not linked on
Emscripten, which offers `ciphers::gcm<ciphers::aes256<backends::browser>>` where BearSSL would
have run anywhere.

- [ ] **Step 1:** `python3 tools/doc/doc-check.py` over the new page fails (missing).
- [ ] **Step 2 to 3:** write the pages.
- [ ] **Step 4:** `B2 libs/crypto/doc doc`; `generate.py --check`; the examples' `.expected` on the
  Emscripten lane.
- [ ] **Step 5:** `crypto: the guide's browser chapter, Cobalt recommended for readable asynchronous code in the browser`. Lint step.

**Lanes:** the doc build; Emscripten over the examples.

### Task 14: The superproject

Model tier: fast. Covers tasks.md 5.2.

**Files (superproject):** `CODING-GUIDELINES.md` (crypto's state: the browser backend, its
synchronous forms by suspension and the detector's rule beside asio's run-family rule, the lanes
`asyncify` and `browser`; the roadmap's crypto line), `tools/test/fixtures/crypto_jamfiles/*`
where a fixture names a reworded refusal, the gitlink of `libs/crypto`.

- [ ] Run `python3 tools/test/crypto_jamfiles_test.py`, `crypto_jamfiles_format_test.py`,
  `python3 tools/ci/matrix_test.py` (the new own lanes are read from `declared-lanes`).
- [ ] Commit `guidelines: crypto's browser backend, its suspension rule and its lanes`,
  `tools: the crypto fixtures follow the browser's refusals`, and the gitlink. Lint step over the
  guidelines.

**Lanes:** the superproject's tool tests.

### Task 15: The delivery (a checklist the controller runs)

Model tier: the controller; the final review by the most capable model.

- [ ] Every repository: `git fetch origin`; if `origin/main` moved (crypto, superproject,
  proposals), merge it into the branch (never rebase), re-run the lanes it touches, commit.
- [ ] Commit everything; `$W/browser-backend/refresh-tree.sh`.
- [ ] Lanes, each from scratch, one build directory each, through heavy.sh:

```bash
B2="env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam"
H="$W/heavy.sh browser-backend"; T="libs/crypto/test libs/crypto/example libs/crypto/test/fuzz"
$H $B2 -a --dump-tests --build-dir=bin/lane-clang --out-xml=clang.browser.xml toolset=clang $T
$H $B2 -a --dump-tests --build-dir=bin/lane-gcc-15 --out-xml=gcc-15.browser.xml toolset=gcc-15 $T
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip2 --out-xml=wasip2.browser.xml toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh $T
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip3 --out-xml=wasip3.browser.xml toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh $T
$H $B2 -a --dump-tests --build-dir=bin/lane-emscripten --out-xml=emscripten.browser.xml toolset=emscripten $T
$H $B2 -a --build-dir=bin/lane-asyncify toolset=emscripten libs/crypto/test//asyncify
$H $B2 -a --build-dir=bin/lane-chrome toolset=emscripten libs/crypto/test/browser//browser
```
  (wasip2 and wasip3 with `WEBCPP_WASIP2_TEST_TIMEOUT=1800 WEBCPP_WASIP3_TEST_TIMEOUT=1800`).
- [ ] The own lanes: `$H $W/browser-backend/ct-run/linux.sh crypto constant-time`,
  `$H $W/browser-backend/ct-run/linux.sh crypto fuzz`; crypto's `c-suites` lane; natively on this
  Mac the dudect programs.
- [ ] MSVC on the VM, the essential set: 14.3 and 14.5 x64 debug over `libs/crypto/test
  libs/crypto/example`; 14.5 arm64 debug over the timing set. Each `summarize.sh`: `new failures:`
  empty.
- [ ] Docs and tools: `$B2 doc`; `generate.py --check`; `generate_test.py`; the superproject's
  crypto fixture tests, `doc_test.py`, `matrix_test.py`.
- [ ] The report: `python3 tools/report/report.py` over the XML files, every cell green.
- [ ] Lints: macOS full `$H tools/lint/lint.sh --clang-format .local/wasi-sdk/bin/clang-format --clang-tidy .local/wasi-sdk/bin/clang-tidy`;
  Linux full `$H $W/linux-lint/run.sh --full $W/browser-backend/lane-tree`. Clean.
- [ ] The final whole-branch review (most capable model) over crypto and the superproject; fixes
  in their own commits; scoped re-runs, then the final head's lanes again if a fix touched a header
  or a `.js` file.
- [ ] The proposals: this change's `tasks.md` ticked and the foundation's 4.1 to 4.5,
  `.openspec.yaml` status `implementing` with `implementation:` the repositories, design and spec
  true to the build, `reference/STATUS.md` dated; `python3 tools/proposals.py readme` and `check`
  (0 problems); OpenSpec 1.10.0's `openspec validate --all --strict` in `libraries/crypto`.
- [ ] Pull requests, in merge order: crypto (`crypto/browser-backend`), the superproject (the
  gitlink at the merged `main`, the guidelines, the fixtures), then the proposals; each merged with
  a merge commit by the stream under the owner's autopilot instruction; no CI gates them; one CI at
  the end on the superproject's `main`, every job green (the new own lanes `asyncify` and `browser`
  among them).
- [ ] HANDBACK: `$W/browser-backend/HANDBACK.md` with the merged SHAs, the lanes' results, the
  sizes (JSPI and Asyncify, release), the final review's findings and fixes, the owner's answers to
  the owner's decisions 6 to 10 as built, and then the **pause**: the queue stops for the owner's review of the crypto
  work before webcpp::trystero's phase 2 (owner, 2026-11-23).

## Self-review (the planner's)

- Spec coverage: one implementation and every form (Tasks 2 to 6), the suspension and its refusal
  with the static initializer (Tasks 1, 6, 8), keys that never leave (Tasks 2, 4 to 6), the
  policies and low S (Tasks 4, 6), HPKE (Task 9), native beside it (Task 11), Cobalt (Task 10),
  the lanes (Task 12); the modified requirements: the backend (Tasks 2 to 7), every call
  synchronous (Tasks 1 to 6), the browser's errors (Task 8). No requirement without a task.
- The assumptions on backend-concepts are listed in design "What this change assumes" and read in
  the Preflight; a difference is a ruling in `STATUS.md`, not a stop.
- Estimate: 15 tasks; Tasks 1, 2, 4, 6, 9 and 12 large (about 3 h each), 3, 5, 7, 8, 10 and 13
  medium (about 1.8 h), 11 and 14 small (about 1 h), the delivery about 3 h: about 34 hours.
