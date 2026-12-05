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
    `crypto::imports_secret_keys_v<B>` (`<webcpp/crypto/supports.hpp>`), both false for
    `backends::browser` (non-extractable keys, owner decision 6); `imports_secret_keys_v` false
    means `from_secret`, `async_from_secret` and the private decodes refuse; a cipher's `from_key`
    does not consult it;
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
