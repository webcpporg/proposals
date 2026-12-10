## Why

webcpp::crypto has no WebCrypto backend: on Emscripten every algorithm runs C code compiled to
WebAssembly (libsodium, BearSSL, libsecp256k1), and `detail::asynchronous_backend_v` is false for
every backend. A web page that wants the browser's own implementation (keys the page's script
can never read, the browser's constant-time code, no WebAssembly for the curve arithmetic) has
no way to ask for it. The foundation planned `backends::browser` as its increment 4; part A
(crypto#14, 2026-11-22) built the asynchronous family over the native backends and left the seam
`detail::async_engine` for this part; crypto/backend-concepts gives every capability a concept
and the opaque key a shape. This change, part B, fills the seam.

On 2026-11-23 the owner decided its shape: the backend is WebCrypto's `crypto.subtle` with keys
held as opaque `CryptoKey` objects; its synchronous forms do not refuse, as the foundation
planned, but suspend the WebAssembly stack until WebCrypto's promise settles, through
webcpp-suspend (JSPI by default, Asyncify as the fallback, both already in the build), and
refuse with a clear error where the stack cannot suspend; Cobalt is the recommended way to write
readable asynchronous code in the browser, shown by an example and a test; HPKE's browser forms
are part of it; the algorithms WebCrypto lacks stay on the native backends beside it.

## What Changes

- **`backends::browser`** (`<webcpp/crypto/backends/browser.hpp>`, Emscripten only, the Jamfile
  line `/webcpp/crypto//browser`): AES-128-GCM and AES-256-GCM, Ed25519 (`eddsa`), X25519, and
  P-256's ECDSA with SHA-256 and ECDH, over `crypto.subtle`, every key a non-extractable
  `CryptoKey` held in a JavaScript table and named in C++ by a handle; Ed25519 and X25519 decided
  at run time (`not_supported` where a browser lacks them).
- **Every form of every operation works on it**: the four mirrored forms of crypto/sign-unified
  (member and free, synchronous and asynchronous). The asynchronous forms await WebCrypto's
  promise through `webcpp::asio::browser::async_await` and complete on the handler's executor;
  the synchronous forms suspend the WebAssembly stack until the promise settles, under JSPI and
  under Asyncify. One implementation per operation: a JavaScript function that returns one
  promise, settled into a value, which the synchronous form waits for and the asynchronous form
  awaits.
- **Where the stack cannot suspend, the synchronous forms refuse** with the new error
  `crypto::error::cannot_suspend`, before any WebCrypto call, whose message names the three
  entries that cannot suspend (a static initializer before `main`, a plain export called from a
  JavaScript event, a `browser::main_thread_context` handler) and the fix (call it on `main`'s
  stack or an export listed for suspension, or call its `async_` form). A message test pins the
  static initializer's case, under JSPI and Asyncify, with exceptions on and off.
- **The keys never leave WebCrypto** (non-extractable only, owner decision of 2026-11-30):
  `generate()` is WebCrypto's `generateKey` (P-256 imports a scalar drawn in C++); `from_secret`
  and the private formats' `decode` import the secret once (`importKey`, its JavaScript copy
  zeroed) and keep the public key in C++; the public formats work as on every backend.
- **A backend that keeps its secret keys is one trait**, `detail::exports_secret_keys_v<Backend>`
  (true for every native backend, false for the browser), generated from the capability table:
  `secret()`, the private encodes (`pkcs8`, `pem(pkcs8)`, a key pair's `raw`) and every call that
  hands out a secret key's bytes refuse at compile time on a backend whose trait is false, so a
  later such backend (PKCS#11, the Secure Enclave, a TPM) only declares it. (Amended on 2026-11-30 by
  device-backends: the trait is public, one of five backend traits, and those backends follow this
  change.)
- **The verification policies keep their meaning**: Ed25519's `canonical` and P-256's
  `low_s_only` are checked in C++ on the public bytes before WebCrypto verifies; P-256's
  signatures are normalized to low S as on every backend.
- **HPKE in the browser**: a suite whose key encapsulation and cipher are on `backends::browser`
  (or `hpke::backends<backends::browser, N>` for ChaCha20-Poly1305 on a native `N`) runs every
  form, the asynchronous ones composed from the browser's asynchronous steps; hpke's ruling R8
  (no asynchronous HPKE on the browser) is lifted.
- **Mixing backends**: what WebCrypto lacks (secp256k1, ChaCha20-Poly1305 and its forms, the
  boxes, raw ChaCha20, Ed25519ph, a prehashed ECDSA, the raw AES block) keeps its native backend
  in the same program; a type names its backend, public keys cross backends as bytes, key pairs
  never do.
- **Cobalt**: `example/async_cobalt.cpp` and `test/async_cobalt_test.cpp` `co_await` crypto's
  `async_*` with `cobalt::use_op`, errors through exceptions and through `cobalt::as_result`,
  natively, on Emscripten under JSPI and Asyncify, and on wasip2 and wasip3, with exceptions on and
  off; the guide recommends Cobalt for readable asynchronous code in the browser. No API changes:
  the executor stays explicit.
- **Lanes**: crypto gains the own lanes `browser` (headless Chrome, every algorithm against the
  native backends that have it) and `asyncify` (every browser test under Asyncify); node's
  WebCrypto runs the ordinary Emscripten lane under JSPI.
- **Earlier changes amended**: the foundation's "no synchronous member on the browser" and "the
  synchronous API never calls WebCrypto", crypto/backend-concepts' D6 ("an asynchronous backend
  implements none of the synchronous concepts") and crypto/formats' D7 ("the private formats not
  specialized for an asynchronous backend") change as this design says; their texts carry the
  amendment.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `crypto`: the browser's WebCrypto is a backend with every form of its operations, the
  synchronous forms suspending where the stack can and refusing where it cannot; its keys never
  leave it; HPKE runs on it; Cobalt is the documented way to write the asynchronous forms.

## Impact

- **Kind:** a wrapper (`"port-of": null`), as the genesis.
- **Breaking:** no for native programs; on Emscripten a program that named `backends::browser`
  could not before. The refusal texts "backends::browser is asynchronous: call async_<name>" go.
- **Order:** after crypto/backend-concepts, whose concepts it implements (design "What this
  change assumes"), and after hpke and primitives; before the owner's review pause and
  webcpp::trystero's phase 2.
- **Implementation:** webcpporg/crypto (`backends/browser.hpp`, `detail/browser/*.hpp`,
  `src/browser/*.js`, `async.hpp`, the curves', AES-GCM's and HPKE's headers, `build.jam`,
  `doc/tables/crypto.json` and its generated files, tests, the `browser` and `asyncify` lanes,
  examples, the guide), the superproject (the gitlink, `CODING-GUIDELINES.md`'s crypto state, the
  crypto fixtures); no other library changes.
- **Status:** delivered on 2026-12-10 (`reference/STATUS.md`); the owner answered every open question on 2026-11-30 (design, owner decisions 6 to 10); the plan is
  in `reference/plan.md`.
