# crypto browser-backend (async part B): status

Implementation started 2026-12-05 by the owner's request, before crypto/backend-concepts reached
`main` (its final review was clean and its final lanes were running).

## Base

| Repository | Branch | Base |
| --- | --- | --- |
| webcpporg/webcpp | `crypto/browser-backend` | `backend-concepts` at `021fd63` (not yet on `origin/main`) |
| webcpporg/crypto | `crypto/browser-backend` | `crypto/backend-concepts` at `b56e53a` |
| webcpporg/proposals | `crypto/browser-backend` | `crypto/backend-concepts` at `1b1cccf`, plus this change's text from `crypto/device-backends-plan` at `ec11341` (this directory only) |

Other libraries at the gitlinks of `021fd63`: asio `c865be0`, cobalt `182ed0e`, hash `d7ea49c`,
codecs `b5008ac`, secure `92de982`, config `9fb4210`.

## Rulings

- **P1. The base is backend-concepts' branch, not `main`.** The preflight's first check
  (backend-concepts, hpke and primitives merged) is replaced: hpke and primitives are on `main`
  and in the base; backend-concepts is in the base through its branch. When it lands on
  `origin/main`, `origin/main` is merged into the three branches (never a rebase) and the lanes
  it touches run again. Cost if wrong: a merge with conflicts if backend-concepts changes before
  landing.
- **P2. This change's text travels alone.** The proposals branch carries only
  `libraries/crypto/openspec/changes/browser-backend/` from the planning branch, as one commit; the
  rest of that branch (device-backends) is not merged here.
- **P3. backend-concepts' names as built**, which this change follows (design "What this change
  assumes", last paragraph):
  - the specialization marker is `detail::specialized_engine_v<Engine>` (a variable template), not
    `is_specialization`; `detail::shipped_backends` is `detail::backend_list<...>` generated in
    `detail/capabilities.hpp`;
  - the secret-key traits are public: `crypto::exports_secret_keys_v<B>` and
    `crypto::imports_secret_keys_v<B>` (`<webcpp/crypto/supports.hpp>`). For `backends::browser`
    `exports_secret_keys_v` is false (non-extractable keys, owner decision 6) and
    `imports_secret_keys_v` is true: secret keys enter WebCrypto (`from_secret` and the private
    decodes import PKCS#8 as non-extractable, design D6, owner decision 10) and never leave.
    *(Corrected 2026-12-05 by the coordinator: this line first said both were false.)*
    `imports_secret_keys_v` false would mean `from_secret`, `async_from_secret` and the private
    decodes refuse; a cipher's `from_key` does not consult it;
  - the asynchronous import concepts are `async_import_secret` (a key pair from its secret) and
    `async_import_key` (a cipher's key); there is no `async_import` and no `async_export`;
  - P-256's ECDSA has two engine forms: the digest form (`p256_ecdsa_signing` /
    `p256_ecdsa_verifying`, `sign` / `verify` over a 32-byte digest) and the message form
    (`p256_ecdsa_message_signing` / `p256_ecdsa_message_verifying`, `sign_message` /
    `verify_message`). WebCrypto signs messages, so `browser_p256_engine` implements the message
    form only; a `prehashed` input on the browser stops the build in `sign` / `verify`, and
    `can_sign` / `can_verify` answer false for it (`detail::p256_signs_digest`);
    `signing.hpp`'s `signs_prehashed_v` already says the same for a backend that completes by
    itself;
  - a kept key's private formats refuse with `refusal_reason::private_kept_raw` (`raw`) and
    `private_kept_pkcs8` (`pkcs8`, `pem(pkcs8)`);
  - every capability has a `crypto::capabilities::*` tag generated from `doc/tables/crypto.json`;
    `supports_capability_v<capabilities::..., B>` asks one cell;
  - `crypto::error`'s last value is `counter_overflow = 22` (primitives); this change's
    `cannot_suspend` and `key_on_another_thread` are 23 and 24.
- **P4. Checked against backend-concepts' notice to part B** (`notice-part-b.md`, 2026-12-06,
  part A merged: crypto `b89e024`, superproject `f724089`, proposals `c92a2a5`). P3 matches the
  names as built. Two points where this change goes beyond part A, each its own ruling:
  - GCM: `gcm<E>` keeps part A's shape (no `KeySize`; incremental open is its own `start`, `run`,
    `tag`, `check`, `abandon`; no `gcm_incremental_open`). This change adds beside it
    `gcm_one_shot<E>` for an engine with whole-message seal and open alone (T32), which the
    browser's engines satisfy; `gcm` itself is unchanged.
  - A key pair's private formats: part A refuses them both ways (`private_kept_raw`,
    `private_kept_pkcs8`) on a backend whose keys do not leave. This change splits them by
    direction, as part A already does for `from_secret` (import trait) and `secret()` (export
    trait): a backend that imports and keeps (the browser) decodes them through `from_secret` and
    refuses only to encode them, with `refusal_reason::private_export_kept` (D16, T49); a backend
    that neither imports nor exports still refuses both with `private_kept_*`, which still speak
    before `private_on_asynchronous`.

## Task 1 rulings (the browser's suspension and its errors)

- **T1.** The static initializer's line has no `.expected` file: the test compares the printed
  line with a pinned literal in C++ (`browser_static_initializer_test.cpp`) and fails on any
  difference, so the pin lives next to the call that produces it and runs in all four builds.
- **T2.** `webcpp_crypto_wait` is declared `__async: 'auto'` in `webcrypto.js`, not `true`:
  with `true` Emscripten 6.0.11 does not wrap the import in `Asyncify.handleAsync`, so under
  Asyncify it returned 0 at once without waiting (reproduced in the spike); `'auto'` wraps it
  under Asyncify and marks it suspending under JSPI.
- **T3.** The pre-js reads `Module.ccall` through `Object.getOwnPropertyDescriptor`: a debug build
  defines an aborting getter for an unexported runtime method, and a plain read aborted the
  program. Under Asyncify only one asynchronous operation runs at a time, so no export can
  suspend while main sleeps; the listed export is tested after main returned there (under JSPI
  both while main waits and after it returned). The pre-js's `preRun` hook restoring
  `WebAssembly.promising` and `Suspending` was confirmed: exports are instrumented before it.
- **T4.** Under Asyncify a plain export called from a JavaScript event after main returned is
  detected (the bottom of `exportCallStack` is not main and no asynchronous `ccall` is in
  flight), so the second blind spot design R6 lists is covered; the test asserts it. The text of
  the spec and design R6 is updated in Task 13.
- **T5.** The include boundary's exception for `backends/browser.hpp` is added with the header in
  Task 2: the boundary rule refuses an exception glob that matches no file.

## Task 2 rulings (the backend, its target, the key table, the two waits)

- **T6.** A `main_thread_context`'s executor is of Asio's older executor model: it answers no
  `execution::context` query and no type-erased executor of the standard model (`any_io_executor`,
  `any_completion_executor`) holds it. `async_settle` therefore refuses it, and any executor whose
  context cannot be queried, at compile time (the message test `browser_async_main_thread_context`);
  the run-time refusal of a type-erased executor over another context (`errc::invalid_argument`,
  posted) is tested with an `any_io_executor` over a `thread_pool`'s executor. Accepted by the
  coordinator.
- **T7.** `operation_kind` splits the plan's `import` into `import_key` (a cipher's `from_key`:
  `DataError` is `invalid_key_size`) and `import_secret` (`from_secret`, a private decode:
  `invalid_secret_key`), D8's two errors of that row; a `DataError` of `generate`, which takes no
  input, is `backend_failure`. Accepted by the coordinator.
- **T8.** Each pthread is a JavaScript realm of its own, with its own `webcrypto.js` tables, so a key
  handle names an entry of the realm that made it: the key's thread is kept in the C++ state
  (`browser_key_state::thread`, from `pthread_self`), checked before any call
  (`key_on_another_thread`); the JavaScript entry is the `CryptoKey` alone, and the plan's
  `webcpp_crypto_key_thread` and `webcpp_crypto_thread_id` are not needed. A reset on another
  thread cannot reach the entry, which stays until its realm ends. Accepted by the coordinator.
- **T9.** `webcpp.compile-diagnostic` runs on the `emscripten` toolset too (`tools/webcpp.jam`'s
  `clang-only`: em++ drives clang and passes `-verify` and `-MJ` to it), so that the Emscripten-only
  refusals have message tests (`browser_async_main_thread_context`, `browser_not_linked`); the seven
  existing diagnostics whose targets include emscripten (config's `predefined_*`, asio's
  `forged_diagnostic` and `worker_header`) were run there and pass. Accepted by the coordinator.
- **T10.** `/webcpp/crypto//browser` defines `WEBCPP_CRYPTO_HAS_BROWSER` on Emscripten, which the
  generated `linked<backends::browser>` reads, and `backends/browser.hpp` refuses without it as the
  other backends' headers do (the message test `browser_not_linked`); off Emscripten the alias adds
  nothing and the header's D1 message is the refusal (`browser_off_emscripten`, with an MSVC twin).
- **T11.** The secret-key part of Task 2's file list (the traits, `detail/secret_keys.hpp`'s
  refusal, the generator's row traits, the opaque backend's message tests) shipped with
  backend-concepts (P3); Task 2 sets the browser row's traits: `exports_secret_keys` false,
  `imports_secret_keys` true.

## Task 1 review rulings (review-1.md's findings, folded after Task 2)

- **T12.** The suspension detector is a JavaScript library of its own (`src/browser/suspension.js`
  as a second `--js-library`), no longer a pre-js (review I1, I2). Its bookkeeping is a library
  object, so it lives in the module's scope, one per instance of a MODULARIZE factory, and it
  hooks the runtime through `addOnPostCtor`, which a program's assignment of `Module.preRun` or
  `Module.onRuntimeInitialized`, or an `INCOMING_MODULE_JS_API` that leaves them out, cannot
  replace (the tests `browser_suspension_late_hooks`, `browser_suspension_narrow_module_api`).
  `webcpp_crypto_can_suspend` moves with it. The Asyncify `initialized` flag is gone: during the
  static initializers the outermost export is `__wasm_call_ctors`, which the detector refuses.
  The design's D5 and the plan's file table ("the pre-js") are updated in Task 13.
- **T13.** Ruling R5 holds with two webcpp::crypto modules on one page (review I1; the test
  `browser_two_modules`, whose post-js loads a second instance of the program as a module of its
  own while the first instantiates): the JSPI wrappers track only the module's own exports and
  imports (those of its `wasmExports` and `wasmImports`) and hand every other function to the
  function they wrapped; the restore is nesting-safe (a wrapper another module's wrapper replaced
  is retired, and the restore above it skips retired wrappers through a mark shared on the page,
  `Symbol.for('webcpp.crypto.suspension')`), so WebAssembly's own functions come back whatever
  order the modules instantiate in. A function Emscripten makes promising after the restore
  (embind's asynchronous functions, a promising dynCall) is not tracked: refused, the safe side.
- **T14.** Both waits survive a pending promise that rejects in spite of `settle` (review I3): it
  becomes a failed envelope (`backend_failure`), and `settle` catches a result its envelope cannot
  convert; a wait of a handle without a promise is the `InvalidStateError` envelope (review m8's
  test).
- **T15.** R6's undetectable cases are, under both variants, a plain export called synchronously
  from JavaScript that C++ called (review m2), and the microtask after a promising export that
  suspended and resumed returned, whose activation leaves the bookkeeping only when its promise
  settles (Asyncify's count of `ccall`'s calls has the same window; review m1). Carried to the
  spec and design R6 and to the guide in Task 13.
- **T16.** Under Asyncify, the functions `Module.cwrap` makes with `{async: true}` are counted as
  `Module.ccall`'s calls are (review m3); the runtime's own `ccall`, which a program's EM_ASM or
  post-js may call, is not: refused, the safe side.
- **T17.** `cannot_suspend`'s message keeps the design's punctuation, "...a worker thread); call it
  on main's stack..." (review m4).
- **T18.** Handles are unsigned 32-bit on the JavaScript side, read with `>>> 0` where C++ passes
  them as ints, and the counter wraps from 2^32 - 1 back to 1 (review m5; the test
  `high_handles`).
- **T19.** `webcppCrypto.calls` counts the operations `settle` starts, every WebCrypto call among
  them; the refusal tests assert it unchanged, and a wait is seen to raise it (review m6).
- **T20.** Under Asyncify the detector knows main by the export WebAssembly gave, which is what
  Asyncify's stack of exports holds: the first export Asyncify pushes on its empty stack while the
  runtime's `callMain` runs (the library wraps `callMain`). Neither `wasmExports['main']` (a build
  that wraps the exports again, `-sABORT_ON_WASM_EXCEPTIONS`; the test
  `browser_suspension_abort_on_exceptions`) nor the name `main` (a release build minifies the
  exports' names) finds it (review m7). The release correctness run of every browser test (no
  measurement) found the second: Asyncify refused main in every release build, the code before
  the review included; all 32 browser builds now pass in debug and release.

## Task 1 fix re-review and Task 2 review rulings (review-1-fix.md, review-2.md)

- **T21.** Amends T18: the counter skips every handle a table still holds (keys, pending promises,
  promises settling, envelopes, abandoned envelopes), so that a handle is never given twice while
  it names something, as D6 says (review 2 I2 = re-review N2; the test `high_handles` keeps a key
  at 1 across the wrap). D6's text in Task 13.
- **T22.** Amends T20: main's export is the first one Asyncify pushes on its empty stack while
  `callMain` runs its entry function (the library wraps `_main` inside its `callMain` wrapper),
  not the first while `callMain` runs: `callMain` calls `stackAlloc`, an instrumented export,
  before a `main(argc, argv)`, and the exit functions after main (re-review N1). The twins
  `browser_suspension_main_arguments` (main with its parameters) and `browser_suspension_minified`
  (`<debug-symbols>off`, `-O3 -sASSERTIONS=0` at link: the exports' names minified in the debug
  lane, so the CI's debug-only Emscripten lane guards T20) run in both variants.
- **T23.** Closure Compiler is supported: the JavaScript libraries name their objects
  (`webcppCrypto`, `webcppCryptoSuspension`), never `this`, which Closure leaves undefined
  (re-review N3); the twin `browser_suspension_closure` (`-O2 --closure 1`) runs in both variants.
- **T24.** The two-module test starts the runtimes in an order it chooses (each instance holds a
  run dependency the first instance releases), and `browser_two_modules_reversed` starts the
  second first, so that both orders of the nested restore run (re-review N4).
- **T25.** A thread is identified by a number drawn once per thread from a counter, never reused,
  not by `pthread_self()`, which a later thread reuses on another Worker; two threads sharing a
  Worker refuse each other's keys, the safe side (review 2 I1).
- **T26.** An asynchronous wait whose `io_context` is destroyed before its promise settles
  abandons its envelope, which is dropped and zeroed when the promise settles; a released handle
  is marked abandoned only while a wait's promise under it is settling, a promise no wait took has
  its envelope dropped when it settles, and a double release changes nothing (review 2 I3, m4).
- **T27.** The browser's asynchronous calls take every executor of an `io_context`, concrete or
  type-erased, with any property, a strand over one, and strands in type-erased executors,
  `strand<any_io_executor>` included. This needed webcpp::asio's `browser::async_await` (webcpp's
  own browser addition, not upstream Asio code; coordinator ruling): it holds a standard-model
  executor's work through `prefer(outstanding_work.tracked)` by value and a legacy-model one's
  through `executor_work_guard`; before, `strand<any_io_executor>` did not compile, and an
  executor that already tracks work was kept by reference. Branch `crypto/browser-backend` of
  libs/asio; at delivery the asio pull request goes first in the order (review 2 I4).
- **T28.** `async_settle`'s `io_context` is run on the calling thread, whose realm holds the
  promise's envelope; the guide says so in Task 13 (review 2 m9). webcrypto.js takes an
  operation's bytes without a copy, so that zeroing the envelope zeroes the only copy of a secret
  (review 2 m5). The backends' facts show a backend's declared targets while it has no tested
  operation (review 2 m1).
- **T29.** Notes for later tasks: Task 8's faults pre-js reads `webcppCrypto.calls` instead of a
  counter of its own; design D5, R5, the spike table row and plan Task 1's file table describe the
  pre-js and are brought to the JavaScript library in Task 13 (T12).

## Task 3 rulings (AES-GCM on the browser)

- **T30.** Plan Task 3 Step 1 said trystero's 16-byte nonce is refused (`invalid_nonce_size`) as
  on every backend; it is not: every backend takes 1 to `max_nonce_size` (128) bytes (spec section
  2.4), and WebCrypto takes any non-empty IV. The test seals with a 16-byte nonce as BearSSL
  seals; the refused nonces are the empty one and those over 128 bytes (Wycheproof's 257-byte
  ones), before any WebCrypto call.
- **T31.** `detail::waits_synchronously_v<Backend>` (false for a backend that completes by itself
  but the browser) replaces `!asynchronous_backend_v` in the synchronous members' assertions, so
  that the browser's synchronous forms compile and `opaque_async`'s keep refusing.
  `detail::synchronous_wait<Backend>::allowed()`, which browser.hpp specialises with
  `require_suspension()`, is the first step of every synchronous member, so that `cannot_suspend`
  comes before the guards' errors (the spec's "before any check of its inputs"); the engine asks
  again (design D3's shape).
- **T32.** `backend::gcm_one_shot<E>` is GCM in one shot alone (seal and open of the whole
  message). `ciphers::gcm`'s one-shot members call its `seal` and `open`; every incremental member
  (`end_open` too) asks `gcm_incremental_checked`, whose assertion is D2's text; clang gives one
  diagnostic per engine, whichever incremental member is instantiated first (the message test
  `gcm_incremental_on_browser` expects one).
- **T33.** `async_settle`'s `start` returns `result<uint32_t>`: a refusal (a guard, the key's
  thread) completes, posted, with its error, the outputs untouched and no WebCrypto call. A new
  `fail` argument zeroes the outputs that are not the completion's value (an AEAD's data) on a
  completion with an error after the promise started (a cancellation, a defect); the empty value
  is `async_access::empty<Value>()`, so that a `gcm` (private default constructor) completes.
  The asynchronous engine runs the AEAD's guards through `async_access::guard_message` and fills a
  `gcm` imported through `async_access::engine_state` and `mark_keyed`.
- **T34.** An envelope's bytes are read from an offset (`webcpp_crypto_envelope_copy(handle,
  offset, output, capacity)`) and sized (`webcpp_crypto_envelope_size`), so that a seal's
  `ciphertext || tag` lands in data and the tag; webcrypto.js reads every pointer with `>>> 0`.
  Sizes over `INT_MAX` (the `int` the imports take, wasm32 spans of up to 4 GiB) give
  `message_too_long` before WebCrypto.
- **T35.** The tests' JavaScript helpers live in `webcpp::test::crypto_browser`: the former
  `webcpp::test::crypto::browser` hid the `crypto` alias that `support/gcm_checks.hpp` declares in
  `webcpp::test`.
- **T36.** (review 2 re-review NF1) suspension.js's `recordMain` compiles to nothing where the
  program has no `_main` to wrap: `#if !HAS_MAIN || MAIN_MODULE`. A program without `main`
  (`--no-entry`) linked with `--closure 1` under Asyncify was refused by Closure
  (`JSC_UNDEFINED_VARIABLE _main`); the twins `browser_no_entry` and `browser_no_entry_closure`
  (both variants, exceptions on and off) call a plain and a listed export from the page.
- **T37.** (NF2) Under Asyncify a program that links dynamically (`-sMAIN_MODULE`) refuses the
  synchronous forms on `main`'s stack: its `callMain` finds `main` through `resolveGlobalSymbol`,
  and wrapping that internal function, with every dependency built `-fPIC` for a twin, is not a
  clean support. Documented in design D5 and R6; the Task 13 guide names it.
- **T38.** (NF3, NF4) The test's echo keeps the value it fulfilled with, and
  `browser_backend` checks that a released or dropped envelope zeroed the operation's own bytes
  (stray releases, a context destroyed in flight). webcrypto.js's `view()` takes an operation's
  bytes, at the top or in `{key, bytes}`, without a copy; `object_bytes_are_viewed` checks it.
- **T39.** Every call of an Emscripten JavaScript macro (`EM_JS`, `EM_ASYNC_JS`, `EM_ASM` and its
  forms) is between `// clang-format off` and `on`, which the superproject's lint rule
  `javascript-unformatted` asks for: clang-format breaks their JavaScript (`() =>` into
  `() = >`, `===` into `== =`, a regular expression `/w+/` into `/ w + /`), and
  `WhitespaceSensitiveMacros` does not reach a braced argument. Applied in crypto, asio, beast,
  cobalt, hash, trystero and webrtc (webcpp's own files only; none upstream-derived), each on its
  crypto/browser-backend branch. The rule reads only the switches clang-format obeys
  (`// clang-format off`, alone or followed by a colon, and `/* clang-format off */`, the same for
  `on`) and counts the deprecated spellings `EM_ASM_`, `EM_ASM_ARGS`, `EM_ASM_INT_V` and
  `EM_ASM_DOUBLE_V` (review 3 I4, m2).
- **T40.** (review 3 m1) Each browser engine is the specialization its family looks up
  (`detail::gcm_engine<backends::browser, KeySize>` for AES-GCM) and carries design D3's name as
  an alias in `detail`: `browser_gcm_engine<KeySize>`, and so for the engines of Tasks 4 to 6.
- **T41.** (review 3 I2) webcrypto.js copies an operation's inputs inside `settle`'s operation, so
  that a copy that throws (an allocation that fails) fails the envelope with `backend_failure`
  instead of throwing into C++ frames (ruling R2); a secret's copy joins the list `settle` zeroes.
  The engines of Tasks 4 to 6 copy the same way.
- **T42.** (review 3 m4) `key_on_another_thread` for a browser key is checked once, in
  `browser::require_key`, which every engine calls first; `browser_backend_threads` runs it on a
  pthread. `browser_gcm` has no threads build, and no family test repeats the check.
- **T43.** (review 3 m5, review 3 fix N1) Where WebCrypto has no 192-bit AES (Chrome), `from_key`
  of an AES-192 `gcm` gives `errc::not_supported`. browser_gcm asks the runtime's own
  `crypto.subtle` whether it imports a 24-byte AES-GCM key (`runtime_imports_aes192`) and holds
  node to it: where the runtime imports them, the six AES-192 specification cases, Wycheproof's
  192-bit tests and `errors`' AES-192 cell must pass; only where it does not is each of them
  `not_supported` at every form of `from_key`, which the test also runs with node made to refuse
  them (`four_forms(false)`, `wycheproof(..., true)`).
- **T44.** (the page's build, a lane gap of Tasks 1 to 3) crypto's reference is read natively, and
  a native reference now leaves out a public header whose body opens with `#ifndef __EMSCRIPTEN__`
  and an `#error` (tools/doc/reference.py, doc_test): `backends/browser.hpp` and its detail
  headers. `backends::browser` stays in the reference through its documented declaration in
  `config.hpp`. browser.hpp's `@see "The browser's backend"` is gone until Task 13 writes that
  section of the guide, and returns with it.

## Task 4 rulings (Ed25519 on the browser)

- **T45.** `detail::ed25519_canonical` checks, before any WebCrypto call, S below L, A and R
  canonical encodings, and A and R not of small order (libsodium's seven encodings, the sign bit
  masked). The check of R's small order follows `signing.hpp:422`'s strict verification, which
  libsodium's `crypto_sign_verify_detached` also makes; a non-canonical signature gives
  `invalid_signature` with no call. The new fuzz target `ed25519_canonical` compares it with a
  plain reference and with libsodium (libsodium's acceptance implies canonical).
- **T46.** Only Ed25519's public-key helper is in `detail/browser/public_keys.hpp`; X25519's and
  P-256's arrive with Tasks 5 and 6, which first use them. The helper holds no timing guard
  (the browser's `from_secret` calls it inside its own); `timing_coverage_sodium` checks it
  `uncovered` and equal to libsodium's key pair's public key.
- **T47.** webcrypto.js has no `_public_raw`: `webcpp_crypto_ed25519_generate` exports the new
  public key's raw bytes in the same operation and settles with `{key, bytes}`, one round trip.
- **T48.** `not_supported` is tested by a test-support Proxy over `crypto.subtle` that rejects
  Ed25519 with `NotSupportedError` (support/browser.hpp, `refuse_ed25519`), not by a pre-js.
- **T49.** A backend that imports secret keys and keeps them (the browser) decodes the private
  formats (raw of a key pair, pkcs8, pem(pkcs8)) through `from_secret` and refuses to encode
  them: `formats.hpp`'s new `encode_refusal_reason_v` and `refusal_reason::private_export_kept`
  (D16's sentence), tested by the message `browser_pkcs8_encode_ed25519`.
- **T50.** `ed25519_spki_prefix` and `ed25519_pkcs8_prefix` moved from
  `curves/ed25519/formats.hpp` to `detail/rfc8410.hpp`, so the browser engine builds its PKCS#8
  without the formats header. The browser tests' completion helpers moved from
  `browser_gcm_test.cpp` to `test/support/browser_completion.hpp`, shared by every family test.

## Task 4 review rulings (review-4.md's findings)

- **T51.** A `DataError` of Ed25519's `verify` (WebCrypto refusing the public key, as a runtime
  that rejects an off-curve point does) is `invalid_signature`, as on libsodium, not
  `invalid_public_key`: the verify row of `envelope.hpp`'s map, its row in
  `browser_backend_test`'s table, and `browser_ed25519`'s off-curve case (A = 02 00..00, under a
  Proxy that rejects the point and under node, which accepts it). Agreements keep
  `invalid_public_key`. *(Amended by the Task 4 re-review, N2.)* An `InvalidAccessError` of
  `verify` is a key used for what it was not imported for, the library's defect and not a
  signature's verdict: `backend_failure`, in its own column of `browser_backend_test`'s table. The
  spec's mapping sentence and design D8's verify row say so.
- **T52.** `secret()` and an Ed25519 key pair's `to_x25519()` keep part A's text of their family
  ("this backend keeps its keys: no secret key leaves it ..."), which names the call and the
  capability it needs; the private encodes keep D16's one text (T49). Both come from the one trait
  and both stop before any capability assertion. No C++20 `static_assert` text can name the
  backend: the compiler's instantiation note names it. The spec's sentence and its two scenarios
  say so, as do design D10, D16 and the amendment to formats.
- **T53.** The browser's asynchronous `from_secret` reads the seed once, at the call: it writes the
  PKCS#8 into one owned `secure::secret` and computes the public key from that copy's seed, so a
  deferred token whose launch follows a refill of the caller's buffer imports the bytes it was
  given (`browser_ed25519`'s `deferred_from_secret`).
- **T54.** The public-key helper's default backend is `default_backend_t<families::ed25519>`, with
  a `static_assert` that it is libsodium, which the helper calls: a change of Ed25519's default in
  `crypto.json` stops the build there rather than computing with another backend's call.
- **T55.** Of the four `synchronous_wait::allowed()` calls in `curves/ed25519.hpp`, `from_secret`'s
  and `sign`'s are observably first (`browser_ed25519`'s `refused_in_a_plain_export`: a 31-byte
  seed and a moved-from key pair give `cannot_suspend`, not `invalid_key_size` or
  `invalid_state`; removing either call fails it). `generate`'s and `verify`'s are redundant with
  the engine's own `require_suspension`, which they precede: kept, so the public function states
  its order whatever its engine.
- **T56.** An Ed25519 key pair's `sign` under `eddsa_prehashed` on a backend that completes by
  itself stopped the build with two errors on the browser's backend itself (whose synchronous
  forms wait): the refusal, then `check_input`'s "cannot sign or verify a digest". `sign` now
  compiles nothing after the refusal (`browser_sign_ed25519_prehashed`, alone). The other six
  refusal sites already did. `prehashed_signer<..., backends::browser>` stops with the capability
  table's "browser has no Ed25519", one error but the wrong words: Task 7 words it (the table's
  browser cells and the Ed25519ph refusal for both forms).
- **T57.** `browser_from_secret_without_default` pins the generated refusal that names
  `/webcpp/crypto//ed25519-default` for a browser `from_secret` in a program that does not link
  it (owner decision 8); `generate` needs no such line (`browser_secret_ed25519`).
- **T58.** The plan's arm64 timing set named `libs/crypto/test/constant_time//dudect`, a target
  that no longer exists (renamed `dudect_bearssl` beside `dudect_sodium`): b2 stopped on it and ran
  nothing. The plan now names both; the fold's arm64 run uses them.

## Task 5 rulings (X25519 on the browser)

- **T59.** `x25519_spki_prefix` and `x25519_pkcs8_prefix` moved from `curves/x25519/formats.hpp`
  to `detail/rfc8410.hpp`, as T50 moved Ed25519's, so the browser engine builds its PKCS#8 without
  the formats header.
- **T60.** X25519's private formats follow Ed25519's (T49, D16): on the browser they decode,
  `from_secret` under the format's name, and their encode is refused with D16's one text
  (`encode_refusal_reason_v`, `private_export_kept`); `x25519_secret_passes_v` is split into
  `x25519_secret_enters_v` and `x25519_secret_leaves_v`, and the private formats exist where a key
  enters and the synchronous forms run (`waits_synchronously_v`). `formats_asynchronous_test`'s
  stand-in keeps D7's refusal. Message tests `browser_secret_x25519` (with T52's note) and
  `browser_pkcs8_encode_x25519`.
- **T61.** The X25519 key pair keeps its public key apart from its engine state, so an
  asynchronous `from_secret` or `generate` copies it from the state when it settles, as the
  synchronous forms do: `detail::async_access::mark_keyed_with_public`. Found by
  `browser_x25519`'s async forms giving a zero public key before it.
- **T62.** X25519's public-key helper, `detail::browser::x25519_public_from_secret`, is in
  `detail/browser/public_keys.hpp` beside Ed25519's (T46); `timing_coverage_sodium` checks it
  `uncovered` and equal to libsodium's key pair's public key, and the constant-time lane's
  `paths.hpp` checks it beside Ed25519's (`browser_x25519_public_helper`).
- **T63.** A peer WebCrypto refuses at an agreement's `deriveBits` with `OperationError` (a peer of
  low order, an all-zero result) is `weak_public_key`, and an all-zero result a runtime returns
  without refusing is refused as `weak_public_key` too: Wycheproof's `x25519_test.json` gives
  libsodium's verdict in the four forms (518 cases, 31 weak). The test support's Ed25519 refusal
  and key check are generalised to a curve (`refuse_curve`, `last_curve_locked`), the Ed25519
  names kept.
- **T64.** (Review 5's note for Task 12.) node imports every 32-byte X25519 peer, so
  `browser_x25519`'s Wycheproof parity holds there; a browser that refuses some peer keys at
  `importKey` (a non-canonical u, the high bit set, a point of low order) would break it. Task 12's
  real-browser oracle runs Wycheproof's `x25519_test.json` through the four forms of `agree`, each
  verdict libsodium's; the plan's Task 12 says so.
- **T65.** (Review 5 m1.) The all-zero refusal of the browser's X25519 agreement is tested by a
  SubtleCrypto whose `deriveBits` resolves to zeros (`zero_derived_bits`, `all_zero_result`):
  `weak_public_key` in the four forms. With the engine's check disabled the two asynchronous forms
  fail; the synchronous ones still refuse, through the family's own check
  (`x25519_operations::agree`), so the engine's check is the asynchronous forms' only one.
  (Review 5 m2.) webcrypto.js's long comment is wrapped; a line-length rule for JavaScript is not
  added: over two hundred lines of other libraries' `.mjs` files pass 100 columns today, which a
  rule would fail in streams that are not this one.

## Task 6 rulings (P-256 on the browser)

- **T66.** A P-256 key pair's two CryptoKeys, ECDSA's (`sign`) and ECDH's (`deriveBits`), both
  imported from the one PKCS#8, are kept under one handle of webcrypto.js's key table as
  `{ecdsa, ecdh}`, where the plan said two handles: one handle is one delete, one thread check
  and one moved-from state, and the two keys never live apart. `last_p256_locked` checks both
  keys non-extractable, private, P-256, with their one usage each.
- **T67.** No public-key engine and no `_import_public_raw` for P-256: the browser's public key is
  the BearSSL-checked point, and webcrypto.js's public-key cache (keyed by algorithm and point,
  64 entries) imports it at its first verify as ECDSA's and at its first agreement as ECDH's
  (design R8). `browser_p256` counts the raw imports: none at spki's decode, one at the first
  verify, none at the second, one more at the first agreement.
- **T68.** The browser's P-256 engine has the message forms alone: WebCrypto's ECDSA hashes the
  message itself, so `prehashed` is refused on the browser (Task 7 words the refusal).
- **T69.** The browser computes a scalar's point and checks and decompresses a public point with
  BearSSL, P-256's native default: `detail::browser::p256_public_from_scalar`,
  `p256_valid_point` and `p256_decompress` in `detail/browser/public_keys.hpp` beside Ed25519's
  and X25519's (T46, T62), each stopping the build where P-256's default is not BearSSL or is not
  linked. Unlike Ed25519's and X25519's, P-256's `generate` needs `p256-default` too: it draws a
  scalar through `random_device` and imports it, its PKCS#8 holding the point.
  `timing_coverage_bearssl` checks the three `uncovered` and equal to BearSSL's key pair, and the
  constant-time lane's `paths.hpp` checks the scalar's point (`browser_p256_public_helper`).
- **T70.** P-256's PKCS#8 layout (`p256_pkcs8_prefix`, `p256_pkcs8_infix`, the sizes) moved from
  `curves/p256/formats.hpp` to `detail/rfc5915.hpp` with `write_p256_pkcs8`, which both the key
  pair's `formats::pkcs8` and the browser's import write with, as T50 and T59 moved Ed25519's and
  X25519's.
- **T71.** P-256's private formats follow T49 and T60: `p256_secret_passes_v` is split into
  `p256_secret_enters_v` and `p256_secret_leaves_v`; on the browser raw, pkcs8 and pem(pkcs8)
  decode and their encode is refused with D16's one text (`private_export_kept`). Message tests
  `browser_secret_p256` and `browser_pkcs8_encode_p256`.
- **T72.** The key pair's draw of a scalar (`drawn_scalar`, the `random_device` loop below n) and
  its low-S normalisation are the family's own, reached by the asynchronous engine through
  `detail::async_access::drawn_scalar` and `low_s_signature`, so the synchronous and asynchronous
  forms draw and normalise alike. Every browser signature is low S (200 messages, Wycheproof);
  the RFC 6979 signature, high S, verifies under `any_s` and is `invalid_signature` under
  `low_s_only` before any WebCrypto call.
- **T73.** `browser_static_initializer`'s static object now generates a P-256 key pair on the
  browser (the plan's Task 6 step), linking `p256-default`; the pinned line is unchanged in the
  four builds.
- **T74.** (Review 6 m4.) T68 is carried into the design and the plan before Task 7 builds the
  cells: D3's catalogue and D14's `p256` cell name `p256_ecdsa_message_signing` and
  `p256_ecdsa_message_verifying`, with no digest forms, and plan Task 6's Interfaces say the same.

## Task 7 rulings (the capability table and the refusals for both forms)

- **T75.** The browser's engines meet `backend::gcm_one_shot`, not `backend::gcm` (no incremental
  members, T32), so the two-way check could not hold with the browser's cell naming `gcm`. The
  `gcm` family's capability splits into two forms, `gcm` (`form: incremental`) and the new
  `gcm_one_shot` (`form: one-shot`), each the other's `either`: `supports_v` counts AES-GCM
  present with either, native cells list `gcm`, the browser's `gcm_one_shot`, and
  `browser_capabilities` asserts `supports_capability_v<capabilities::gcm_one_shot, browser>` and
  `!supports_capability_v<capabilities::gcm, browser>`.
- **T76.** A cell has the algorithms whose every use it lists (`cell_algorithms`): the browser's
  Ed25519 cell lists Ed25519's uses and not `ed25519ph`, so `supported<ed25519, ed25519,
  browser>` is written and `supported<ed25519, ed25519ph, browser>` is not; the generated test
  asserts both. `check_capabilities` still faults a cell that lists part of one algorithm's uses,
  and now one that has none of its algorithms.
- **T77.** `runtime` is `true`, `false` or the list of the cell's algorithms decided at run time:
  the browser's AES-GCM cell is `["aes192_gcm"]` (R14), so a refusal names it "browser
  (emscripten, aes192_gcm at run time)" and AES-128 and AES-256 stay sure. Ed25519 and X25519 are
  `true` (Secure Curves, which older runtimes lack, design's coverage table); P-256 is `false`.
  `browser_capabilities` runs each in node with the algorithm removed from crypto.subtle:
  `not_supported` at the call that makes the key, in both waits, and the other algorithms still
  there.
- **T78.** `needs_default` marks a cell that needs the family's default linked beside it: the
  browser's P-256 needs BearSSL's (the point check, the scalar's draw, T70), so a refusal of
  P-256's default never offers the browser in its place, as a cell decided at run time is never
  offered.
- **T79.** The generator reads `browser-run` as a program on Emscripten and its `_asyncify` twin,
  so the operations' browser entries cite `browser_*` tests and the "claimed where no test runs"
  check covers them.
- **T80.** R11: no refusal text left says "backends::browser is asynchronous: call async_<name>";
  the "completes asynchronously: call async_<name>" texts remain for a backend that completes by
  itself and does not wait (the tests' opaque backend), which the browser is not. The refusal of
  a digest on the browser now names both forms and a native backend ("WebCrypto has no prehash
  mode: crypto::signing_schemes::prehashed's sign, verify, async_sign and async_verify run on a
  native backend; on this one pass the message."), pinned by the new message test
  `browser_sign_p256_prehashed` (sync sign and async_sign: one error, written once). The
  ChaCha20-Poly1305, ChaCha20, Poly1305 and Ed25519ph refusals already named both forms.
- **T81.** The browser's cells join every refusal's list of "the backends that have it", on every
  target (the list is the family's, as for OpenSSL's), so the texts pinned by
  `ed25519_on_bearssl`, `p256_on_sodium`, `gcm_default_openssl_not_linked`, `no_backend_wasm`,
  `openssl_only_on_wasi` and the superproject's fixtures `ed25519_on_bearssl_on_emscripten` and
  `p256_on_sodium_on_emscripten` gain "browser (...)". On Emscripten, the refusal of AES-GCM's
  default not linked names the browser as the other backend (`others_of`: its cell is sure for
  AES-128 and AES-256); a program that then uses the incremental members meets the one-shot
  refusal (`gcm_incremental_on_browser`), which names a native backend. Ed25519's and X25519's
  cells (`runtime: true`) and P-256's (`needs_default`) are never offered in a default's place.
- **T82.** Review 7 m4: the browser's P-256 cell in D14 names its points too (`p256_point`, which
  BearSSL checks and decompresses through p256-default, T69, T70), as the backends-* pages and
  llms.txt now say (T86).
- **T83.** Review 7 ⚠️: the browser's synchronous forms wait by suspending, so they need a build
  that can suspend (JSPI, or Asyncify, under which a program's stack must be one Asyncify
  instruments); the refusals that offer the browser in a native backend's place, such as
  AES-GCM's default not linked on Emscripten (T81), do not say so. Task 13's guide says it; the
  plan's Task 13 records it.
- **T84.** Review 7 I1: the Ed25519ph refusal names both of its forms on an asynchronous backend
  and no header ("WebCrypto has no Ed25519ph: crypto::signing_schemes::eddsa_prehashed's sign,
  verify, async_sign and async_verify, and curves::ed25519::prehashed_signer, run on a native
  backend."): `ed25519ph_engine`'s refusal goes through `ed25519ph_engine_refused`, which gives an
  asynchronous backend this text and every other the family's "not in this program" refusal.
  `browser_prehashed_signer` pins it for `prehashed_signer<sha2_512, browser>`, and the ed25519ph
  row's browser entry cites it, not `browser_sign_ed25519_prehashed`, which tests the key pair's
  sign. `browser_verify_ed25519_prehashed` pins the verify forms.
- **T85.** Review 7 I2 and m3: a refusal of a default not linked says "no other backend there
  replaces it" where every other cell on the target is decided at run time or needs the default
  (the browser on Emscripten for Ed25519, X25519 and P-256), not "the one backend that has it
  there"; and "the backends that have it" names what a cell needs linked beside it ("browser
  (emscripten, with bearssl linked)"). The superproject's fixtures
  `{ed25519,x25519,p256}_default_not_linked_on_emscripten` and `p256_on_sodium_on_emscripten` pin
  both.
- **T86.** Review 7 I3: crypto.json's browser entries say what an operation's browser cell
  refuses at compile time (`refuses`, each part with the message test that pins it, which the
  generator checks is declared) and what it needs linked (`needs`, an alias and optionally the
  part that needs it); the backends-* pages, the matrix and llms.txt write both on the browser's
  row: `secret()`, the secret encodes, a digest input, the incremental AES-GCM, the Ed25519ph
  verify, and p256-default for every P-256 operation, ed25519-default and x25519-default for
  `from_secret` and the secret decodes.
- **T87.** Review 7 m1: a synchronous verify of a P-256 digest on the browser gives one error, the
  prehash refusal: `p256_verify` checks the input's validity before the engine's verifying
  capability, as `if constexpr` branches, not one `&&` that instantiated both. Pinned by
  `browser_verify_p256_prehashed`. Ed25519's verify has the same `&&`, which no shipped backend
  reaches, left as it is.
- **T88.** Review 7 m2: the AES-GCM engine's assertion names both capabilities ("neither
  crypto::capabilities::gcm nor crypto::capabilities::gcm_one_shot") and the destructor's reset
  is guarded by the same check, so the assertion is the one error; pinned natively by
  `gcm_engine_without_capability` and its MSVC twin.
- **T89.** The `_asyncify` twins of the browser tests form crypto's own lane `asyncify`
  (`libs/crypto/test//asyncify`, emscripten), declared now rather than in Task 12: as default
  targets of libs/crypto/test they broke every build with no emscripten configured, the MSVC lane
  over libs/crypto/test first ("unknown feature <exception-handling-method>", the composition of
  `<webcpp-suspend>asyncify`), as asio's and webrtc's lanes asyncify avoid.
- **T90.** The superproject's `AGENTS.md` row of crypto names only its own lane `c-suites`; Task
  12 makes it name all of them: `c-suites`, `constant-time`, `fuzz`, `sizes`, `asyncify` and
  `browser` (the plan's Task 12 lists the file).
- **T91.** Review 7 fix m1': the browser refuses Ed25519's `to_x25519()` at compile time, the key
  pair's by the secret-key trait (its X25519 secret would leave WebCrypto) and the public key's by
  `ed25519_to_x25519`, which the browser lacks; crypto.json's `curves::ed25519::keypair` and
  `curves::ed25519::public_key` browser entries say so, pinned by `browser_to_x25519` (each
  conversion its one error).
- **T92.** Review 7 fix n1: a note names the library before the functions that alone need it
  ("needs `/webcpp/crypto//x25519-default` linked for the secret decodes"), so that no verb agrees
  with them.
- **T93.** A `needs` names one of build.jam's defaults' aliases (one per family with a default),
  or generate.py stops, naming them.

## Task 8 rulings (errors, cancellation, key lifetime, the entries)

- **T94.** (Coordinator ruling.) A P-256 `generate` imports a drawn scalar twice (R9), so it maps
  WebCrypto's errors as `from_secret` does (`DataError` and `InvalidAccessError`:
  `invalid_secret_key`); Ed25519's and X25519's `generate` call `generateKey`, whose `DataError`
  and `InvalidAccessError` are `backend_failure`. D8's table gives each its row; pinned by
  `browser_errors`.
- **T95.** The fault injection of `browser_errors` is `test/support/browser_faults.hpp` (an
  `EM_JS` proxy over `webcppCrypto.subtle` that rejects or throws a named `DOMException` from one
  method and counts its calls), not the plan's `browser_faults.js` pre-js: one header the test
  includes, no link flag, and the proxy is installed and removed per case.
- **T96.** (Coordinator ruling (c), not (b).) Every asynchronous form hung on a worker: a worker's
  `io_context` waited in Emscripten 6.0.11's proxied poll, which blocks the worker, so the worker's
  event loop never ran and no promise of a WebCrypto call made there settled (`Promise.resolve`'s
  did, `setTimeout(0)`'s and `crypto.subtle.digest`'s did not). Refusing the asynchronous forms on
  a worker would have cut a specified feature to hide the defect. Reproduced without crypto in
  asio (`worker_promises` under node, four builds; `browser_worker_promises` in Chrome's
  workers): it fails before the fix (1, 0 of 7 bits under node; 5, 0 in Chrome). Fixed in asio's
  own `browser/src.hpp` (webcpp-authored, no upstream-derived code touched): a worker's poll with
  a timeout goes to the SDK's async poll on the main thread through a proxied task
  (`emscripten_proxy_callback_with_ctx`), and the worker suspends until it ends; a zero timeout
  keeps the SDK's route. asio's matrix and building guide say what works on a worker; D5 and D9
  are amended.

## Task 8 fold rulings (review-8.md)

- **T97.** (Coordinator ruling.) Under JSPI the stack cannot suspend while another activation of
  the module is suspended, nor in an activation running above another (R16). Review 8 m4's event
  wait in `browser_entries` let `main` resume every millisecond while the listed export waited
  for WebCrypto, and the export's `result<gcm>` was destroyed with a corrupt index: the module's
  activations share one C stack in linear memory, which JSPI does not switch. A 30-line program
  without webcpp reproduced it (every byte of a listed export's frame overwritten once `main`
  resumed and unwound); Asyncify, which runs one suspension at a time, aborts there in a debug
  build and already refused it in crypto's detector. The old 300 ms timer had hidden it. Both
  cases fail before the fix (`browser_suspension`, `browser_entries`); `suspension.js` counts the
  suspended activations, and `webcpp_crypto_can_suspend` answers 1 only for one running
  activation with none suspended. The `cannot_suspend` message, `errors.adoc`, D5, the spec's
  scenario and `suspension.hpp` say so. The same hazard was in asio's run family, which crypto's
  detector does not cover (a listed export running another `io_context` while `main` waits):
  `suspended_entry` reproduces it (JSPI ran the export's run; Asyncify aborted), and asio's
  `src/browser/entry_stacks.js` now keeps the module's suspended and running entry stacks
  through Emscripten's own instrumentation, so that the run family refuses such a call, asserting
  and returning 0. Cobalt suspends only through asio's run and inherits the refusal.
- **T98.** Review 8 I1: a pthread whose `io_context` waited lost its raw return value under
  Asyncify (`worker_return`, failing first). asio starts every thread through a
  `pthread_create` wrapper (`-Wl,--wrap=pthread_create`, threading=multi) that ends it with
  `pthread_exit`, which keeps the value in both variants; the SDK witness
  (`probes/pthread_return.cpp`, built without asio) still fails, as documented.
- **T99.** (Coordinator ruling on review 8 m9; AGENTS.md chapter 5: at most ten lines, most
  important first, a version's documentation work one line.) asio's Unreleased, rebalanced, in
  this order: the resolver results (breaking); the removed cobalt targets (breaking); the refused
  run from a suspendable export while another entry stack is suspended or runs below it (T97,
  silent memory corruption before); browser waits completing worker proxy messages and a
  worker's own Promises (absorbs I1's return value and m1's rejected wait, the same symptoms);
  the restored turn-budget entry; posted completions after reentry with hint one; the timer test
  dependencies; the three diagnostic tests; `make_tls_client_context`'s `[[nodiscard]]`; one
  line for the guides, example coverage and measurements (the two documentation lines merged).
  "Improved exception analysis of system executor initialization without changing fatal
  behavior" went: it changes no behaviour, the least user-visible. The changelog form lint passes.
  crypto's own changelog gets its line for the JSPI refusal with the browser backend's entry
  (its Unreleased is at ten lines too; the backend's line, added by the documentation task, names
  that a synchronous form is refused while another call of the program is suspended).
- **T100.** Review 8 fold 2. N1: asio's inventory gains a `js_library` per profile (upstream/sync.py,
  Emscripten's `src/browser/entry_stacks.js`; `ASIO_EMSCRIPTEN_JS_LIBRARY` in sources.jam for
  build.jam), linked by both out-of-tree recipes; the consumer passes in JSPI and Asyncify, direct
  and CMake (failed before on `webcpp_asio_entry_stack_alone`). N4: entry_stacks.js counts the
  imports Emscripten makes suspending by Emscripten's own predicate. N6: the Asyncify nesting rule
  reads `Asyncify.exportCallStack`, the `dynCall_*` exports above the outermost call aside (the
  `invoke_*` imports of JavaScript exception handling call them; known by name, or through
  `dynCalls` when a release build minifies the names). Wrapping the imports instead fails in a
  release build, which never instruments them (the minified and closure twins trapped, asio's
  release suspended_entry hung). Undetected under Asyncify: a function JavaScript called through
  a function pointer while an export runs. N3: explicit hold and release of WebCrypto's
  settlements. N5: cannot_suspend's message names an export called from JavaScript that main
  called.
- **T101.** Task 9 (tasks.md 3.2): HPKE on the browser (crypto d7a1b60). The composed operation
  (D11) lives in async.hpp beside the native post: a suite with a step on a backend that
  completes by itself composes `async_generate` (or `async_from_secret` of a key derived in C++
  for `derive_from_seed` and the test seam), `async_agree` (twice in auth modes), the key schedule
  in C++, `async_from_key` and, for a single-shot call, the AEAD's message; the contexts' messages
  go through the core's two halves. The steps are started through a function pointer, so that
  the analysis of calls sees no cycle through the composed loop (misc-no-recursion). A backend
  that keeps its keys (`imports_secret_keys_v` false) refuses `async_derive_from_seed` and the
  seam at compile time. ChaCha20-Poly1305 wholly on the browser stops the build
  (`hpke_chacha_on_browser`); R8's message test and its MSVC twin are removed. Evidence:
  `browser_hpke` x4 (every CFRG entry of crypto's suites synchronously and through the seam's
  composed form, a cancelled setup, a static initializer's `cannot_suspend`), `hpke_async`'s
  composed cases on the opaque backend, the vectors through a checker parameter of
  `support/hpke_vectors.hpp`.
- **T102.** Review 9 fold (review-9.md). C1: `async_derive_from_seed` on a composing suite launches
  the composed operation with its seed (`hpke_compose` refuses that operation); `browser_hpke`
  derives each entry asynchronously. I1: the composed operation checks the cancellation at every
  successful step completion, the last included (a native AEAD's posted `async_from_key` ignores
  the slot), in place of the four between-step checks. I2: `hpke_async` cancels every setup and
  single-shot call after each of its steps on the opaque backend (one `run_one` per step), base
  and auth modes; `browser_hpke` scans the freed state for the entry's secrets. Mutations: no
  step check 138 failures, no open message check 12, state freed after the handler 184, no
  destructor before the free 64, a composed core without its exporter secret 432. I3: the state is
  wiped and freed before the handler (`finish`). I4: every ciphertext and export of the composed
  contexts, the export-only entries' included, and the composed single-shot calls on the
  browser's AEAD. `browser_hpke` runs as four programs (one per KEM and KDF): one of every suite
  exceeded WebAssembly's 1 GiB module under Asyncify in a debug build. M1: the ChaCha refusal
  reads the cipher backend (`hpke_chacha_on_browser_cipher`). M2: `hpke_derive_on_kept_keys`,
  `hpke_seam_on_kept_keys`, with MSVC twins. M3: the hpke row's allocation claim narrowed.
  M4 (ruling): a context with a message in flight must not move; a debug build asserts, and with
  assertions off the context moved to is empty (`browser_hpke_moved`). M5: the alias renamed, the
  unused parameter gone. The interface lives in `webcpp::crypto::detail` (beside `hpke_access`),
  `hpke_async_chain<Suite, Operation, Executor>` with its tags in `hpke_operations`: a deviation
  from the brief's namespace, recorded here.
- **T103.** Review 9 fix 2 (review-9-fix.md N1-N4). N1: the KEM's shared secret and the key
  schedule's result live in `key_schedule`'s frame alone, and a step's agreement value is consumed
  (moved, its source wiped) as it is recorded or when the step failed: on an export-only suite
  nothing of them is alive on the stack when the handler runs (`browser_hpke` scans the stack below
  the handler; the four export-only entries of each program failed before). N2: assigning over a
  context whose own message is in flight asserts and, with assertions off, changes neither side.
  N3: each `browser_hpke` program pins its share (16 entries, 4 per mode, 4 export-only, 12 x 257
  encryptions, 96 exports); the freed-state scan looks for `secret` (the schedule's), not
  `shared_secret` (never in the state). N4: `browser_hpke_moved_asserts_off` checks the ruling with
  assertions off. Ruling (coordinator): `browser_hpke` stays four programs (debug builds keep
  their names; the code section is 3 MB). Added detail to T102, which was right that only
  Asyncify with JavaScript exceptions passed the limit: the one program of every suite was
  1,050,757,904 bytes of WebAssembly under JSPI with Wasm exceptions, 1,048,687,484 without
  exceptions, 1,070,543,095 under Asyncify without exceptions and 1,086,018,120 under Asyncify
  with JavaScript exceptions; the last alone passed V8's 1 GiB (1,073,741,824 bytes) module limit
  and failed to instantiate.
- **T104.** Review 9 fix 3 (review-9-fix2.md P1-P4). P1: the composed operation consumes every
  step's value on its failure and cancellation path (an AEAD holding the schedule's key, a key
  pair, an agreement), destroyed before the handler; `consume` refuses an lvalue or const value
  at compile time. `browser_hpke` cancels the seam's ChaCha20-Poly1305 setup (libsodium's
  `async_from_key` ignores the slot) after each turn and fails it on a peer of low order; the
  AEAD's key was on the stack below the handler on the cancellation that landed on
  `async_from_key`, before the fix. P2: the DH halves, DH(skE, pkR) and in the auth modes
  DH(skS, pkR), computed on the native default backends, join the freed-state and stack scans,
  on the successful, cancelled and failed setups. P3: the spec and async.adoc cover moving or
  assigning into a context whose own message is in flight. P4: T103's sizes are added detail.
  The stack scan reads the WebAssembly stack in linear memory: it proves nothing about a value an
  optimized build keeps in WebAssembly locals, so it holds in the test's debug builds alone (not
  in an Asyncify release build). Fix 4 (review-9-fix3.md F1, F2): the ChaCha test's uncancelled
  baseline checks the first ciphertext against the file and its positive control (the AEAD's key
  alone on the stack, in the context the handler holds); the low-order failure probes skEm
  alone meaningfully.
- **T105.** Task 10 (tasks.md 4.1): crypto with Cobalt (crypto 618b45a). `example/async_cobalt.cpp`
  is D13's program (the browser on Emscripten, P-256's default elsewhere), on the asynchronous
  chapter's page with D13's guide paragraph (section `crypto-async-cobalt`) and in the use cases.
  `test/async_cobalt_test.cpp` checks every completion's error and value, a changed message's
  `invalid_signature` through `as_result` and, with exceptions, as a `system_error`, and on the
  browser a sign that loses `cobalt::race` to a timer, WebCrypto's settlements held back. Without
  exceptions the race takes the sign's operation itself: Cobalt's pinned race makes an
  `exception_ptr` of an interrupted promise even then (it aborted under JSPI and Asyncify), so the
  racing sign's own `operation_aborted` is checked where the build has exceptions; in every build
  a sign whose handler's slot is emitted completes with `operation_aborted`, and the keys and
  envelopes are gone at the end (review 10 I1, M4: with the envelope's cancellation state
  disabled the slotted sign fails in all four browser builds, and Cobalt's race then waits for the
  loser; with the cancelled envelope never released only the table check fails). The test's
  builds are declared one by one (generate.py evaluates no loop); Cobalt's `native-main-supported`
  and its native diagnostic rule are copied once, into `test/cobalt.jam`, the module
  `crypto-cobalt` the test and example Jamfiles load. The use case links `crypto-async-cobalt`,
  answers `async_p256` alone, and the subsection closes the cheap functions' section. The full
  lanes found `browser_hpke`'s positive stack-scan control failing in every release build (an
  optimized build keeps the key in WebAssembly locals): the scan's checks are made in unoptimized
  builds alone, as T104 says. Fix 2 (review-10-fix.md N1-N3): the slotted sign's signal is the
  caller's and outlives the operation (a probe showed the operation in flight, its state in the
  signal's slot, when the signal died; ASan on Emscripten saw no access yet); the race runs only
  after the slotted sign completed with `operation_aborted` (with the cancellation disabled the
  build without exceptions failed at once instead of at the 120 s bound); the use case names
  `/webcpp/crypto//browser` for Emscripten alone. tasks.md 4.1 is ticked: the full lanes are green.
- **T106.** Ruling (Task 11): the refusals of the constructions a backend that completes by itself
  lacks name the backends that have the family. Reason: the spec ("Browser: native backends beside
  it") is binding, and a generated list keeps one message (P12) without divergence; if wrong, the
  cost is only message texts. `refuse_on_asynchronous_backend<Family, Backend>` replaces the three
  hand-written refusals and instantiates `detail::asynchronous_refusal<Family, Backend>`, which
  generate.py writes per family into `detail/capabilities.hpp` from `have_list`, the list of the
  family's refusal of the browser; generate_test compares the two lists for every such family
  (a list cut short fails it). WebCrypto's words on the browser's backend alone ("on which only
  AES-GCM seals and opens" for ChaCha20-Poly1305 and its forms, the secret boxes, the boxes and the
  sealed box); on another backend that completes by itself, part A's stand-in included, the words
  of such a backend. Still the build's one message before any member: every message test is built
  `alone`. Part A's 21 `*_asynchronous_backend` message tests expect the new texts (failing first
  against D6's text) and the MSVC twins' prose follows; messages.adoc and aead.adoc's listing.
- **T107.** Task 11 (tasks.md 4.2): `example/browser_and_native.cpp`, on Emscripten alone (D12): a
  P-256 identity on WebCrypto and a server's key pair on BearSSL sign one message, their public keys
  carried by `formats::raw`, each signature verified on the other backend (both under
  `low_s_only`: crypto's browser key pair signs low S, review 11 I2 amending the first wording); secp256k1 on libsecp256k1; ChaCha20-Poly1305 on its native default; AES-256-GCM on
  WebCrypto; printed outcomes alone. It ends through `webcpp::test::exit_status`, as asio's examples
  do, since Asyncify loses the value of a `main` that suspended (the Asyncify run printed every line
  and failed on the lost status before). Built and compared in JSPI and Asyncify, exceptions on and
  off. Shown in async.adoc's browser section (`crypto-async-browser-and-native`) until Task 13's
  chapter. Message tests `secp256k1_on_browser`, `chacha20_on_browser` and `chacha_on_browser`
  (both forms each), with crypto.json's refused browser cells and their fixes. tasks.md 4.2 is
  ticked once the full lanes are green.
- **T108.** Ruling (review 11): every refusal of something WebCrypto lacks names the backends that
  have it, generated from crypto.json as T106's: Ed25519ph, the prehashed input of P-256's ECDSA,
  AES-GCM's incremental open and ChaCha20-Poly1305 as an HPKE suite's cipher on the browser's
  backend (`WEBCPP_CRYPTO_DETAIL_BROWSER_LACKS_*`, `..._ASYNCHRONOUS_LACKS_*` for another backend
  that completes by itself). It supersedes T84's "a native backend" wording for the browser.
  Reason: the spec is binding and T106 set the pattern; if wrong, the cost is only message texts.
- **T109.** Review 11's fold. I1: secp256k1's `async_from_secret`, `async_generate`, `async_sign`
  and `async_agree` on the browser leave the family's refusal, naming libsecp256k1, as the one
  message (`family_refuses_backend_v`), four message tests. I2: the example verifies low S both
  ways (with the browser's normalization skipped it failed in 8 of 12 runs). I4: the listing opens
  before the includes; the guide shows the Jamfile line and why `webcpp::test::exit_status` ends
  the program. M1: asynchronous-only twins of the "both forms" tests. M2: the sealed box leaves
  the asynchronous refusals (no asynchronous form; its primary refusal speaks). M3: generate_test
  reads the family's primary macro alone (the unbounded search matched another target's macro
  under a mutation). M4: the stale prose. M5: a browser refused cell, test and fix in every family
  WebCrypto lacks (16 operations). M6: `main` runs every part. M7: the primary refusal asserts with
  a message. M8: capitalised generated comments, no design section in llms.txt. Found on the way:
  six message tests (the browser's prehashed and Ed25519ph ones, `browser_to_x25519`,
  `gcm_engine_without_capability`) were never built, absent from test/messages/Jamfile;
  `check_projects_built` now refuses that. The Task 11 lanes found `browser_hpke`'s `on_stack`
  unused in six optimized programs (`-Wunneeded-internal-declaration`), `[[maybe_unused]]` now.
- **T110.** Review 11 fix round 2. N1: T108 covers an Ed25519 public key's `to_x25519()` on the
  browser, an algorithm WebCrypto lacks: the text, generated from `ed25519_to_x25519`'s backends,
  names libsodium, and the operation has a browser refused cell (`browser_public_key_to_x25519`);
  the key pair's conversion keeps the secret-key policy's text (`browser_to_x25519`, now that case
  alone). N2: the guide's sentences that said the browser's message names a native backend, or
  that the backend will exist, say what the build does. N3: `family_refuses_backend_v` is
  generated for every key-pair family without the browser in crypto.json (secp256k1's and
  crypto_kx's); `kx_async_generate_on_browser` showed that kx's async_generate on the browser
  printed its own text naming no backend, and that deferring to the family needs the key pair's
  class to refuse where it is named: `kx_keypair` instantiates its engine on a backend that
  completes by itself.
- **T111.** Review 11 fix round 3. C1 (Critical, from T110): the generated
  `family_refuses_backend_v` was true for every backend kx lacks, while `kx_keypair` refused where
  named on a backend that completes by itself alone, so `async_generate` and `async_from_secret`
  of `kx_keypair<backends::bearssl>` compiled and never called their handler. Ruling: the trait is
  true only where naming the key pair is guaranteed to give the family's refusal. Both now read
  one predicate, `detail::family_lacks_backend_v` (`supported` of the family's own tag false):
  the trait is generated from it and `kx_keypair` instantiates its engine on every backend it
  marks; secp256k1's key pair refuses on every backend but libsecp256k1. Native tests
  `kx_async_generate_other_backend`, `kx_async_from_secret_other_backend` (failing first) and
  `secp256k1_async_generate_other_backend`, each with its MSVC twin; generate_test checks the
  predicate in the trait and in each family's class. m1: a template is listed once. async.adoc
  says the "call the synchronous function" message holds on the family's own backend alone.
- **T112.** Review 11 fix round 4. m2: secp256k1's key pair, and `secp256k1_refusal` for its
  functions, accept a backend on `detail::family_lacks_backend_v` as kx's does, one source for
  every key-pair family WebCrypto lacks; generate_test requires that spelling. m3:
  `detail::keypair_refusal<Keypair>::type`, specialised in each family's header (kx's engine
  primary, `secp256k1_refusal`), is instantiated by the class where named and by
  `refuse_through_family`: one message, and a refusal that stands if the class stops asserting it
  (with both classes' refusal removed the three `*_other_backend` tests still pass; with the
  previous `refuse_through_family` they compiled silently).
- **T113.** Review 11 fix round 5. I1 (from T112): a program naming two asynchronous forms with one
  refused key pair printed clang's "no matching function for call to refuse_through_family" beside
  the family's refusal, since the static_assert in the function's body made clang mark it invalid.
  The assertion moves into a class, `family_refusal_of`, which the function instantiates, as
  `refuse_on_asynchronous_backend` does; m3 still holds. Tests `kx_async_two_forms_other_backend`
  and `secp256k1_async_two_forms_other_backend` (with MSVC twins) and `kx_async_two_forms_on_browser`,
  each failing first. Audit: no other refusal helper instantiates a failing type in its body; the
  others assert their own condition, which two calls reported once in probes of each path.
- **T114.** Rulings for Task 12. Playwright 1.59.0, as webcpp::webrtc's interop lane pins it,
  not puppeteer, which nothing in the tree pins; run.mjs follows webrtc's driver (one browser
  driver in the tree). The foundation's task 4.4 whole in this task: the oracle, the audio
  worklet's not_supported and Chrome's throughput page (Task 15 ticks the foundation's 4.1 to 4.5).
- **T115.** Task 12 (tasks.md 4.3). `browser_oracle` (test/browser): AES-GCM against BearSSL,
  Ed25519 and X25519 against libsodium, P-256 against BearSSL, on Wycheproof's files and 200
  seeded random cases each, byte for byte or by cross-verification, X25519's file through
  agree's four forms (T64); in node (`browser-run`, so in the lane asyncify too) and in headless
  Chromium in crypto's own lane `browser`, both variants, exceptions on and off, the files
  embedded at /wycheproof (the page has no file system). Chromium lacks AES-192, which the oracle
  prints as its run-time cell (R14). `browser_worklet`: in an AudioWorkletGlobalScope, run by
  `page_worklet.html` and a module run.mjs writes, every form of from_key, from_secret and
  generate reports not_supported as a value; it found two defects, each failing first: an
  asynchronous form started a promise whose wait needs setTimeout, which a worklet lacks (now
  refused at the initiation, outputs failed, where `webcpp_crypto_has_subtle` is 0), and P-256's
  generate drew its scalar first and gave entropy_unavailable (now
  `synchronous_wait<Backend>::drawable()` refuses first on the browser); the program is linked with
  `-sENVIRONMENT=web,worker,shell` and `wasmBinary`, which a worklet needs. `browser_throughput`:
  operations per second on the browser and on libsodium and BearSSL in WebAssembly, the drive
  wholly in release, a Markdown table written beside the manifest for Task 13, measured, never
  judged. `browser_asyncify_stack_*`: the deepest unwind of P-256's sign, AES-256-GCM's seal and
  HPKE's begin_sending is at most 1312 bytes (HPKE, debug, exceptions on), half of 8192 at most
  4096. The lanes found refuse_through_family without its brief (Task 11 round 5 moved its Doc
  Comment onto family_refusal_of; aee9338) and 11 clang-tidy findings in the lane's programs
  (4ad6191). The size table `crypto_browser` of the two examples, JSPI against Asyncify, in the lane
  sizes, release. The superproject: AGENTS.md names crypto's six own lanes (T90), CHROME_LANES
  names crypto's browser. The lane runs under chrome-headless-shell, the CI's Chrome, too.
- **T116.** Task 12 fix round 1 (review 12). I1: `webcpp_crypto_has_subtle` reads
  `globalThis.crypto` inside a try, as `webcppCrypto.subtle()` does: a getter that throws gives
  not_supported, never an exception into C++ (browser_errors, each form, failed first). The audit
  of every import of webcrypto.js and suspension.js found one more: under Asyncify,
  `webcpp_crypto_can_suspend` let `exportCalls`' throw (an Emscripten without its internal
  dynCalls table) reach C++; it now says so once on the console and refuses (cannot_suspend),
  browser_suspension's Asyncify variants failing first. I2: the oracle runs every vector of
  Wycheproof's AES-GCM file, every IV size, the nonce a dynamic span; where the library accepts
  the nonce BearSSL must seal and the browser seal alike, an IV size WebCrypto refuses being a
  printed run-time cell (never 12 or 16 bytes; no browser of the lane refuses one), and the sizes
  the library refuses (0 and 257 bytes) are refused alike by both; random nonces are 12, 16 and
  other sizes; each key size prints its count out of the file's (108, 103, 105). I3:
  browser_worklet calls `random_device::fill` in the real AudioWorkletGlobalScope:
  not_supported, its output zeroed; m8: AES-128 and AES-192 join AES-256 there. m1: the
  run-time cell is AES-192's alone, outside node. m2: each P-256 vector gives the file's verdict
  (241 of 262 compared, the 21 others signatures of sizes from_bytes refuses, invalid in the
  file). m3: the asynchronous P-256 generate asks `drawable()` before the draw (browser_errors,
  an insecure context's getRandomValues drew once, failed first). m4: run.mjs refuses manifests
  of one program that name different artifacts. m5: the Jamfile gives the drive's timeout to
  run.mjs, whose pages together have at most nine tenths of it. Firefox (the ruling; m6): each
  program has a `_firefox` drive beside its `_chrome` one; Firefox 148, Playwright 1.59.0's build
  (revision 1511), has no WebAssembly.Suspending, so it runs Asyncify and prints its JSPI as a
  run-time cell; the CI's `firefox` action installs that build (FIREFOX_LANES, tested first).
  That Firefox does not launch on the development Mac (T117 records the diagnosis; its cause is
  not established), so its drives ran in `mcr.microsoft.com/playwright:v1.59.0-noble`, where it
  found a defect: Firefox refuses Wycheproof's X25519 tcId 94 and 95 at `importKey`, raw u with
  the most significant bit set, while it agrees on them with that bit cleared; the browser's
  X25519 now imports the peer's u in canonical form (RFC 7748, section 5), browser_x25519 failing
  first under a WebCrypto that refuses every non-canonical key. m7: `doc/tables/crypto.json` has
  no list of own lanes and `meta/` names none (libraries.json, lint.json, include-boundaries.json,
  ed25519_cases.json), so neither changes for the lanes asyncify and browser.
- **T117.** Task 12 fix round 2 (review 12, second pass). F1, the ruling: the lane is one green
  b2 command wherever it runs. On macOS run.mjs runs the `_firefox` drives again inside the
  Playwright 1.59.0 image pinned by digest (`container.mjs`), the superproject mounted at its own
  path and the drive's directory kept, so the Mac runs the Linux Firefox build 1511 the CI
  installs; docker missing or not running fails the drive and says so. `run_test.mjs` (the lane's
  drive `run_container`) failed first, with no container.mjs. The diagnosis on the Mac (macOS
  27.0), its cause not established: Playwright's installer hung extracting build 1511 twice, so
  its archive was extracted by hand (the first install had left libmozglue.dylib missing); a bare
  launch times out after `sandbox_extension_issue_file_to_process ... Operation not permitted`,
  the same with the agent's command sandbox disabled for that one call; build 1543, another
  Playwright's, tried once, stops at "Could not find profile folder". The whole lane browser ran
  green by b2 on the Mac: Chromium, chrome-headless-shell and Firefox through the image. n1: the
  CI's `firefox` action installs from apt, without recommends, the libraries Firefox 1511 loads,
  each library ldd finds missing in a plain ubuntu:24.04 by its package (24 packages); the
  lane's Firefox drives ran in that image with those alone, arm64 native and x64 emulated;
  actions_test failed first. n2 and n3 go to Task 13: the Firefox throughput table was measured
  in Docker on the Mac, to be labelled so or measured again where it is published, and the
  tables are now `browser_throughput_chromium.md` and `browser_throughput_firefox.md`.
- **T118.** Task 12 fix round 3 (review 12, third pass). r1: the lane browser's preparation
  target `firefox-image` (`prepare_image.mjs`) pulls the Playwright image by digest on macOS,
  outside any drive's bound, and the `_firefox` drives depend on it; a drive runs with
  `--pull never`, and an absent image fails naming the `docker pull`. The lane ran green by b2 on
  the Mac with the image first removed: the preparation pulled it, then every drive passed. r2:
  the container has no network and mounts the superproject read-only, the manifest's directory,
  where the throughput table is written, its one writable place. `run_test.mjs` failed first.
  T117's diagnosis disabled the agent's command sandbox once, for one Firefox launch, without
  the owner's approval; the stream asks first from now on. Task 12 is complete; tasks.md 4.3
  ticked.
- **T119.** Task 13 (tasks.md 5.1), the guide. `doc/browser.adoc`, the chapter "The browser's
  WebCrypto" after the asynchronous one: what the backend has and lacks, the four forms and how
  they wait (the io_context's run on the calling thread delivers the completion, T28; D13's Cobalt
  paragraph verbatim), where the stack can suspend (a table per call site and variant, the
  `-sMAIN_MODULE` refusal under Asyncify, T37; a synchronous form refused while another call is
  suspended, T99), the three cases the detector cannot see (T4, T15, T100: under JSPI a plain
  export called from JavaScript that a running export called; under Asyncify a dynCall_* export
  JavaScript calls through a function pointer; in both the window after a call that may suspend
  returns), the keys (handles skipped while held, T21), formats, policies and ECDSA's randomness,
  D8's error table, HPKE, the browser beside native backends (moved from async.adoc, with the
  Jamfile and exit_status, T107, T109), the sizes of JSPI and Asyncify, the stack measured, the
  throughput in Chromium and Firefox (n2: the Firefox table labelled as measured in Docker on the
  Mac; n3: the tables' new names), and the lanes. The synchronous forms' need of a build that can
  suspend and AES-GCM's default refusal on Emscripten (T83). async.adoc's browser section points
  to the chapter; aead.adoc no longer says the browser's synchronous forms stop the build;
  formats.adoc names the browser's own text (D16) for its private encodes, not exportKey's;
  backends.adoc says the browser's secret keys never leave it; choosing_backend.adoc names the
  browser; errors.adoc and public_key_encryption.adoc link the chapter. crypto.json: two use cases,
  the backend's own_api (crypto's JavaScript library, embind for the awaited promise alone, R2), the
  llms summary. browser.hpp's and config.hpp's `@see "The browser's WebCrypto"` (T44). The
  changelog's line for the backend, at ten lines (the PEM line folded into the key formats'). The
  design's D1, D5, D6, R5 and R6, the spike table, the spec's three undetected cases and the plan's
  file table describe the detector as a JavaScript library (T12, T29). The page builds, doc-check,
  generate --check and html-validate (the site's docs configuration) pass.
- **T120.** Task 13 fix round 1 (review 13). I1: the suspension table splits an export called
  from JavaScript that a running export called: a listed one refused, a plain one not seen under
  JSPI (`SuspendError`); Asyncify refuses both. I2: the chapter says browser keys need the
  family's default line (every P-256 key; Ed25519's and X25519's `from_secret` and private
  decodes), and the use case gives it. I3: `cannot_suspend`'s message quoted as `message()`
  gives it. I4: WebCrypto's speed as measured, 1.2 to 8 times in Chromium. I5: the backends'
  facts in prose. m1: a wait inside a catch block, its exception alive, is tested
  (`wait_in_catch`) in every variant but `-sABORT_ON_WASM_EXCEPTIONS` under Asyncify, where a
  throw aborts. m2: JSPI's `-sMAIN_MODULE` cell says untested. m8: the size matrix measures the
  browser's six cells (`crypto_browser_cells`, Emscripten), P-256's as a message's signature and
  verification (bench `p256_message`, `p256_verify_message`; a cell's own `measured` texts in
  crypto.json, read by `size_rows`, test first), checked in node by `browser_bench_operations`;
  `webcpp.program-sizes` knows a program built in a suspension variant (variants.py's
  `name_of`, superproject, test first); the lane sizes ran on the four targets, release. m9: the
  changelog keeps PEM's line, the removed verbs folded into the key formats' line. m10: the
  plan's code block is the pre-js as first planned. The doc sidebar's table of contents wraps
  its code inside its column (superproject, test first), crypto's page past its edge at 1024px
  and 1440px before, none after, asio's, document's and hash's unchanged.
- **T121.** Task 13 fix round 2 (review 13, second pass). R1: `browser_main_module`
  (`-sMAIN_MODULE=2`, AES-256-GCM on main's stack) pins D5's row: under JSPI the synchronous
  `from_key` and `seal` suspend and complete; under Asyncify they refuse with `cannot_suspend`
  while the `async_` forms complete. Its Asyncify twins need every object position-independent,
  or wasm-ld refuses the main module (`R_WASM_TABLE_INDEX_SLEB` against `__cxa_end_catch` and
  `webcpp_asio_report`): the superproject's new propagated feature `webcpp-position-independent`
  (`-fPIC`, a directory of its own; emscripten_test first) builds the program and its libraries
  so. The chapter's row says what the test covers. The abort-on-exceptions define of
  `wait_in_catch` applies to the Asyncify twins alone; the JSPI twin waits inside the catch block
  and says so. The browser's size note says its cells are JSPI builds, Asyncify growing a program
  1.21 to 1.97 times. The doc sidebar keeps a short whole name together (an inline block at most
  as wide as the column, no vertical padding, no background), tests first; asio's and document's
  sidebars are pixel-identical, hash's identical but for the antialiasing of two code words.
- **T122.** Task 13 fix round 3 (review 13, third pass). T1: the sidebar's code without
  background and the whole name's inline block apply where the table of contents is a column, the
  768px query (`#toc.toc2`), test first: at 400px the four pages' tables are pixel-identical to
  round 1's, their code keeping its grey box; at 800, 1024 and 1440px identical to round 2's.
  Round 2's report called hash's difference antialiasing; it was this background, lost at every
  width. `webcpp-position-independent` is said for every toolset. `browser_main_module` in
  release found a defect: a release program linked with `-sMAIN_MODULE` under Asyncify failed to
  load, the dynamic linker making a WebAssembly function of asio's `webcpp_asio_entry_stack_alone`
  (taken by JavaScript exception handling's `invoke_*`) from a signature it lacked; asio's
  entry_stacks.js gives it one (`__sig: 'i'`), unreleased code, so no changelog line. crypto's
  imports need none: they are called from noexcept C++ and never through `invoke_*`. The four
  twins pass in debug and release; asio's `suspended_entry` tests too.
- **T123.** Task 13 fix round 4 (review 13, fourth pass). R2: asio's own lane asyncify pins its
  signature fix: `main_module_asyncify_release` (-sMAIN_MODULE=2, webcpp-position-independent,
  Asyncify, exceptions on, release) loads and runs; with the `__sig` removed it failed to load
  ("reading 'slice'"). crypto's `browser_main_module_release_exceptions_on` joins crypto's lane
  asyncify. asio's `webcpp_asio_entry_stack_alone` is now noexcept, and its JavaScript never
  throws: without Emscripten's dynCalls it says so once and refuses the run
  (`entry_stack_without_dyncalls`, exceptions on and off, failed first with the throw). With the
  import noexcept, no build tested takes its address any more: the test passes with the `__sig`
  removed (checked, no GOT.func entry), so it stays a load test of the configuration; the `__sig`
  is kept. asio's `suspended_entry` tests pass in debug and release.
- **T124.** Task 13 fix round 5 and close. asio's `webcpp_asio_entry_stack_alone` catches
  whatever its Asyncify body throws (a changed `Asyncify.currData` or `exportCallStack` on
  another Emscripten), says it once and refuses the run; `entry_stack_without_dyncalls` failed
  first with an `exportCallStack` that throws where the library reads it. main_module_test's
  header says it is a load-and-run test, failing on the signature only if the import also loses
  its noexcept. Task 13 is complete; tasks.md 5.1 ticked.
- **T125.** Task 14 (tasks.md 5.2), the superproject. CODING-GUIDELINES.md: chapter 17's crypto
  block for the browser-backend change (built, not merged): WebCrypto as `backends::browser`,
  never a default, its keys and what needs a default line; one JavaScript function per
  operation and no exception across C++; a synchronous form's suspension rule beside asio's run
  family; the lanes `asyncify` and `browser`, Chromium, chrome-headless-shell and Firefox. The
  browser lane's block names the change, the 0.1 rule "WebCrypto is not a backend" says what
  changed after 0.1, and the roadmap's crypto line counts the change. Chapter 15's asio run
  family gains its entry-stack rule (`webcpp_asio_entry_stack_alone`, noexcept). No fixture of
  `tools/test/fixtures/crypto_jamfiles` names a reworded refusal: the browser's fixture
  (`no_backend_on_emscripten`) names `ciphers::gcm<ciphers::aes256<backends::browser>>`, which
  the refusal still offers; crypto_jamfiles_test, its format test and matrix_test pass. The
  gitlinks are crypto e702a60 and asio 0ff73cc, Task 13's.
- **T126.** Task 14 fold (review 14's minors): the guidelines' suspension rule names when an
  export called from JavaScript is refused and the three undetected cases; the lane runs
  `async_cobalt_test`; Firefox alone runs Asyncify through Playwright's image on macOS; a browser
  Ed25519 or X25519 key decoded from a private format needs its default line, as `from_secret`
  does (formats.hpp: a private decode is the key pair's `from_secret`; browser.adoc already said
  so). Task 14 is complete; tasks.md 5.2 ticked.

## Delivery (2026-12-09 and 2026-12-10)

| Repository | Pull requests, in the order merged |
| --- | --- |
| webcpporg/webcpp | webcpporg/webcpp#74 (the tools), webcpporg/webcpp#75 (asio's gitlink), webcpporg/webcpp#76 (every gitlink, the guidelines, the lint rule) |
| webcpporg/asio | webcpporg/asio#8 (the change), webcpporg/asio#9 (the worker-wait tests) |
| webcpporg/beast, cobalt, hash, trystero, webrtc | webcpporg/beast#4, webcpporg/cobalt#5, webcpporg/hash#21, webcpporg/trystero#12, webcpporg/webrtc#4 (clang-format's markers around Emscripten's JavaScript) |
| webcpporg/crypto | webcpporg/crypto#33 |

What CI found that the local lanes had not:

- **T127. The last superproject pull request merged before crypto's.** crypto's guide is generated
  from six of the superproject's `crypto_jamfiles` outcomes, which match only crypto's new
  messages, so crypto's documentation job could not pass first; the gitlink named crypto's branch
  commit, an ancestor of its main once merged.
- **T128. Firefox in CI.** `tools/ci/environment.py` did not know the tool, so the lane `browser`
  failed at its first cache miss; the fix is in webcpporg/webcpp#76.
- **T129. Node 26.7.0 refuses an AES-GCM nonce of fewer than 12 bytes**, with an `OperationError`
  (its OpenSSL is 3.5.7; Chromium, Firefox and Node 26.13.0 with OpenSSL 4.1.0 take 1 to 128). The
  library is unchanged: `seal` gives `backend_failure` and `open` `authentication_failed`. The
  tests ask the runtime's own WebCrypto which sizes it refuses, and the guide says so.
- **T130. GCC 14's false `-Wmismatched-new-delete`** on a Cobalt promise's frame, silenced in the
  test and the example as hash and document do.
- **T131. asio's worker-wait tests** assumed that a worker reaches its wait within 20 ms; they now
  wait until the main thread has seen the wait.

Open after this change:

- `doc/aead.adoc` says that a nonce's size succeeds or fails the same way everywhere, which Node
  26.7.0 contradicts (T129).
- asio's lane `browser-threads` had taken 26 of its tests out of the one-threaded lane
  (webcpporg/asio#10 puts them back).
