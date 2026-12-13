# Asynchronous key import experiments

Working notes, 2026-12-13. These experiments exercised existing code and small diagnostic
programs. The proposed sequential contexts do not exist yet. All inputs were synthetic.
The deliberately broken compositions below violate the borrowed input contract.

## Reproduction baseline

- We checked webcpp `7553b46`, crypto `4ba903fb`, asio `30d35b8`, secure `92de982`,
  config `9fb4210`, hash `eace61b`, codecs `aad82e2`. The superproject recorded crypto
  `88f53b9` and asio `b15a5dd`. The import and composition paths checked agreed across these revisions.
- C++20, Boost 1.92.0, GCC 14.2 on x86-64 Linux, BearSSL `f8a2f3d` with the portable
  backend selected, libsodium 1.0.22 at `77e1ce5`, system OpenSSL 3.5.7.
- WASI SDK 34.0, Wasmtime 50.0.1, single-threaded P2 and P3. Emscripten 6.0.11
  (`a0014542`), JSPI and Asyncify, Node.js 24.22.3 with WebCrypto. No GUI browser run.
- Use the matching Asio target runtime and backend canaries. The Emscripten tests use
  `browser_src.cpp`, embind and the JS libraries `entry_stacks.js`, `suspension.js` and
  `webcrypto.js`. Keep assertions enabled. See [probes](probes/) for diagnostic material.

## When does a factory read its inputs?

With AES-256-GCM on native BearSSL and OpenSSL, the original buffer held 32 bytes of
`0x11`. We overwrote it with `0x22` after the call, before the event loop or lazy launch.
A callback used the original bytes. `deferred`, `use_awaitable` and `as_tuple(use_awaitable)`
used the replacement. Moving the backing `secure::secret` before launching a deferred
operation left the source object alive and wiped. Both backends imported its zero bytes.
Destroying an unlaunched operation left no posted work. The existing native deferred
operation over a span was copyable, and a copy launched independently on BearSSL.

These tests distinguish the call from initiation. A portable caller keeps borrowed
storage alive and unchanged until completion. The guide's [initiation rules](https://github.com/webcpporg/crypto/blob/4ba903fb/doc/async.adoc#L167-L175)
qualify the shorter wording in [async.hpp](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/async.hpp#L905-L913).
On BearSSL, cancellation after initiation and before running the event loop still delivered
success. For a 31-byte key, plain `use_awaitable` threw a system error with exceptions on.
`as_tuple(use_awaitable)` returned `invalid_key_size` with exceptions off.

## Moving the owner during composition

In the outer operation, pass a span of a member key to the real AES-GCM factory and
move the outer handler into that call. The handler owns the very bytes the span names.
Compare that case with an independent local moved out before the call and with a
separately allocated secret retained across the call. The local case depends on
synchronous input consumption during initiation. It cannot justify shortening the
public borrowing contract.

Each cell below covers callback, moved `deferred` and moved `as_tuple(use_awaitable)`.
After import, seal one zero byte with a 12-byte zero IV and empty AAD. Compare the
entire 16-byte tag with independent Node crypto outputs. A successful import alone
cannot identify the key. A means 32 bytes of `0x13` (decimal 19), tag
`f9b34068036c0507e3eb7d0470b83ccd`. ZERO means 32 zero bytes, tag
`33ae4b7da7279a657bb29076a094d43e`.

| Build | Member span across move | Independent local | Stable address |
| --- | --- | --- | --- |
| Native BearSSL | A | A | A |
| Native OpenSSL | A | A | A |
| WASI P2 BearSSL | A | A | A |
| WASI P3 BearSSL | A | A | A |
| Emscripten JSPI WebCrypto | ZERO | A | A |
| Emscripten Asyncify WebCrypto | ZERO | A | A |

The native path runs the bound call before posting. The WebCrypto path moves the
outer handler into a second composed operation before the latter reads the span.
Moving a secret wipes its source. A separate two-stage Asio probe reproduced the
stale view on native and both WASI targets too. The ordering of the operations matters.

**Follow-up.** A move-only `Start` callable owned the key inside the existing
`browser::async_settle`. It moved the key into a local at actual initiation, formed
a view just for `start_import` and destroyed the local on return. JSPI and Asyncify
each gave A for all three tokens, one start and one finish per launch. Abandoning
both lazy forms before launch gave zero starts and finishes. This tests feasibility.
The placement of the private guarantee remains open. The public ownership contract is settled.

A separate Node bridge check overwrote Wasm memory and grew it after import started.
Success, rejected length, release before taking a promise, release while settling,
release after settlement, simulated synchronous throw and missing WebCrypto all left
the tracked temporary copy zeroed and the bridge tables empty after settlement.
This observation covers the bridge's own storage. Browser-internal copies are opaque.

## Cost of allocating a 32-byte secret at initiation

BearSSL, portable mode, `-O3 -fno-exceptions`. Mode 0 used the existing borrowed
factory. Modes 1 and 2 used the same deferred post helper and an owned key. Mode 1
moved it to a local. Mode 2 allocated it through the counting allocator and freed it
before posting. Each iteration included the event loop. Each round checked the last
tag. Discard round -1, rotate order and take 11 rounds of 25,000 iterations on native
or 3,500 on WASI. Times are medians in ns per iteration. The last column is the median
of paired percentage changes from mode 1 to 2, computed before aggregating times.

| Target | Cipher | Borrowed | Local | Allocated | Paired change |
| --- | --- | ---: | ---: | ---: | ---: |
| Native | AES-256-GCM | 6786 | 6667 | 6539 | -0.3% |
| Native | ChaCha20-Poly1305 | 132 | 170 | 172 | +2.5% |
| P2 | AES-256-GCM | 7269 | 7363 | 8000 | +9.2% |
| P2 | ChaCha20-Poly1305 | 161 | 188 | 214 | +11.6% |
| P3 | AES-256-GCM | 7216 | 7499 | 8042 | +7.1% |
| P3 | ChaCha20-Poly1305 | 165 | 194 | 213 | +10.3% |

The allocator saw one allocation in modes 0 and 1, two in mode 2. Peak live bytes
were unchanged. Stripped AES-only modules measured 108498 / 110695 / 111829 bytes
on P2 and 130925 / 133122 / 134256 bytes on P3 in mode order. These exploratory
numbers include the harness. Native AES timing was inconclusive. Remeasure actual
contexts in the release lanes, including stack, cold start and backend allocations.

## Checks and remaining work

- The following tests passed in `crypto/test/`. We ran `async_gcm_test.cpp` on native BearSSL and OpenSSL and both
  WASI targets on BearSSL, `async_post_test.cpp` on native with exceptions on and off,
  `async_aead_test.cpp` on native libsodium and `hpke_async_test.cpp` on native.
- Both `backend_concepts_symmetric_test.cpp` and `backend_concepts_asynchronous_test.cpp`
  compiled on all four targets with exceptions off. Direct member detection in `requires`
  triggered the intentional unsupported sodium GCM diagnostic on every target.
  Guarding the family engine with `specialized_engine_v` avoided premature instantiation.
  The browser GCM engine carries the marker. Its async adapter uses `async_import_key`.
- We still need production TDD regression coverage, actual browser runs, all build variants,
  cancellation at each boundary, forced allocator failure, cleanup before handler entry,
  double initiation protection, and a backend that reads the borrowed bytes only later.
