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
