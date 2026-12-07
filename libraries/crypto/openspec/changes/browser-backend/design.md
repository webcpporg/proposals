## Open questions for the owner

None are left. The owner answered the first draft's five questions on 2026-11-30: Q1 by owner
decision 6, Q2 to Q5 by owner decisions 7 to 10, each with the recommended option (a).

## Context

This change is part B of the foundation's increment 4 (`libraries/crypto/openspec/changes/
foundation/`, D13 and tasks 4.1 to 4.5). It starts from crypto's `main` after the changes queued
before it: crypto/sign-unified, uniform-types, formats, hpke, primitives and backend-concepts.

**What crypto has.** The asynchronous family of part A (`<webcpp/crypto/async.hpp>`, crypto#14,
reshaped by sign-unified and uniform-types): every operation in four mirrored forms (member and
free, synchronous and asynchronous; the asynchronous members declared in each class and defined
in `async.hpp`), each asynchronous form an Asio asynchronous operation taking first the executor
its completion is posted to and last any completion token, completing with
`void(boost::system::error_code, T)` and, on an error, the empty object a move leaves. On a
synchronous backend it runs the synchronous call when the operation is initiated and completes
through `asio::post` (`detail::post_initiation`, `complete_by_post`). The seam for this change:
`detail::asynchronous_backend_v<Backend>` (`detail/asynchronous.hpp`, false for every backend),
the declared-only `detail::async_engine<Backend>` whose members `async.hpp` documents
(`from_secret`, `from_key`, `generate`, `seal`, `open`, `sign`, `verify`, `agree`), the refusals
of the constructions WebCrypto lacks on such a backend (`refuse_aead_on_asynchronous_backend`, a
`prehashed` input refused by `can_sign`, Ed25519ph refused), and P-256's asynchronous sign and
verify taking the message, hashed with SHA-256, as WebCrypto's ECDSA does (part A's controller
ruling, kept by sign-unified). The algorithms on `main`: AES-GCM (`ciphers::gcm<aesN<B>>`, N 128,
192, 256), the raw AES block, ChaCha20-Poly1305 and its forms, the secret boxes and crypto_box,
the sealed box, kx, Ed25519 and Ed25519ph, X25519, P-256 (ECDSA with SHA-256, ECDH's raw x),
secp256k1 and its modules, raw ChaCha20 (primitives), HPKE (hpke), the key and signature formats
over webcpp::codecs (formats), each verification with its mandatory policy (formats' D9).

**What webcpp::asio gives** (`libs/asio` at the superproject's `main`): on Emscripten the
`io_context`'s run family suspends the WebAssembly stack into the browser's event loop;
`webcpp::asio::browser::async_await(executor, promise, token)` awaits a JavaScript promise
(`emscripten::val`) as an Asio operation, a rejection completing with
`browser::error::promise_rejected`, a cancellation with `operation_aborted` at once, the
completion posted through the bridge; `browser::main_thread_context` posts handlers to the main
browser thread from workers (pthreads builds only), handlers that "must not suspend
WebAssembly's stack". The run family may be called only on `main`'s stack or on an export listed
for suspension (`-sJSPI_EXPORTS`, `ccall(..., {async: true})`); anywhere else its first
suspension fails, "a `SuspendError` under JSPI, an unwind that corrupts a suspended `main` under
Asyncify" (CODING-GUIDELINES.md, asio's chapter).

**What webcpp-suspend is** (`tools/webcpp.jam`, region `suspend`): the propagated composite
feature `webcpp-suspend`, `jspi` by default (JavaScript Promise Integration, with WebAssembly
exceptions) or `asyncify` (Emscripten's Asyncify, composing JavaScript exceptions, built in its
own directory `webcpp-suspend-asyncify/`); asio's usage requirements link `-sJSPI` or
`-sASYNCIFY` by the variant, with no list of suspending imports (Emscripten finds them) and
Asyncify's stack of 8192 bytes unless a program raises `asyncify-stack-size`. Every browser test
of the libraries built on asio is declared in four builds (JSPI and Asyncify, each with
exceptions on and off), the Asyncify ones in an own lane `asyncify`; a page program is built in
both variants by `webcpp.variants` with a manifest the loader `webcpp-asio-loader.mjs` reads.

**How the browser test lanes run today.** The ordinary Emscripten lane runs every test under
node 26.13.0 (`node-pre.js` fails a test whose `main` did not finish), in the JSPI variant;
crypto's own WebCrypto oracles (`oracle_25519`, `p256_webcrypto_oracle`,
`formats_25519_webcrypto_oracle`) already link `-sJSPI` and wait for `crypto.subtle` with
`EM_ASYNC_JS` in `main`. Chrome runs in a library's own lane `browser` (webcpp::webrtc's model,
`libs/webrtc/test/browser/`): each program built by `webcpp.variants` in both variants, with
exceptions on and off, and a `webcpp.drive` whose `run.mjs` starts headless Chrome through
puppeteer, loads each variant's artifact and waits for the program's success line; the CI's
container has Chrome (`tools/ci/actions/chrome`). Crypto has its `asyncify` lane (T89) and no `browser` lane yet.

**What webcpp::hash did** (`libs/hash`, `backends::webcrypto`, its D23 and rulings R73, R74):
the asynchronous digest, HMAC, HKDF and PBKDF2 over WebCrypto, built with `emscripten::val`,
awaited through `async_await`; a refusal or a rejected promise completes with the output zeroed;
the executor's context must be an `io_context` (compile time for a concrete executor, run time
for a type-erased one, `invalid_parameters`); every JavaScript buffer that held a secret zeroed at
the end. No synchronous form takes it.

**WebCrypto's coverage**, read in the Web Cryptography API and the Secure Curves draft, the
engines' release notes and node 26.13.0, as of 2026-11-30:

| Algorithm (crypto's) | WebCrypto | Chrome | Firefox | Safari | node 26 |
|---|---|---|---|---|---|
| AES-128-GCM, AES-256-GCM | `AES-GCM` | yes | yes | yes | yes |
| AES-192-GCM | `AES-GCM`, 192-bit key | refused (`OperationError`) | yes | yes | yes |
| Ed25519 (`eddsa`) | `Ed25519` (Secure Curves) | 137 and later | 130 and later | yes (17) | yes |
| X25519 | `X25519` (Secure Curves) | 133 and later | 130 and later | 18.4 and later (STP 211) | yes |
| P-256 ECDSA, SHA-256, P1363 `r \|\| s` | `ECDSA` with `{hash: "SHA-256"}` | yes | yes | yes | yes |
| P-256 ECDH, raw x | `ECDH`, `deriveBits(256)` | yes | yes | yes | yes |
| Ed25519ph, prehashed ECDSA, secp256k1, ChaCha20-Poly1305, XChaCha20-Poly1305, the boxes, the sealed box, kx, raw ChaCha20, raw AES block | none | | | | |

Differences that matter: WebCrypto's ECDSA is randomized (not RFC 6979) and may give a high S;
its Ed25519 verification does not refuse a small-order public key in Chrome (the Secure Curves
issue on small-order checks stays open; Firefox refuses), where crypto's `canonical` policy does;
WebCrypto's X25519 `deriveBits` rejects an all-zero result with `OperationError`, as crypto's
`agree` does with `weak_public_key`.

**Key formats, WebCrypto's against crypto/formats'** (`importKey`, `exportKey`):

| crypto's format | WebCrypto | Use here |
|---|---|---|
| public `raw` (Ed25519 and X25519 32 bytes, P-256 uncompressed 65) | `"raw"` public import and export (P-256's compressed point is not portable) | the public key a generated key pair gives, read once by `exportKey("raw")` |
| public `spki` | `"spki"` | not used: crypto writes and reads SPKI itself from the public bytes it keeps |
| private `pkcs8` | `"pkcs8"`, import; export only of an extractable key | `from_secret`'s import (crypto's own PKCS#8 encoder writes the bytes) |
| key pair `raw` (the seed or scalar) | none for a private key (the "raw-secret"/"raw-seed" formats are a draft) | imported through PKCS#8 |
| `pem(F)` | none | crypto's, over the bytes above |
| JWK | `"jwk"` | not used (crypto's JWK is deferred) |

**A spike settled the suspension facts** (2026-11-30, Emscripten 6.0.11, node 26.13.0, one C++
file waiting for `crypto.subtle.digest` through a suspending import; not committed):

| Entry | JSPI | Asyncify |
|---|---|---|
| `main`, before and after other suspensions | waits, the value right | waits, the value right |
| a static initializer, before `main` | `SuspendError: trying to suspend without WebAssembly.promising`, thrown through `initRuntime`: the program never reaches `main` | the unwind returns early into `initRuntime`, `main` runs, then the rewind traps (`RuntimeError: memory access out of bounds`) |
| a plain export called from `setTimeout` | `SuspendError` thrown to the JavaScript caller, the C++ frames skipped (no destructor runs) | the export returns 0 at once to its caller, then finishes later: a silent wrong value |
| a detector that tracks the activations of the module's promising exports (a JavaScript library, `src/browser/suspension.js`, wrapping `WebAssembly.promising` and `WebAssembly.Suspending`; a pre-js in the spike, T12) | refuses the static initializer and every plain export, while `main` suspended and after it returned; allows `main` and an export listed in `JSPI_EXPORTS` while no other activation is suspended (R16) | |
| a detector reading `Asyncify.currData`, `Asyncify.state` and Asyncify's stack of exports | | refuses the static initializer, a plain export while `main` sleeps, and a plain export called after `main` returned (T4) |

So waiting is possible where the owner's entries are, the failure elsewhere is a trap or a silent
wrong value, never an error a program can read, and a detector that runs before the wait can turn
the owner's three entries into an error value on both variants.

## What this change assumes from crypto/backend-concepts

Designed against `libraries/crypto/openspec/changes/backend-concepts/` (proposed, approved
2026-11-22 and 2026-11-23). This change uses, and would change with, exactly these:

1. **The concepts' home and form** (its D1, D2): `detail::backend::*` concepts in
   `<webcpp/crypto/detail/backend/*.hpp>`, static member functions of an engine over
   `typename Engine::state`, every function `noexcept`, results `boost::system::result` or `bool`
   for a public predicate, outputs into fixed spans, `crypto::error` codes only, `move` and
   `reset` for every state, and its semantic contract (the public function holds the timing
   guard, the engine allocates nothing of the program's, `reset` wipes and releases any handle,
   the canary read first).
2. **The opaque key** (its D3): the key capabilities split into `*_import`, `*_generate`,
   `*_public`, the uses and `*_export`; a state may be a handle; a backend without `*_export`
   gets `secret()` and the private formats refused at compile time naming the capability (here
   the refusal is driven first by the trait of owner decision 6, D16, and the two agree, checked);
   `generate()` uses the engine's `*_generate` when it has one, else `random_device` and
   `*_import` (its R3): Ed25519 and X25519 on the browser have `*_generate`, P-256 has not (owner decision 10).
3. **The catalogue's names** (its D4) for the capabilities this backend implements:
   `gcm<E, KeySize>`, `ed25519_import`, `ed25519_generate`, `ed25519_public`,
   `ed25519_signing`, `ed25519_verifying`, `x25519_import`, `x25519_generate`, `x25519_public`,
   `x25519_agreement`, `p256_import`, `p256_public`, `p256_ecdsa_message_signing`,
   `p256_ecdsa_message_verifying` (the message forms alone: WebCrypto's ECDSA hashes the message
   itself, so the digest forms `p256_ecdsa_signing` and `p256_ecdsa_verifying` are absent, T68),
   `p256_ecdh`, and the asynchronous ones `async_import`,
   `async_generate`, `async_seal`, `async_open`, `async_sign`, `async_verify`, `async_agree`
   (not `async_export`: owner decision 6).
4. **The check in both directions** (its D5, D7, R7, R8): each engine asserts its concepts, the
   specialization marker `is_specialization`, `detail::shipped_backends` generated from the table
   (to which `backends::browser` is added on Emscripten), the table's presence cells checked
   against the concepts on every target where the backend builds, `supports_v` meaning the use
   operations and `supports_capability_v<capabilities::..., B>` one cell per capability, run-time
   cells present in both with the table's `runtime` annotation.
5. **The public constraints** (its D9): each public member checks the capability it uses, after
   the primaries' generated refusals.
6. **Its D6, which this change amends**: it says a backend that completes by itself implements the
   `async_*` concepts "and none of the synchronous ones; the public synchronous forms keep
   refusing". Here the browser backend implements both: its synchronous engine functions wait by
   suspension (D3, D4 below). The amended text is in that design.
7. **Its test-only opaque backend** (`test/backends/opaque.hpp`, synchronous and `opaque_async`):
   kept as it is; this change adds the real one beside it.

If backend-concepts lands with other names, this change follows them (a rename in the plan); if
it lands without the split of import and export, D6's refusals are written against the engines
directly, with the same messages.

## Owner decisions (2026-11-23, binding)

1. **`backends::browser` over WebCrypto's `crypto.subtle`, keys held as opaque `CryptoKey`
   objects.** Queued right after backend-concepts.
2. **The synchronous forms on the browser backend suspend until the promise settles**, through
   webcpp-suspend (JSPI by default, Asyncify as the fallback, both already in the build); they
   refuse with a clear error on the entries that cannot suspend (static initializers before
   `main`, plain exports called from JavaScript events, `main_thread_context` handlers), with a
   message test for the static initializer's case. The wording of formats and backend-concepts
   ("the synchronous forms refuse on the browser") is updated accordingly.
3. **A crypto and Cobalt example and test**: `co_await` of crypto's `async_*` with
   `cobalt::use_op`; errors through exceptions and through `cobalt::as_result`; natively, on
   Emscripten under JSPI and Asyncify, and on WASI; with and without exceptions; and a paragraph
   of the guide recommending Cobalt for readable asynchronous code in the browser. No API change:
   the executor stays explicit. One Cobalt target name only, `/webcpp/cobalt//cobalt`
   (2026-11-14).
4. **HPKE's browser forms are part of this change** (2026-11-23, the queue: hpke before part B).
5. **The algorithms WebCrypto lacks stay native on the browser**: the design says how a program
   mixes the browser backend with the native ones.

## Owner decisions (2026-11-30, binding)

6. **Non-extractable keys only, and "cannot export secret keys" a property of any backend**
   (the owner's answer to the first draft's Q1, option (a), and its extension). Every key of
   `backends::browser` is made non-extractable; there is no `backends::browser_extractable` tag
   and no run-time flag. Whether a backend lets secret key bytes leave it is one trait of the
   backend, `detail::exports_secret_keys_v<Backend>` (true for every native backend, false for
   `backends::browser`), which drives every refusal of a call that hands out a secret key's bytes:
   `secret()`, the private encodes of the formats (`pkcs8`, `pem(pkcs8)`, a key pair's `raw`), and
   any other such call (D16). A later backend whose keys never leave it (a PKCS#11 token or a
   YubiKey's PIV, Apple's Secure Enclave, a TPM) declares the trait false and inherits every
   refusal with no rework; those backends are not planned here.

7. **Where the stack cannot suspend, the refusal is an error value** (the first draft's Q2, option
   (a)): the synchronous call returns `crypto::error::cannot_suspend` before any check of its
   inputs and any WebCrypto call, its `message()` naming the entries and the fix; no assertion
   (D5, D8).
8. **An imported browser key pair's public key is computed by the family's native default backend**
   (Q3, (a)): libsodium for Ed25519 and X25519, BearSSL for P-256, from the secret already in
   WebAssembly memory; a program that calls `from_secret`, decodes a private format or generates a
   P-256 key pair on the browser links that backend's line (`/webcpp/crypto//ed25519-default`,
   `x25519-default`, `p256-default`), which the generated refusal names; never a JavaScript JWK
   round trip (D6).
9. **webcpp::hash's browser backend follows in a small hash change after this one** (Q4, (a)),
   queued as a follow-up outside this change: `hash::backends::webcrypto` renamed
   `hash::backends::browser`, its synchronous functions given the same suspension, and the
   suspension detector moved from crypto to `webcpp::asio::browser` (R4's follow-up) so that both
   libraries use one. Nothing in this change depends on it.

   > **Amended on 2026-12-01 by device-backends** (that change's owner decision 10, a rule for every
   > asynchronous function of hash and crypto): the same hash follow-up change carries the rule for
   > hash. Hash's heavy functions (`argon2id`, `argon2`, `scrypt`, `bcrypt`, `bcrypt_pbkdf`,
   > `bcrypt_verify`, `pbkdf2`) change their first parameter from a work executor to the completion
   > executor (the handler's associated executor still wins); hash gains a per-process worker thread,
   > serial, started at the first heavy call, running one derivation at a time, so that a program
   > never has to create a pool; and a named argument `hash::work_on(executor)`, placed before the
   > completion token, lets a program choose where the CPU work runs. `WEBCPP_HASH_HAS_THREADS`
   > still gates them; the browser backend keeps its own rule (no thread on Emscripten: the browser
   > runs the work). Hash's documentation, examples, its guide's section "Asynchronous calls" and its
   > Cobalt examples change with it.
10. **A P-256 browser key pair's scalar is drawn in C++ and imported twice** (Q5, (a)): `generate()`
    draws it with `random_device`, imports it as an `ECDSA` key and as an `ECDH` key (both
    non-extractable), computes the public key natively (decision 8) and wipes it; the key pair
    keeps both uses (R9). Ed25519 and X25519 keep WebCrypto's `generateKey`.

The standing rules apply: a library builds without exceptions and may throw where they are
available (no blanket no-throw rule); public names spelled out, an algorithm's proper name as it
is; no two-word naming rule; MSVC verification is 14.3 and 14.5 x64 debug plus arm64 14.5's DIT
and timing tests; fix rounds verify scoped, every lane runs on a task's first implementation and
on the final head; sizes and speed measured on release builds only; every new function that
touches a secret holds `secure::timing_guard`.

## Goals / Non-Goals

**Goals:** `backends::browser` for every algorithm crypto has that WebCrypto offers (AES-GCM,
Ed25519, X25519, P-256's ECDSA and ECDH), in all four forms of each operation, with one
implementation per operation; synchronous forms that suspend under both variants and refuse with
an error value where the stack cannot; keys that never leave WebCrypto; the verification policies
and low-S signing kept to their meaning; HPKE on the browser; native backends beside it for what
it lacks; Cobalt's example, test and guide paragraph; the foundation's oracle against the native
backends in node and Chrome; the lanes `browser` and `asyncify`.

**Non-goals:** the algorithms WebCrypto has that crypto does not (AES-CBC, AES-CTR, AES-KW,
P-384, P-521, RSA): each joins the browser backend in the change that brings it to crypto (amended
on 2026-12-01 by device-backends: RSA-2048's RSASSA-PKCS1-v1_5 with SHA-256 joins it there, its D19);
extractable keys (owner decision 6); the other backends whose keys never leave them (PKCS#11,
the Secure Enclave, a TPM: the trait leaves room for them, nothing more; amended on 2026-11-30: they
are planned by crypto/device-backends, right after this change); JWK (deferred by formats); WebCrypto's HKDF, PBKDF2 and digests (hash's);
a browser backend for hash (owner decision 9, a later change); WebCrypto in a WASI host; making the browser a default backend
anywhere (part A's R-A4: the browser is used only where a type names it); a change to
webcpp::asio or webcpp::cobalt.

**Anti-goals:** a synchronous form that silently returns before the browser answered (Asyncify's
early return); a JavaScript exception that crosses C++ frames; a secret in a JavaScript string; an
operation that answers differently by backend for the same inputs where both are deterministic.

## Approaches

**A. The foundation's plan: no synchronous member on the browser** (refused at compile time,
"backends::browser is asynchronous: call async_<name>"). Superseded by owner decision 2: a program
on the browser could not call the same code it calls natively, and generic code written over the
synchronous forms (the formats' value codecs, HPKE's synchronous chain) would not run there.

**B. Synchronous forms by a nested event loop** (the synchronous call runs the `io_context` until
the promise's completion arrives). Rejected: the run family may not be called from inside a
handler (asio's flags refuse it), and a synchronous call made outside any `io_context` would need
one of its own.

**C. Synchronous forms by suspension (chosen, owner decision 2).** The synchronous engine
function calls one suspending import that returns WebCrypto's promise settled into a value; JSPI
or Asyncify suspends the WebAssembly stack until it settles. A detector run first refuses where
the stack cannot suspend.

**D. `emscripten::val` chains, as hash does.** Each WebCrypto step built in C++ with
`emscripten::val`. Rejected for crypto (R2): a JavaScript exception thrown synchronously by a call
(a `TypeError` on bad arguments, a `DataError` some engines throw instead of rejecting) would cross
the C++ frames, which no `catch` stops and whose destructors do not run, and a secret would pass
through more JavaScript temporaries than it must.

**E. A JavaScript library of one function per operation, each returning one promise settled into
an envelope (chosen).** No JavaScript exception crosses into C++; the secret's JavaScript copies
are the few the function makes and zeroes; the same function serves the synchronous and the
asynchronous form.

## Decisions

### D1. The backend: tag, header, target, targets

`crypto::backends::browser`, a tag type with `static constexpr std::string_view name =
"browser"`, as every backend. `<webcpp/crypto/backends/browser.hpp>` exists on Emscripten only;
included elsewhere it stops with "webcpp::crypto: backends::browser is WebCrypto in a browser or
node, on Emscripten only; on this target use the family's default backend". The Jamfile line is
`<library>/webcpp/crypto//browser`, an alias whose usage requirements are
`<library>/webcpp/asio//asio` (for `async_await` and for the variant's `-sJSPI` or `-sASYNCIFY`,
which asio's usage requirements already link by `webcpp-suspend`), crypto's JavaScript
(`src/browser/webcrypto.js` and `src/browser/suspension.js`, each a `--js-library`, T12) and
`-lembind` where asio does not already give it; on another target the alias is refused by the
generated "not on this target" message. `detail::asynchronous_backend_v<backends::browser>` is
true. `<webcpp/crypto.hpp>` leaves the header out, as it leaves out `async.hpp`, naming
webcpp::asio as the reason.

### D2. What it offers

| Type | Operations on `backends::browser` | WebCrypto |
|---|---|---|
| `ciphers::gcm<ciphers::aes128<backends::browser>>`, `aes256` | `from_key`, `seal`, `open` (one-shot, in place) | `importKey("raw", ..., "AES-GCM")`, `encrypt`, `decrypt` with `{iv, additionalData, tagLength: 128}` |
| `ciphers::gcm<ciphers::aes192<backends::browser>>` | as above; `from_key` is `not_supported` where the engine refuses 192-bit keys (Chrome) | run-time cell |
| `curves::ed25519::basic_keypair<backends::browser>` | `generate`, `from_secret`, `public_key()`, `sign(eddsa, message)` | `generateKey`, `importKey("pkcs8")`, `exportKey("raw")` of the public key, `sign("Ed25519")`; run-time cell |
| `crypto::verify(eddsa, canonical, signature, message, public_key)` on the browser | verify | `importKey("raw")` of the public key, `verify("Ed25519")`, after D7's checks |
| `curves::x25519::basic_keypair<backends::browser>` | `generate`, `from_secret`, `public_key()`, `agree(peer)` | `generateKey`, `importKey("pkcs8")`, `deriveBits({name: "X25519", public}, 256)`; run-time cell |
| `curves::p256::basic_keypair<backends::browser>` | `generate`, `from_secret`, `public_key()`, `sign(ecdsa_sha256, message)`, `agree(peer)` | the scalar drawn by `random_device` and imported twice, as `ECDSA` and as `ECDH` (R9, owner decision 10), `importKey("pkcs8")`, `sign({name: "ECDSA", hash: "SHA-256"})`, `deriveBits({name: "ECDH", public}, 256)` |
| `curves::p256::basic_public_key<backends::browser>` | `verify(ecdsa_sha256, low_s_only \| any_s, signature, message)` | `importKey("raw")`, `verify` after D7's checks |
| HPKE suites over the above | every form (D11) | composed |

Every other algorithm on `backends::browser` keeps the refusal it has (the constructions WebCrypto
lacks name the backends that have them: `refuse_on_asynchronous_backend`, generated per family
(T106), the prehashed inputs, Ed25519ph;
the generated refusal of the primary engine for secp256k1, raw ChaCha20 and the raw AES block,
which names the backends that have them), now worded for both forms (R11). GCM's incremental forms
(the streaming open of crypto/api-gaps) stop the build on the browser: WebCrypto has no
incremental AES-GCM ("WebCrypto's AES-GCM is one-shot: seal and open the whole message, or use a
native backend for the incremental open").

### D3. One implementation per operation

Each operation is one JavaScript function of `src/browser/webcrypto.js` (an Emscripten JS
library, `addToLibrary`), called from C++ through an `extern "C"` import, which:

- copies its inputs out of WebAssembly memory into fresh `Uint8Array`s at the call (so neither a
  memory growth nor a later change of the caller's bytes affects it);
- looks up the keys it uses in the key table (D6);
- returns a promise that always fulfils, with an envelope `{ok, value, name}`: `ok` true and the
  result's bytes or handle, or `ok` false and the `DOMException`'s or error's `name`; a synchronous
  throw of WebCrypto is caught and becomes a fulfilled envelope too;
- zeroes, when the promise settles, every `Uint8Array` it made that held a secret (a key's bytes
  to import, a plaintext, a shared secret before it is copied out).

The C++ side, `detail::browser`, has one engine per algorithm (`detail::browser_gcm_engine<KeySize>`,
`browser_ed25519_engine`, `browser_x25519_engine`, `browser_p256_engine`), and for each operation
three pieces: the call that starts the promise (`start`), the copy of a settled envelope into the
outputs and the error mapping (`finish`), and the two ways to wait for it:

```cpp
// the synchronous engine function (the backend-concepts' synchronous capability), which the
// public synchronous member reaches as on every backend:
static boost::system::result<void> sign(state const& key, std::span<std::uint8_t const> message,
                                        std::span<std::uint8_t, 64> signature) noexcept {
    if (auto const allowed = detail::browser::require_suspension(); !allowed) return allowed.error();
    auto envelope = detail::browser::wait(start_sign(key, message));   // suspends (D4)
    return finish_sign(envelope, signature);
}

// the asynchronous engine function (async_engine<backends::browser>::sign), which the public
// asynchronous member reaches as on every backend:
template <class Executor, class Token>
static auto async_sign(Executor const& executor, state const& key, std::span<std::uint8_t const> message,
                       Token&& token) {
    return detail::browser::async_settle<signature_type>(executor, start_sign(key, message),
        [](envelope const& settled, signature_type& out) { return finish_sign(settled, out.span()); },
        std::forward<Token>(token));                                    // async_await (D9)
}
```

`start_*` and `finish_*` are the operation's one implementation; the two waits differ only in how
the envelope arrives. The public members of the curves and ciphers do not change: they reach the
engine through backend-concepts' constraints as on every backend, so that the four forms of an
operation share their guards, checks and errors (sign-unified's D9).

### D4. How a synchronous form waits

`detail::browser::wait(promise)` calls one import, `webcpp_crypto_wait`, declared in
`webcrypto.js` with `__async: true` (Emscripten makes it a `WebAssembly.Suspending` import under JSPI
and an Asyncify sleep under Asyncify), which returns the promise's envelope. The variant is the
program's `webcpp-suspend`, linked by asio's usage requirements (D1); no other flag is added and
no list of imports is kept, as asio keeps none. The wait holds nothing a suspension cannot hold:
the timing guard is a stack object (a no-op on WebAssembly), the key's handle and the copied inputs
live in the JavaScript closure. The envelope never rejects, so neither variant ever sees an
exception at the resumption. A suspension inside a C++ `catch` block is fine under JSPI and under
Asyncify (whose exceptions are JavaScript's); the guide warns that a synchronous browser call made
inside a `catch` block of a JSPI build that a native port wrote is legal but stops the whole
program's progress until the browser answers, as every synchronous call does.

What waiting means for the rest of the program: the whole WebAssembly stack waits, the
`io_context`'s other handlers included, while the browser's event loop runs (events reach asio's
bridge, which only posts). A program that wants its handlers to keep running uses the
asynchronous forms; the guide says so beside the Cobalt paragraph (D13).

### D5. Where the stack can suspend, and the refusal

`detail::browser::require_suspension()` returns `result<void>`: success where the current
WebAssembly activation can suspend, `error::cannot_suspend` elsewhere (owner decision 7), before anything
else happens. It asks `webcpp_crypto_can_suspend()`, a plain import of `webcrypto.js`, which reads the
bookkeeping of `src/browser/suspension.js`, a JavaScript library of its own (a second
`--js-library`, T12): a library object lives in the module's scope, one per instance of a
MODULARIZE factory, and hooks the runtime through `addOnPostCtor`, which a program's assignment of
`Module`'s hooks, or an `INCOMING_MODULE_JS_API` that leaves them out, cannot replace:

- **Under JSPI**, the library wraps `WebAssembly.promising` and `WebAssembly.Suspending` from its
  start, before the module instantiates, and restores them once the static initializers ran
  (R5), tracking only this module's own exports and imports, so that another module of the page,
  another webcpp::crypto program among them, keeps its own count; it keeps a stack of the running
  activations of the module's promising exports (`main`, and every export of `JSPI_EXPORTS`): a
  promising call pushes its activation and pops it when it returns without suspending; a
  suspending import that returns a promise pops the activation that suspends and pushes it back
  when the promise settles, before WebAssembly resumes; a promising call's promise removes its
  activation when it settles; it also counts the activations suspended in the module's imports.
  The stack can suspend exactly when one activation is running alone and none is suspended (R16):
  never in a static initializer (`__wasm_call_ctors` is not promising), never in a plain export
  called from a JavaScript event (every promising activation is suspended, or there is none),
  never in an export listed in `JSPI_EXPORTS` called while `main` or another export is suspended
  or from JavaScript that a running `main` called, never in a `main_thread_context` handler (an
  ordinary browser callback).
- **Under Asyncify**, it can suspend when nothing sleeps (`Asyncify.currData === null` and
  `Asyncify.state === Asyncify.State.Normal`), the outermost export on Asyncify's export stack is
  `main` or a call through `ccall(..., {async: true})` or a `cwrap` with `async: true` (the
  library counts their calls in flight; during the static initializers the outermost export is
  `__wasm_call_ctors`, refused), and that stack holds one call of an export from JavaScript, the
  `dynCall_*` exports above the outermost call aside (T100).
- **On a worker thread** (pthreads builds) neither holds: a pthread's entry is neither `main` nor
  an export of `JSPI_EXPORTS`, and is not called through `ccall`, so the detector sees no
  activation; the synchronous forms refuse there. The asynchronous ones work with an
  `io_context` constructed and run on that worker: while its run waits, asio suspends the worker
  instead of blocking it (asio's worker poll adapter, `browser/src.hpp`), so the worker's own
  event loop runs and the promise of a WebCrypto call made on the worker settles; a key made on
  the worker is used there (D6). Pinned by `browser_entries_threads` and `browser_keys_threads`
  on the four Emscripten builds, and in asio by `worker_promises` (node) and
  `browser_worker_promises` (Chrome's workers).

The error's message: "webcpp::crypto: this call waits for the browser's WebCrypto, but the
WebAssembly stack cannot suspend here (a static initializer before main, a plain export called from
a JavaScript event, an export called while main or another export is suspended, an export called
from JavaScript that main called, a main_thread_context handler, a worker thread); call it on
main's stack or an export listed for suspension, or call its async_ form". The refusal writes
nothing to the outputs (spans untouched, as a guard's refusal), consumes nothing and calls no
WebCrypto function.

What the detector cannot see (R6; T4, T15, T100), documented in the guide beside asio's
undetectable calls: under JSPI a plain export called synchronously from JavaScript that a running
`main` or export called (the JavaScript frames between make the stack unsuspendable while the
promising activation runs), which gives JSPI's `SuspendError`; under Asyncify a `dynCall_*`
export that JavaScript calls through a function pointer (embind's, a program's) while `main` or
another export runs; and in both variants the window after a call that may suspend returns (a
promising export under JSPI, a `ccall` with `async: true` under Asyncify), until its promise
settles a microtask or two later. A plain export called after `main` returned is refused under
Asyncify (T4).
A third case is refused rather than unseen: under Asyncify a program that links dynamically
(`-sMAIN_MODULE`) finds `main` through `resolveGlobalSymbol`, not `_main`, so no export is known
as `main`'s and a synchronous form refuses (`cannot_suspend`) on `main`'s stack; its asynchronous
forms and an export through `ccall` with `async: true` are unchanged. Under Asyncify an export
called from JavaScript that a running export called (an `EM_ASM`'s, an `EM_JS`'s, a library
function's) is refused too, since Asyncify cannot unwind through that JavaScript: suspension.js
reads Asyncify's stack of exports, which must hold one such call, the `dynCall_*` exports above the
outermost call aside, which the `invoke_*` imports of JavaScript exception handling call. They are
known by name, or in a release build, which minifies the names, through Emscripten's `dynCalls`;
the imports cannot tell, since an optimized build without assertions never instruments them
(review 8 fold 2 N6). A `dynCall_*` export that other JavaScript calls above the outermost call
(embind's, a program's) is not seen. A program without `main` (`--no-entry`) has no `main` to
know, and links with Closure Compiler.

### D6. The keys

Every key is a `CryptoKey` held in the JavaScript table of `webcrypto.js` (a `Map` from a 32-bit
handle, counted from 1, wrapping past 2^32 - 1 and skipping every handle a table still holds,
so that a handle is never given twice while it names something (T21), to an entry
`{key, thread}`); the
engine's state is `{std::uint32_t handle; std::uint32_t thread;}` plus, for a key pair, the public
key's bytes (32 or 65), which every public format and `public_key()` read with no WebCrypto call.

- **Made non-extractable** (owner decision 6): on Ed25519 and X25519 `generate()` calls
  `generateKey` with `extractable = false` for the private key (the public key is always extractable
  in WebCrypto) and reads the public key once with `exportKey("raw")`; on P-256 it draws the scalar
  and imports it as `from_secret` does (R9, owner decision 10); `from_secret(bytes)` checks the
  bytes as the native backends do (`invalid_key_size`, P-256's range, `invalid_secret_key`),
  computes the public key (owner decision 8), writes the key's PKCS#8 with crypto/formats' encoder
  into a `secure::secret` buffer, and imports it with `importKey("pkcs8", ..., extractable =
  false)`; the C++ buffer is wiped by `secure`, the JavaScript copy zeroed when the promise settles.
- **Move-only**, as every key pair and AEAD object of crypto: `move` takes the handle and leaves the
  source empty (every member then `invalid_state`); `reset` (the destructor) deletes the table
  entry. An operation in flight keeps its `CryptoKey` in its JavaScript closure, so destroying the
  C++ object while an asynchronous operation runs is safe: the operation completes, the key is
  collected after it (part A's `async_destroyed` tests apply).
- **Bound to its thread**: a JavaScript object lives in one thread's realm; a key used on another
  pthread than the one that made it gives the new error `error::key_on_another_thread` (D8) before
  any call. A key pair moved to another thread can be moved back.
- **The secret never leaves**: `exports_secret_keys_v<backends::browser>` is false and no engine
  has an `*_export` capability (backend-concepts' D3): `secret()` and the private encodes stop the
  build (D10, D16).

`ciphers::gcm<aesN<backends::browser>>::from_key(key)` imports the AES key the same way
(`importKey("raw", ..., "AES-GCM", false, ["encrypt", "decrypt"])`), its JavaScript copy zeroed.

### D7. The verification policies and the signatures

The policies of crypto/formats (its D9) keep their meaning on the browser, checked in C++ on public
bytes before WebCrypto runs, with no backend:

- **Ed25519's `canonical`**: S below L, A's and R's encodings canonical (y below p), A and R not
  of small order (each encoding compared, over public data, with libsodium's blocklist: the seven
  small-order encodings with the sign bit masked, fourteen with it; T45); a signature that fails is
  `invalid_signature` without a WebCrypto call. WebCrypto then verifies (Chrome does not refuse a
  small-order A; with the checks first, every engine gives crypto's verdict).
- **P-256's `low_s_only`**: S above (n - 1) / 2 is `invalid_signature` before WebCrypto, as on
  every backend; `any_s` is WebCrypto's own verification.
- **P-256's signing** normalizes WebCrypto's `r || s` to low S (`signature.low_s()`, crypto's
  public arithmetic), as sign-unified's ruling makes every ECDSA signature of crypto low S.
  WebCrypto's ECDSA is randomized: a browser signature differs from BearSSL's RFC 6979 one for the
  same key and message, and both verify everywhere; the guide says so.
- **Ed25519's signing** is deterministic: the browser's signature equals libsodium's byte for byte.

### D8. Errors

A settled envelope that failed maps by the operation and the error's `name`:

| Operation | `OperationError` | `NotSupportedError` | `DataError`, `InvalidAccessError` | other |
|---|---|---|---|---|
| `open` | `authentication_failed`, `data` zeroed | `not_supported` | `invalid_input_size` | `backend_failure` |
| `seal` | `backend_failure`, `data` zeroed | `not_supported` | `invalid_input_size` | `backend_failure` |
| `agree` (X25519) | `weak_public_key` (all-zero result) | `not_supported` | `invalid_public_key` | `backend_failure` |
| `agree` (P-256) | `backend_failure` | `not_supported` | `invalid_public_key` | `backend_failure` |
| `verify` | `invalid_signature` | `not_supported` | `DataError`: `invalid_signature` (T51); `InvalidAccessError`: `backend_failure` | `backend_failure` |
| `from_key`, `from_secret`, P-256 `generate` (an import, R9) | `not_supported` (AES-192 in Chrome) | `not_supported` | `invalid_key_size`, `invalid_secret_key` | `backend_failure` |
| Ed25519 and X25519 `generate` (`generateKey`) | `not_supported` | `not_supported` | `backend_failure` | `backend_failure` |
| `sign` | `backend_failure` | `not_supported` | `backend_failure` | `backend_failure` |

A runtime with no `crypto.subtle` (an insecure context, a worker without it) is `not_supported`.
`verify`'s `false` (a valid call whose signature does not verify) is `invalid_signature`, as every
backend's. Two new values of `crypto::error`, the next free ones after hpke's
`message_limit_reached = 21` (22 and 23 unless another queued change takes one first; the plan
reads `error.hpp` at Task 1):

- `cannot_suspend`: D5's refusal;
- `key_on_another_thread`: D6's.

Both have their `message()` text, their rows in the guide's error table and `error_test`'s cases.

### D9. The asynchronous forms on the browser

`detail::browser::async_settle` initiates through `async_initiate`, calls the operation's `start`,
and awaits its promise with `webcpp::asio::browser::async_await(executor, promise, ...)`, whose
completion runs `finish` into the operation's value and completes the handler with
`void(error_code, T)` (or `void(error_code)`), on the handler's associated executor, never inline.
As hash's R73: the executor's context must be an `io_context` (whose bridge `async_await` needs),
checked at compile time for a concrete executor and at run time for a type-erased one
(`errc::invalid_argument`, posted); a `main_thread_context`'s executor is refused there. A
cancellation through the handler's slot (any of `terminal`, `partial`, `total`) completes at once
with `asio::error::operation_aborted` and the outputs zeroed (the foundation's requirement), the
promise left to settle into nothing. The caller's objects and spans stay the caller's until the
completion (the inputs are copied at initiation, but the rule is the family's one rule). An
asynchronous form never suspends the WebAssembly stack, so it runs from any entry that can run an
`io_context`'s handlers, a worker whose `io_context` runs on that worker included (D5).

### D10. Formats on browser keys

crypto/formats' value codecs work on a browser key as its capabilities allow:

- **Public formats** (`raw`, `spki`, `pem(spki)`, the point forms) of a browser key pair's
  `public_key()` and of `p256::basic_public_key<backends::browser>`: computed in C++ from the kept
  public bytes, synchronous, no WebCrypto call; `decode<p256::basic_public_key<backends::browser>>`
  validates the point as on BearSSL (crypto's own check on public data) and keeps the bytes; the
  key is imported into WebCrypto lazily, at its first `verify` or `agree`, and cached in the table.
- **Private decodes** (`decode<K>(formats::pkcs8, ...)`, `pem(pkcs8)`, a key pair's `raw`) are
  `from_secret` under the format's name (formats' R2): on the browser they import, so they suspend
  in the synchronous form (D4) and refuse with `cannot_suspend` where they cannot.
- **Private encodes** (`encode(formats::pkcs8, k)`, `pem(pkcs8)`, a key pair's `raw`, and
  `secret()`) stop the build through D16's trait, whatever the backend whose keys never leave
  it: the private encodes with D16's text, `secret()` with part A's text of its family (T52).

### D16. A backend whose secret keys never leave it: one trait (owner decision 6)

> **Amended on 2026-11-30 by device-backends** (that change's owner decision 3): the trait is
> public, `crypto::exports_secret_keys_v<Backend>` in `<webcpp/crypto/capabilities.hpp>`, one of five
> generated backend traits (`imports_secret_keys_v`, `generates_secret_keys_inside_v`, `key_store_v`,
> `may_need_user_presence_v`; device-backends' D1 to D3); `detail::refuse_secret_key_export` moves to
> `detail/backend_traits.hpp` beside the other refusals. The browser's row: exports false, imports true,
> generates inside false (R9: P-256's scalar is drawn in WebAssembly; true if Q5 is (b)), key store none,
> user presence false. The text below is as approved; read `detail::exports_secret_keys_v` as the public name.

`detail::exports_secret_keys_v<Backend>`, a `bool` variable template generated from
`doc/tables/crypto.json` (a backend row's `"exports_secret_keys"`, `true` unless stated; `false`
for `browser`) into `detail/capabilities.hpp`, so that it needs no backend header, as
`supports_v`. It is the one switch for every call that hands out the bytes of a secret key the
backend holds:

| Call | Where the check is |
|---|---|
| `secret()` of every key pair (Ed25519, X25519, P-256, secp256k1) | the member, first after the guard |
| `crypto::encode` of `formats::pkcs8`, `pem(pkcs8)` and a key pair's `raw` (and the members, and `codecs::encode` with the same formats) | crypto's pair check (formats' D3) and each private value codec's `encode` |
| a conversion that reads the secret key into another key (Ed25519's to X25519 key pair) | the member |
| any later call of that kind (an `async_export`, a key wrap) | its own member, by the same assertion |

Each is a `static_assert(detail::exports_secret_keys_v<Backend>, <text>)` with one text, written
once in `detail::refuse_secret_key_export<Backend>()`: "webcpp::crypto: this backend keeps its
secret keys (exports_secret_keys_v is false for it): secret(), the private formats (pkcs8,
pem(pkcs8), a key pair's raw) and every call that hands out a secret key's bytes are not
available. Generate the key on a backend that exports secret keys and import it with from_secret
where you must keep its secret." The template arguments print the backend's name. As built
(T52): the private encodes have this text; `secret()` and the conversion keep part A's text of
their family ("this backend keeps its keys: no secret key leaves it ..."), which names the call
and the capability it needs; every one stops by the same trait, before the capability. It fires before
backend-concepts' capability assertion (its D9), so a backend that keeps its keys gets this text,
never "missing p256_export". What it does not cover: secrets a call computes for the program (an
agreement's shared secret, HPKE's `export_secret`, a decryption's plaintext), which are outputs,
not the backend's keys; and imports (`from_secret`, the private decodes), which bring a secret in.
`capabilities_test` checks the trait against the engines: a backend whose trait is false has no
engine that satisfies an `*_export` concept, and a shipped backend whose trait is true and that
has an algorithm's `*_import` has its `*_export` (today every native backend does).

### D11. HPKE in the browser

A suite whose backend is `backends::browser` (`hpke::suite<K, D, cipher::aes128_gcm,
backends::browser>`, or `aes256_gcm`, or `export_only`) has every form. Its key encapsulation's
key pairs are browser key pairs (the ephemeral one generated by WebCrypto, the agreement by
`deriveBits`); the labeled HKDF runs in C++ on webcpp::hash's HKDF in pieces (hpke's R1) over the
shared secret, which `agree` returns into WebAssembly memory as on every backend; the context's
AEAD is a browser AES-GCM made by `from_key` (an import). `derive_from_seed` computes the secret
key in C++ (hpke's D3) and imports it (`from_secret`, owner decision 8).

- **Synchronous forms**: hpke's synchronous code, unchanged; each browser step waits (D4).
- **Asynchronous forms**: on a suite whose backends are all synchronous they keep hpke's post; on a
  suite with a browser step they are a composed operation (`asio::async_compose`) that chains the
  steps' asynchronous forms (`async_generate`, `async_agree`, the HKDF inline, `async_from_key`,
  then `async_seal` or `async_open`), one completion at the end, cancellation passed to the step in
  flight, every intermediate secret wiped when the operation ends.
- **ChaCha20-Poly1305** on the browser: `hpke::backends<backends::browser, N>` with a native `N`
  (libsodium, BearSSL, OpenSSL where it builds), which hpke's D7 already allows; `hpke::suite<...,
  cipher::chacha20_poly1305, backends::browser>` stops the build with "WebCrypto has no
  ChaCha20-Poly1305: use hpke::backends<backends::browser, N> with a native N for the cipher".
- hpke's R8 (the asynchronous HPKE refused on an asynchronous backend) is lifted; its test of the
  stand-in's refusal becomes a test of the composed operation on the stand-in (`opaque_async`).
- The CFRG vectors run on the browser through hpke's test seam (`detail::hpke_access::
  begin_sending_with_ephemeral_seed`), whose ephemeral key pair is derived and imported, for every
  supported mode of the suites over X25519 and P-256 with AES-128-GCM, AES-256-GCM and export-only.

### D12. Mixing the browser backend with native ones

A type names its backend; the browser is never a default (part A's R-A4), so a program on
Emscripten writes the browser where it wants it and the native default everywhere else:

```cpp
namespace crypto = webcpp::crypto;
using browser = crypto::backends::browser;

auto identity = crypto::curves::p256::basic_keypair<browser>::generate();          // WebCrypto, never extractable
auto wallet = crypto::curves::secp256k1::keypair::from_secret(seed);                // libsecp256k1, native
auto channel = crypto::ciphers::chacha20_poly1305<>::from_key(session_key);         // libsodium's or BearSSL's
auto web_aead = crypto::ciphers::gcm<crypto::ciphers::aes256<browser>>::from_key(k); // WebCrypto
```

- **Public keys cross freely as bytes**: `encode(formats::raw, browser_key_pair.public_key())`
  decodes into a native public key and the other way; a browser signature verifies on BearSSL and
  a BearSSL signature on the browser.
- **Key pairs never cross**: there is no conversion between `basic_keypair<browser>` and a native
  key pair (the browser's cannot export, owner decision 6); a native key pair's secret may be imported into a
  browser one with `from_secret(native.secret())`, a decision the program makes in plain sight.
- **Agreement across backends**: `agree` takes the peer's public key of the same curve on its own
  backend type; `p256::basic_keypair<browser>::agree(p256::basic_public_key<browser>)`, the
  peer's bytes decoded into that type.
- **What WebCrypto lacks** is named by its type's backend: secp256k1, ChaCha20-Poly1305 and its
  forms, the boxes and the sealed box, kx, raw ChaCha20, Ed25519ph, prehashed ECDSA and the raw AES
  block have no browser form and keep their native backends; naming the browser for them stops
  the build with a message naming the native backends.
- **Builds**: the program's Jamfile names `/webcpp/crypto//browser` beside the native defaults it
  uses; a program that never names the browser links nothing of it.

The guide's browser chapter has this table and an example, `example/browser_and_native.cpp`.

### D13. Cobalt

The example `example/async_cobalt.cpp` (also on the guide's page) and the test
`test/async_cobalt_test.cpp`:

```cpp
// exe app : app.cpp /webcpp/crypto//crypto /webcpp/crypto//p256-default /webcpp/cobalt//cobalt
//         [ /webcpp/crypto//browser on emscripten ] ;
namespace cobalt = boost::cobalt;
namespace crypto = webcpp::crypto;
#if defined(__EMSCRIPTEN__)
using backend = crypto::backends::browser;          // the browser's WebCrypto
#else
using backend = crypto::default_backend_t<crypto::families::p256>;
#endif
using keypair = crypto::curves::p256::basic_keypair<backend>;

std::array<std::uint8_t, 5> const message{'h', 'e', 'l', 'l', 'o'};

// Errors as values: cobalt::as_result gives a boost::system::result of each completion.
cobalt::promise<boost::system::result<void>> sign_and_verify(cobalt::executor executor) {
    auto key = co_await cobalt::as_result(crypto::async_generate<keypair>(executor, cobalt::use_op));
    if (!key) co_return key.error();
    auto signature = co_await cobalt::as_result(
        key->async_sign(executor, crypto::signing_schemes::ecdsa_sha256, message, cobalt::use_op));
    if (!signature) co_return signature.error();
    auto public_key = key->public_key();
    co_return co_await cobalt::as_result(crypto::async_verify(
        executor, crypto::signing_schemes::ecdsa_sha256, crypto::verification_policies::low_s_only,
        *signature, message, *public_key, cobalt::use_op));
}

#if defined(__cpp_exceptions)
// Errors as exceptions: use_op throws boost::system::system_error.
cobalt::promise<void> sign_and_verify_or_throw(cobalt::executor executor) {
    auto key = co_await crypto::async_generate<keypair>(executor, cobalt::use_op);
    auto signature = co_await key.async_sign(executor, crypto::signing_schemes::ecdsa_sha256,
                                             message, cobalt::use_op);
    co_await crypto::async_verify(executor, crypto::signing_schemes::ecdsa_sha256,
                                  crypto::verification_policies::low_s_only, signature, message,
                                  key.public_key().value(), cobalt::use_op);
}
#endif

cobalt::main co_main(int, char*[]) {
    auto executor = co_await cobalt::this_coro::executor;
    auto verified = co_await sign_and_verify(executor);
#if defined(__cpp_exceptions)
    co_await sign_and_verify_or_throw(executor);
#endif
    co_return verified ? 0 : 1;
}
```

It runs natively (the native default), on Emscripten under JSPI and Asyncify (the browser), and on
wasip2 and wasip3 (the native default, Cobalt on WASI), each with exceptions on and off: without
exceptions only the `as_result` half is compiled, and the build where Cobalt's `co_main` has no
no-exceptions support (MSVC, Cobalt's `native-main-supported` condition) is not built, as
Cobalt's own tests do. The test checks every completion's error and value, an error path
(a verification of a changed message, `invalid_signature` through `as_result` and as a
`system_error` with exceptions), and a cancellation through Cobalt's `race` on the browser. No API
changes: the executor stays the first argument; the test, the example and their Jamfile lines name
only `/webcpp/cobalt//cobalt`.

**The guide's paragraph** (in the browser chapter and in the asynchronous chapter): "In the
browser, write asynchronous code with Cobalt. A `co_await` of an `async_` function reads as the
synchronous call it replaces, keeps the page's event loop and the program's other coroutines
running while WebCrypto works, and reports errors as exceptions (`cobalt::use_op`) or as values
(`cobalt::as_result`). The synchronous forms also work on the browser backend, by suspending the
whole WebAssembly stack until the browser answers: simpler where nothing else must run meanwhile,
and refused where the stack cannot suspend."

### D14. The capability table and the concepts

`doc/tables/crypto.json` gains the backend `browser` (targets: `emscripten`; asynchronous: true;
`exports_secret_keys`: false, D16;
its Jamfile line; its fixes) and its cells, each with its capabilities (backend-concepts' one cell
per capability): `gcm` (128 and 256 present; 192 present, `runtime`), `ed25519` (import, generate,
public, signing, verifying; `runtime`), `x25519` (import, generate, public, agreement; `runtime`),
`p256` (import, public, its points (`p256_point`, which BearSSL checks and decompresses, T69,
T82), ECDSA signing and verifying of the message alone, ECDH; no generate,
owner decision 10; no digest forms, `p256_ecdsa_signing` and `p256_ecdsa_verifying`, T68); no export cell
anywhere (owner decision 6);
the asynchronous operations (`async_gcm`, `async_ed25519`, `async_x25519`, `async_p256`) gain the
browser; HPKE has no family (hpke's B9). The generator writes `supports_v`,
`supports_capability_v`, `detail::shipped_backends` (with the browser on Emscripten), the
refusals and the pages; `capabilities_test` checks the browser's cells against its engines in both
directions on the Emscripten lanes. The table's `runtime` cells are tested in node with the
algorithm removed from `crypto.subtle` (`not_supported` before a key byte is read).

### D15. Tests and lanes

- **The ordinary Emscripten lane (node, JSPI)**: every browser test, with exceptions on and off
  (`crypto-run`): `browser_gcm`, `browser_ed25519`, `browser_x25519`, `browser_p256`, each the four
  forms against the native backend's results (deterministic algorithms byte for byte; ECDSA and
  agreements by cross-verification and equal shared secrets), Wycheproof's AES-GCM, Ed25519, X25519,
  ECDSA P-256 P1363 and ECDH files on the browser; `browser_errors` (D8's table, the run-time
  cells with an algorithm removed, `cannot_suspend` in a plain export called from a timer and in a
  `main_thread_context` handler in a pthreads build, `key_on_another_thread`, the executor
  refusal); `browser_keys` (lifetime: a key destroyed during an asynchronous operation, a moved
  key, the table empty at the end); `browser_formats` (D10); `browser_hpke` (D11);
  `async_cobalt` (D13).
- **The message test of the static initializer** (owner decision 2), `browser_static_initializer`:
  a static object whose constructor calls `p256::basic_keypair<backends::browser>::generate()`;
  the program checks in `main` that the result was `error::cannot_suspend` and that its
  `message()` is D5's text, and prints it; its `.expected` pins the line. Built in the four builds
  (JSPI, Asyncify, each with exceptions on and off).
- **Compile-time message tests** (`webcpp.compile-diagnostic`): `secret()` and `encode(pkcs8)` on a
  browser key pair (D10), the browser header off Emscripten (D1), GCM's incremental open on the
  browser (D2), HPKE's ChaCha20-Poly1305 on the browser (D11), an `async_` form with a non-`io_context`
  concrete executor (D9); each with its `crypto.json` `fixes` entry.
- **The own lane `asyncify`**: every browser test and the Cobalt test under
  `webcpp-suspend=asyncify`, exceptions on and off; and `browser_asyncify_stack`, which reads the
  bytes the deepest synchronous browser call's unwind wrote in debug and release and fails above
  half of the 8192-byte stack (asio's `asyncify_stack` model).
- **The own lane `browser`** (headless Chrome, webrtc's model): `browser_oracle`, every algorithm
  of D2 on the browser against every native backend that has it, on the vectors and on 200 seeded
  random inputs each, in both variants and with exceptions on and off, through `run.mjs`; the
  foundation's task 4.4.
- **Sizes** (release only): `webcpp.size-table` of `example/async_cobalt` and
  `example/browser_and_native`, JSPI against Asyncify, on the page.
- **Native lanes**: the Cobalt test and every changed header (async.hpp, the curves, HPKE) on
  native clang, gcc 15, wasip2, wasip3 and MSVC's essential set; no new guarded native function,
  so arm64's timing set runs only on the final head as the delivery does.

## Rulings

Each says what was ruled, why, and the cost if the ruling is wrong.

- **R1. One implementation per operation is its JavaScript function and its `finish`; the
  synchronous and asynchronous forms differ only in how they wait** (D3) - why: sign-unified's
  "four forms, one implementation", and the browser's work is the promise - cost if wrong: none
  for callers; two code paths per operation if a later engine needs them.
- **R2. crypto's WebCrypto calls are an Emscripten JS library with settled envelopes, not
  `emscripten::val` chains** (Approach E) - why: no JavaScript exception may cross C++ frames
  (the anti-goal; a synchronous `DataError` or `TypeError` would skip every destructor, the
  timing guard's and the wiping ones included), and the secret's JavaScript copies are counted -
  cost if wrong: hash's style differs from crypto's; `async_await` still takes the promise as an
  `emscripten::val`, the one embind use.
- **R3. The browser's asynchronous forms require an `io_context` executor**, as hash's R73 - why:
  `async_await` registers with the bridge service of the executor's context - cost if wrong: a
  program on another execution context posts to an `io_context` first.
- **R4. The suspension detector lives in crypto (`detail/browser/suspension.hpp` and
  `src/browser/suspension.js`)**, not in webcpp::asio - why: part A's precedent (R-A5: crypto and
  hash each keep a port of the heavy state until a third library needs it) and no change to asio's
  public API in this change; the detector has nothing crypto-specific - cost if wrong: one move
  into `webcpp::asio::browser` when hash (owner decision 9) or asio's run family wants it, crypto's call site
  changing one name.
- **R5. The detector's library patches `WebAssembly.promising` and `WebAssembly.Suspending` only
  until its module's static initializers ran**, tracking its own module's exports and imports
  alone, and restores them after (nesting-safe with other modules' wrappers, T12, T13) - why: the bookkeeping must count this module's
  activations, not another module's on the same page - cost if wrong: if a future Emscripten
  instantiates lazily, the detector refuses everywhere and its tests fail first (the spike's
  table is rerun by `browser_errors` on every Emscripten lane).
- **R6. The cases the detector cannot see are documented, not guarded** (D5; three since T15 and
  T100) - why: none has a JavaScript-visible marker short of patching Emscripten's runtime, and
  asio documents its own undetectable calls the same way - cost if wrong: a program in one of them gets JSPI's
  `SuspendError` or an Asyncify unwind through JavaScript; the guide names them, and the refusal
  on `main`'s stack of a program that links dynamically under Asyncify (D5).
- **R7. `require_suspension` runs first, before any check of the inputs** - why: a refusal that
  depends on where the call is made must not depend on what the call holds, and a test can then
  pin it with any input - cost if wrong: none.
- **R8. Public keys of the browser are kept in C++ and imported into WebCrypto lazily** (D10) -
  why: the formats are synchronous and backend-free on public data, and a key received only to be
  printed or compared never needs WebCrypto - cost if wrong: a first `verify` costs one import
  more; the import is cached in the table.
- **R9 (owner decision 10). A P-256 browser key pair holds two `CryptoKey`s, one imported for ECDSA and one for
  ECDH, from the same scalar** - why: WebCrypto binds a key to one algorithm (`ECDSA` or `ECDH`),
  a non-extractable key cannot be imported again, and crypto's P-256 key pair both signs and
  agrees (foundation increment 3; `signing_keypair` and `agreement_keypair`); so `generate()` on
  P-256 draws the scalar with `random_device` (the browser's `getRandomValues` on Emscripten),
  imports it twice and wipes it, and `from_secret` imports twice - cost if wrong: the alternative,
  WebCrypto's own `generateKey`, gives a key of one use, so the key pair would be split by use
  (a signing-only and an agreement-only type), a change of the type's contract; Ed25519 and
  X25519 have one use each and keep `generateKey`.
- **R10. A browser key is bound to the thread that made it, with its own error** (D6) - why: a
  JavaScript object cannot cross a realm, and `invalid_state` would hide why - cost if wrong: one
  error value.
- **R11. Every refusal text that said "backends::browser is asynchronous: call async_<name>"
  goes; the refusals of the constructions WebCrypto lacks keep their texts, which name a native
  backend for both forms** - why: the synchronous forms now work (owner decision 2) - cost if
  wrong: none.
- **R12. The Cobalt example and test select the browser on Emscripten and the native default
  elsewhere, with one source** (D13) - why: owner decision 3 asks for Emscripten, native and WASI
  with one example, and the browser is never a default - cost if wrong: two examples instead of one
  with a preprocessor branch.
- **R13. The browser lane's oracle (foundation's task 4.4) is in this change, not a later one** -
  why: the backend is the oracle's subject and the lane's infrastructure (variants, drive, Chrome)
  exists in webrtc - cost if wrong: one task less here.
- **R14. AES-192-GCM on the browser is a run-time cell** (`not_supported` in Chrome) - why: the
  foundation's D13 names it so, and Firefox, Safari and node have it - cost if wrong: none.
- **R15. The trait lives in the generated table, not in the backend's header** (D16) - why: a
  refusal must speak where only the family header and the backend's tag are visible, as
  `supports_v` does, and one row in `crypto.json` is the whole cost of a new backend that keeps its
  keys - cost if wrong: the trait moves beside each backend tag, one line each.
- **R16. Under JSPI the stack cannot suspend while another activation of the module is suspended**
  (D5; coordinator ruling on the Task 8 fold) - why: the module's activations share one C stack
  in linear memory, which JSPI does not switch; an export listed in `JSPI_EXPORTS` that suspended
  above a suspended `main` had its frames overwritten once `main` resumed first and unwound
  (`browser_entries` crashed in a `result`'s destructor; a 30-line program without webcpp lost
  every byte of the export's frame), and Asyncify, which runs one suspension at a time, already
  refused there; for the same reason it cannot suspend in an export called synchronously from
  JavaScript that a running `main` called, whose suspension returns its promise to that
  JavaScript and lets `main` go on over its frames. asio's run family refuses the same cases
  (asio's `suspended_entry`) - cost if wrong: an export listed for suspension works only while `main` does not
  wait, which `main` returning or an `async_` form avoids.

## Amendments to earlier changes

Written into those changes' texts by this change's commit, each marked "Amended on 2026-11-30 by
browser-backend":

- **foundation** D13 and its requirements "Backend browser: WebCrypto on Emscripten" and "Library:
  every call is synchronous": the browser backend has synchronous forms, which suspend; the
  synchronous API calls WebCrypto on the browser backend only, never on another; the list of
  WebCrypto algorithms is crypto's (each further algorithm joins with its own change). This
  change's spec modifies the two requirements.
- **backend-concepts** D6: an asynchronous backend may implement the synchronous concepts by
  waiting (the browser does); the public synchronous forms refuse only where its engine lacks them.
- **formats** D7 and its task 2.9: the private decodes are imports and work on the browser
  (suspending); only the private encodes and `secret()` are refused, by the trait
  `detail::exports_secret_keys_v<Backend>` (D16), whatever the backend: the encodes with D16's
  text, `secret()` with part A's text of its family (T52).
- **hpke** R8: lifted (D11).

## Before and after

```cpp
// Before (the foundation's plan): the browser has no synchronous member.
auto key = crypto::curves::p256::basic_keypair<crypto::backends::browser>::generate();
// error: backends::browser is asynchronous: call async_generate

// After: the synchronous form waits for WebCrypto (on main's stack), the asynchronous one awaits.
auto key = crypto::curves::p256::basic_keypair<crypto::backends::browser>::generate();   // result<keypair>
auto signature = key->sign(crypto::signing_schemes::ecdsa_sha256, message);
co_await key->async_sign(executor, crypto::signing_schemes::ecdsa_sha256, message, cobalt::use_op);

// A static initializer cannot wait: an error, not a trap.
static auto const early = crypto::curves::ed25519::basic_keypair<crypto::backends::browser>::generate();
// early.error() == crypto::error::cannot_suspend

// The secret never leaves the browser.
auto pkcs8 = crypto::encode(crypto::formats::pkcs8, *key);
// error: this backend keeps its secret keys (exports_secret_keys_v is false for it) ...
```

## Risks / Trade-offs

- **The detector rests on Emscripten's instantiation and on JSPI's shape** (R5, R6): an
  Emscripten or engine change could break it. Mitigation: `browser_errors` reruns the spike's
  table (static initializer, plain export during and after `main`'s suspension, a listed export, a
  `main_thread_context` handler) on every Emscripten lane, both variants; the superproject pins
  Emscripten.
- **Waiting blocks the program**: a synchronous browser call in an `io_context` handler stops the
  context's other handlers until WebCrypto answers (milliseconds for a key generation). The guide
  recommends Cobalt and the asynchronous forms (D13).
- **Asyncify's size and stack**: every function on a path to `webcpp_crypto_wait` is instrumented;
  the sizes lane measures JSPI against Asyncify in release, and `browser_asyncify_stack` the
  deepest unwind.
- **The secret in JavaScript**: an imported key's bytes pass through one `Uint8Array`, zeroed when
  the import settles; WebCrypto's own copies are the browser's, beyond any program's reach; the
  guide says so.
- **Browser differences**: Chrome's missing small-order check (handled by D7), AES-192 (R14), older
  engines without Ed25519 or X25519 (`not_supported`), ECDSA's randomness (documented).
- **P-256 generation in C++** (R9) uses crypto's `random_device` (the browser's
  `getRandomValues` on Emscripten) rather than WebCrypto's generator: the same source, but not the
  browser's own key generation; the cost line says what the alternative is.

## Migration Plan

After crypto/backend-concepts merges (and hpke and primitives before it), on branches
`crypto/browser-backend` of webcpporg/crypto and the superproject and this change's branch of
webcpporg/proposals; the stream merges under the owner's standing instruction, one CI at the end.
The amendments of foundation, backend-concepts, formats and hpke land with this proposal. After it:
the owner's review pause, then webcpp::trystero's phase 2, which may move its page's identity to a
browser P-256 key pair (its choice). The hash change of owner decision 9 follows as its own stream.
