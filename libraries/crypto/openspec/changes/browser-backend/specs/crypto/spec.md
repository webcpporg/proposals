## ADDED Requirements

### Requirement: Browser: one implementation per operation, every form
On `backends::browser` each operation SHALL be one JavaScript function of crypto's Emscripten JS library that copies its inputs out of WebAssembly memory at the call and returns one promise that always fulfils with an envelope (the result, or the name of the error WebCrypto gave, a synchronous throw included), and one C++ step that copies a settled envelope into the outputs and maps its error; the synchronous form MUST wait for that promise by suspension and the asynchronous form MUST await it through `webcpp::asio::browser::async_await`, with the same guards, checks, outputs and errors. No JavaScript exception MUST cross a C++ frame, and every JavaScript buffer that held a secret (a key to import, a plaintext, a shared secret) MUST be zeroed when its promise settles. The asynchronous forms MUST take an executor whose context is an `io_context` (refused at compile time for a concrete executor and with `errc::invalid_argument`, posted, for a type-erased one), complete on the handler's associated executor and never inside the initiating call, and complete at once with `asio::error::operation_aborted` and the outputs zeroed when cancelled.

#### Scenario: Four forms, one answer
- **WHEN** an Ed25519 key pair on `backends::browser`, imported from RFC 8032's first test seed, signs RFC 8032's first message through the member, the free function, the asynchronous member and the asynchronous free function
- **THEN** the four signatures are RFC 8032's, byte for byte, and libsodium's

#### Scenario: A cancelled asynchronous seal
- **WHEN** `async_seal` on a browser AES-256-GCM object is cancelled through its handler's slot before the promise settles
- **THEN** it completes at once with `operation_aborted`, `data` and the tag zeroed, and the late settlement changes nothing

#### Scenario: A main_thread_context executor
- **WHEN** a program passes a `browser::main_thread_context`'s executor to `async_sign` on a browser key pair
- **THEN** compilation stops with a message saying the browser's asynchronous calls need an `io_context`'s executor

### Requirement: Browser: synchronous forms suspend where the stack can, and refuse where it cannot
Every synchronous form on `backends::browser` SHALL first ask whether the current WebAssembly activation can suspend and, where it can, wait for WebCrypto's promise by suspending the stack, under JSPI and under Asyncify (`webcpp-suspend`), returning the operation's result when the promise settles. The stack can suspend on `main`'s stack after the static initializers, and on an export listed for suspension (`-sJSPI_EXPORTS`, `ccall(..., {async: true})`) while no other call of the module is suspended. Where it cannot (a static initializer before `main`, a plain export called from a JavaScript event, an export called while `main` or another export is suspended, an export called from JavaScript that `main` called, a `browser::main_thread_context` handler, a worker thread), the call MUST return `crypto::error::cannot_suspend` before any check of its inputs and any WebCrypto call, its outputs untouched, and that error's `message()` MUST name those entries and the fix (call it on `main`'s stack or an export listed for suspension, or call its `async_` form). The three cases the detector cannot see (under JSPI, a plain export called synchronously from JavaScript that a running `main` or export called; under Asyncify, a function JavaScript calls through a function pointer, embind's or a `dynCall`, while `main` or another export runs; in both variants, the window after a call that may suspend returns, until its promise settles) MUST be documented in the guide; a plain export called after `main` returned is refused under Asyncify.

#### Scenario: A static initializer
- **WHEN** a program's static object calls `curves::p256::basic_keypair<backends::browser>::generate()` in its constructor, and `main` prints the error's `message()`, built under JSPI and under Asyncify, each with exceptions on and off
- **THEN** the result is `error::cannot_suspend`, `main` runs, and the printed line equals the pinned text in all four builds

#### Scenario: A plain export called from a timer
- **WHEN** `main` suspends in an `io_context`'s `run` and a `setTimeout` callback calls a plain export that calls `sign` on a browser key pair, then an export listed in `JSPI_EXPORTS` that does the same, and after `main` returned the listed export again
- **THEN** both calls while `main` is suspended return `error::cannot_suspend` (the listed one too, since `main` would resume and unwind over its frames on the one C stack), and the listed export's call after `main` signs

#### Scenario: Waiting inside a handler
- **WHEN** an `io_context` handler run on `main`'s stack calls the synchronous `open` of a browser AES-GCM object while a timer of the same context is due
- **THEN** `open` returns the plaintext, and the timer's handler runs after it

### Requirement: Browser: keys that never leave WebCrypto
Every key of `backends::browser` SHALL be a non-extractable `CryptoKey` held in a JavaScript table and named in C++ by a handle, with the key pair's public key kept in C++. Ed25519's and X25519's `generate()` MUST use WebCrypto's `generateKey`; P-256's MUST draw the scalar with `random_device` and import it as `from_secret` does; `from_secret`, `from_key` and the private formats' decodes MUST import the secret once (`importKey`, its JavaScript copy zeroed), the public key of an imported key pair computed by the family's native default backend. A P-256 key pair MUST hold one key for ECDSA and one for ECDH, so that it signs and agrees. Key pairs and AEAD objects MUST be move-only; destruction MUST delete the table entry, and an operation in flight MUST keep its key until it completes. A key used on another thread than the one that made it MUST return `crypto::error::key_on_another_thread` before any call. No browser key MUST be extractable, and `detail::exports_secret_keys_v<backends::browser>` MUST be false. The public formats of a browser key MUST be computed in C++ from the kept public bytes with no WebCrypto call.

#### Scenario: The secret stays in the browser
- **WHEN** a program calls `secret()` on `curves::x25519::basic_keypair<backends::browser>`, or `crypto::encode(crypto::formats::pkcs8, key_pair)` on a P-256 browser key pair
- **THEN** compilation stops with the message that this backend keeps its keys, the compiler's instantiation note naming `backends::browser`

#### Scenario: A key destroyed while it signs
- **WHEN** a browser Ed25519 key pair is destroyed after `async_sign` is initiated and before it completes
- **THEN** the signature is right, and the key table is empty once the `io_context` has run

#### Scenario: A PKCS#8 imported into the browser
- **WHEN** the PKCS#8 of a P-256 key pair written by BearSSL's key pair is decoded into `curves::p256::basic_keypair<backends::browser>` on `main`'s stack, and both sign the same message
- **THEN** each signature verifies under the other's public key, and the two public keys' `raw` encodings are equal

### Requirement: Backends: a trait for secret keys that never leave
`detail::exports_secret_keys_v<Backend>` (public as `crypto::exports_secret_keys_v` since crypto/device-backends, amended on 2026-11-30, one of its five backend traits) SHALL be generated from the capability table, needing no backend header, true for every native backend and false for `backends::browser`. Every call that hands out the bytes of a secret key a backend holds (`secret()` of every key pair, the encodes of `formats::pkcs8`, `pem(pkcs8)` and a key pair's `raw` through `crypto::encode`, the members and `codecs::encode`, a conversion that reads the secret key into another key, and any later call of that kind) MUST stop the build on a backend whose trait is false, before any capability assertion, with the trait's text: one text for the private encodes, and for `secret()` and a conversion that reads the secret key the text of their family, which names the call and its capability; the compiler's instantiation note names the backend, which a C++20 `static_assert` text cannot. Imports, agreements' shared secrets, decryptions and HPKE's exported secrets MUST NOT be refused by it. A backend whose trait is false MUST have no engine that satisfies an `*_export` concept, checked by `capabilities_test`.

#### Scenario: A backend that declares false
- **WHEN** the test-only opaque backend (outside the table) declares the trait false in its test header and its key pair's `secret()`, `encode(formats::pkcs8, ...)` and `encode(formats::raw, ...)` are compiled
- **THEN** each stops with the trait's text, the instantiation note naming that backend, with no change to any curve or formats header

### Requirement: Browser: verification policies and signatures keep their meaning
On `backends::browser`, Ed25519's `canonical` policy SHALL be checked in C++ on the public bytes before WebCrypto verifies (S below L, canonical encodings of R and A, A not of small order), and P-256's `low_s_only` SHALL refuse an S above (n - 1) / 2 before WebCrypto verifies; a failed check MUST be `invalid_signature` with no WebCrypto call. P-256's signatures MUST be normalized to low S. Ed25519's signatures MUST equal libsodium's for the same key and message; P-256's, randomized by WebCrypto, MUST verify on every backend.

#### Scenario: A small-order Ed25519 key in Chrome
- **WHEN** the twelve cases of the Ed25519 edge-case suite crypto runs natively are verified under `canonical` on the browser, in node and in headless Chrome
- **THEN** every verdict is libsodium's strict one

#### Scenario: A low-S browser signature
- **WHEN** a P-256 browser key pair signs 200 random messages
- **THEN** every signature's `is_low_s()` is true and each verifies on BearSSL under `low_s_only`

### Requirement: Browser: HPKE
An HPKE suite whose key encapsulation and cipher run on `backends::browser` (`hpke::suite<K, D, C, backends::browser>` for AES-128-GCM, AES-256-GCM or export-only, or `hpke::backends<backends::browser, N>` with a native `N` for any cipher) SHALL offer every form of hpke's operations: the synchronous ones waiting at each browser step, and the asynchronous ones as one composed operation over the steps' asynchronous forms, completing once, passing a cancellation to the step in flight, completing with `operation_aborted` on a cancellation that arrives between steps (whether or not the step in flight honoured it), and wiping and freeing its state, every intermediate secret in it, before its handler runs. A suite whose cipher backend is `backends::browser` with ChaCha20-Poly1305 (`hpke::suite<K, D, cipher::chacha20_poly1305, backends::browser>`, or `hpke::backends<X, backends::browser>`) MUST stop the build with a message naming `hpke::backends<backends::browser, N>`. A context MUST NOT be moved, nor have another context moved or assigned into it, while its own asynchronous message is in flight: a debug build asserts; with assertions off, a source in flight leaves the context moved to empty and completes its message, and a context in flight that is assigned over is left unchanged, as is the source.

#### Scenario: The CFRG vectors on the browser
- **WHEN** the CFRG entries of DHKEM(X25519, HKDF-SHA256) and DHKEM(P-256, HKDF-SHA256) with AES-128-GCM, AES-256-GCM and export-only, every mode, run on the browser through the test seam's derived ephemeral key, synchronously and asynchronously
- **THEN** every encapsulated key, ciphertext and exported secret is the file's

### Requirement: Browser: native backends beside it
A program on Emscripten SHALL be able to use `backends::browser` for some types and native backends for others in one program: a type names its backend and the browser is never a default; a public key MUST cross backends through its bytes; no conversion between a browser key pair and a native key pair MUST exist; and an algorithm WebCrypto lacks (secp256k1, ChaCha20-Poly1305 and its forms, the boxes, the sealed box, kx, raw ChaCha20, Ed25519ph, a prehashed ECDSA, the raw AES block) named with `backends::browser` MUST stop the build with a message naming the native backends that have it, for the synchronous and the asynchronous forms alike.

#### Scenario: A page with both
- **WHEN** `example/browser_and_native.cpp` signs with a browser P-256 key pair and a native secp256k1 key pair, seals with native ChaCha20-Poly1305 and with browser AES-256-GCM, and verifies the browser signature on BearSSL
- **THEN** every step succeeds and the program prints its `.expected` lines under node in both variants

### Requirement: Asynchronous family: Cobalt
The library SHALL ship an example, `example/async_cobalt.cpp`, and a test, `test/async_cobalt_test.cpp`, that `co_await` crypto's `async_*` functions with `boost::cobalt::use_op`, receiving errors as exceptions (`boost::system::system_error`) where exceptions are available and as values through `cobalt::as_result` always, on the browser backend on Emscripten (JSPI and Asyncify) and on the family's default backend natively and on wasip2 and wasip3, each built with exceptions on and off, linking Cobalt only as `/webcpp/cobalt//cobalt`. No function of crypto MUST change for it. The guide MUST recommend Cobalt for readable asynchronous code in the browser.

#### Scenario: An error through both channels
- **WHEN** the test verifies a signature of a changed message with `cobalt::use_op`, once through `cobalt::as_result` and once, where exceptions are on, by catching
- **THEN** the result's error and the caught `system_error`'s code are both `invalid_signature`, on every target and build of the test

### Requirement: Browser: lanes
The browser backend SHALL be tested in node under JSPI in the ordinary Emscripten lane, under Asyncify in crypto's own lane `asyncify`, and in headless Chrome in crypto's own lane `browser`, each test built with exceptions on and off; the lane `browser` MUST run every algorithm of the browser backend against every native backend that has it, byte for byte where the algorithm is deterministic and by cross-verification where it is not, on the vectors and on random inputs. A test MUST measure the deepest Asyncify unwind of a synchronous browser call in debug and release and fail above half of Asyncify's stack.

#### Scenario: The oracle in Chrome
- **WHEN** the lane `browser` runs `browser_oracle` in headless Chrome in both variants
- **THEN** it prints its success line, having compared AES-GCM, Ed25519 and X25519 byte for byte and cross-verified P-256's ECDSA, with equal ECDH secrets

## MODIFIED Requirements

### Requirement: Backend browser: WebCrypto on Emscripten
`backends::browser` SHALL exist on Emscripten only, its header stopping another target with the fix, linked by `/webcpp/crypto//browser`; its keys MUST be WebCrypto `CryptoKey` objects held in a JavaScript table and named in C++ by a handle, freed when their owner is destroyed and kept alive while an operation uses them. It MUST offer the algorithms crypto has that WebCrypto offers: AES-128-GCM and AES-256-GCM, AES-192-GCM as a run-time-available algorithm, Ed25519 and X25519 as run-time-available algorithms, and P-256's ECDSA with SHA-256 and ECDH; each further algorithm WebCrypto offers (AES-CBC, AES-CTR, AES-KW, P-384, P-521, RSA) MUST join it in the change that adds the algorithm to crypto. Every form of each operation, synchronous and asynchronous, MUST work on it, the synchronous forms by suspension. *(Amended on 2026-11-30 by browser-backend: the foundation said it had no synchronous member.)*

#### Scenario: A synchronous call on the browser
- **WHEN** a program calls `seal` on `ciphers::gcm<ciphers::aes256<backends::browser>>` on `main`'s stack
- **THEN** it returns the tag, and the ciphertext equals BearSSL's for the same key, nonce and message

### Requirement: Library: every call is synchronous
Every operation of the synchronous API SHALL return its result to its caller, and on every backend but `backends::browser` it MUST return before it yields: with C code nothing waits. On `backends::browser` the synchronous API MUST call WebCrypto and wait for its promise by suspending the WebAssembly stack, refusing with `error::cannot_suspend` where the stack cannot suspend; it MUST NOT offer a promise, a callback or an awaitable. A parallel asynchronous family, `<webcpp/crypto/async.hpp>`, exists beside it for the algorithms WebCrypto offers (on the browser by awaiting WebCrypto, on another backend the synchronous call, posted) and, in a build with threads, the heavy operations, which run on another thread. *(Amended on 2026-11-30 by browser-backend.)*

#### Scenario: Browser and native run the same call
- **WHEN** `ciphers::aes256_gcm::seal` is called on Emscripten and natively
- **THEN** it returns its `result` directly in both builds, from C code

#### Scenario: The browser through both families
- **WHEN** a program seals with `backends::browser`, once with `seal` on `main`'s stack and once with `async_seal`
- **THEN** both give the same ciphertext and tag

### Requirement: Asynchronous family: the browser's errors
A failed WebCrypto operation SHALL map to the library's errors by the operation and the error's name: `OperationError` on a decryption to `authentication_failed` and on an X25519 agreement to `weak_public_key`, on a key import or generation to `not_supported`; `NotSupportedError`, and a runtime without `crypto.subtle`, to `boost::system::errc::not_supported`; `DataError` and `InvalidAccessError` to the size or key error of the call, but a verification's `DataError` (a public key the runtime refuses) to `invalid_signature` and its `InvalidAccessError` to `backend_failure`; anything else to `backend_failure`; a signature that does not verify to `invalid_signature`. The same mapping MUST hold for the synchronous and the asynchronous forms, every output zeroed on an error but a refusal of the guards; a cancelled operation completes with `boost::asio::error::operation_aborted` and its output zeroed. *(Amended on 2026-11-30 by browser-backend: the synchronous forms share the mapping.)*

#### Scenario: A browser without Ed25519
- **WHEN** node runs `generate` and `async_generate` for an Ed25519 browser key pair with `Ed25519` removed from `crypto.subtle`
- **THEN** both give `not_supported`
