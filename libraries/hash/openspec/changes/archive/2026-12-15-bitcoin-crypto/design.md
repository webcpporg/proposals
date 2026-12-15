## Context

The same application may hash a file, verify an identifier and import a block. The first two
uses can finish without constructing a kernel object. The kernel already includes the
[crypto objects](https://github.com/bitcoin/bitcoin/blob/v31.1/src/kernel/CMakeLists.txt).
The existing superproject submodule also supplies ctaes and Base58 test vectors. An additional
checkout or a second SHA dispatch table would couple unrelated changes and complicate linking.

## Goals and non-goals

Offer the existing Hash API with an explicit provider, preserve its error and storage contracts,
and support both standalone and combined programs. Keep Bitcoin wire conventions, wallet
formats, consensus checks, protocol state and cipher APIs outside Hash. Support does not imply a
new default, a new primitive written by WebCpp or a claim of constant-time behavior.

## Decisions

### D1. Name and dependency

Use `backends::bitcoin_crypto`, named after the [upstream target](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/CMakeLists.txt).
The alternative `bitcoin_core` names the whole source project and obscures which component the
consumer needs. Reuse `third_party/libs/bitcoin` at the existing 31.1 gitlink. A change to the pin
requires its own evidence for Hash, ctaes, test data and kernel users. The 32.1 run is additional
compatibility evidence.

### D2. Public selection and private bridge

```cpp
#include <webcpp/hash/backends/bitcoin_crypto.hpp>

namespace h = webcpp::hash;
using provider = h::backends::bitcoin_crypto;
using algorithm = h::digests::sha2_256;

auto status = h::digest_of<algorithm, provider>(output, input);
auto stream = h::hasher<algorithm, provider>::make();
```

An application checks the results of construction, update and finish. The one-shot and streaming
calls return the ordinary WebCpp results. The public header includes no Core headers. Keep
engine specializations inside Hash. The reference binds each algorithm through its own versioned
operations table with C linkage. This lets the linker discard unrelated algorithms and keeps
the Core ABI and the exception mode of the provider private. A single runtime switch retained
every referenced algorithm in early experiments.

The bridge checks capacity, alignment, output width, trivial copyability and destruction before
using caller-owned state storage. The consumer can be built without exceptions. CPU detection
runs inside the exception-enabled bridge. Failed setup maps to `backend_failure` when upstream
returns control. No claim is made about recovery from an upstream assertion. The production
target needs a version and configuration canary alongside the private interface version.

### D3. One owner of the objects and dispatch

| Program | Source of the objects | Initialization |
| --- | --- | --- |
| Hash alone | Static `bitcoin_crypto` archive | A local static guard on the first SHA-256, HMAC-SHA-256, MuHash or Merkle request |
| Hash with a static kernel | Matching `bitcoinkernel` archive alone | [The kernel's once flag](https://github.com/bitcoin/bitcoin/blob/v31.1/src/kernel/context.cpp) |
| Hash with a shared native kernel | One combined library exporting the kernel C API and the bridge tables | The same kernel path |

Use static linkage by default. Select the profile once per final application. The two consumers
cannot each initialize shared dispatch pointers using independent guards. The combined adapter
enters the existing kernel context path, which also covers calls during static initialization.
Requiring a separately installed kernel to export private C++ classes would rely on an unstable
ABI. Building independent shared libraries with hidden symbols would allow two copies.

The prototype drives a separate B2 test project with supplied upstream archives. Production
uses the superproject Jamroot, one third-party target per configuration and the Hash alias.
Keep different object identities for standalone and combined adapters. A test using only free
defines reused a standalone object for the combined program. Verify actual kernel calls and the
link map. Pull only needed archive members. Core's AES translation unit includes ctaes directly.

### D4. Digest and MAC boundaries

[The inventory](reference/inventory.md) maps each supported tag. SHA-1 and RIPEMD-160 serve
existing formats. Preserve canonical digest bytes. No display reversal or second hash is implicit.
Use checked cumulative lengths for the Core engines that write a 64-bit bit count, including
the examined SHA-512 implementation. Their byte ceiling is 2^61 - 1. HMAC inner messages reserve
the initial 64 or 128 bytes. SHA3-256 uses the upstream span interface. An empty write is a no-op.

Use the public MAC guards. For HMAC, supply a valid address for the empty key, compute the
full tag, copy the requested left prefix and erase both tag and state. For SipHash, read two
little-endian key words and write the sole 64-bit result in little-endian order. A key of
another size and an extended tag cannot pass these guards.

### D5. HKDF and sensitive data

Use [RFC 5869](https://www.rfc-editor.org/rfc/rfc5869) over the two incremental HMACs. The
[fixed upstream helper](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/hkdf_sha256_32.cpp)
asserts a maximum info length of 128 and emits one 32-byte result. Its private PRK, strings and
fixed output make it unsuitable for the public HKDF family. Use the existing pieces helper for
combined extract and expand. Keep output separate from input material, PRK and info while
expansion may reread them. Preserve the single-buffer guard and support fragmented input
without gathering it.

Every keyed call keeps the public timing guard, including refusals. Wipe every state and
intermediate owned by the adapter. An extracted PRK returned to the caller belongs to that
caller. The guard tests observe entry and zeroed WebCpp buffers. They cannot measure all
upstream stack or register copies. The 31.1 HMAC constructors and finalizers leave temporary
arrays outside the adapter's reach. The [32.1 HMAC implementation](https://github.com/bitcoin/bitcoin/blob/v32.1/src/crypto/hmac_sha256.cpp)
adds cleansing of those arrays. Record this distinction in the provider guidance and review
the pin before promoting keyed support.

### D6. Keep multiset semantics visible

Use `hash::accumulators::muhash3072` for public byte strings. Inserting two items preserves
their separate boundaries. A single insert of their concatenation has different semantics.
Each insertion contributes once. Removing an absent item records a negative contribution.
Applications that need a membership test must track membership separately.

The [implementation](reference/source/muhash3072.cpp) binds Core's two factors to fixed
inline storage with compile-time checks. It starts the same private SHA-256 dispatch used by the
digest bridge. A copy owns its factors. Adding or subtracting a partition combines factors
without revisiting the items. A snapshot finalizes a copy because Core changes its receiver.
The result is 32 raw bytes. Hex display order belongs to the consumer.

```cpp
using accumulator = webcpp::hash::accumulators::muhash3072;
auto identity = accumulator::make();
if (!identity)
    return identity.error();
auto total = std::reduce(parts.begin(), parts.end(), *identity);
auto before = total.digest();
total.remove(item);
```

The accumulator implements addition for unordered reduction. Subtraction is ordered. Exposing a
stream `update` or a membership-oriented container interface would misstate both operations.

## Risks

- ABI drift or a missing CPU feature can change correctness or availability. Rebuild the bridge
  against each selected pin, run the upstream tests and keep ISA flags local to their files.
- WebAssembly and Windows have different toolchain and runtime requirements. Keep the provider
  explicitly unavailable on unverified profiles, with an actionable build diagnostic.
- The optional shared experiment is specific to Mach-O. Export filters and loader settings need
  tests on each native platform. Avoid loading a second private Core copy through plugins.

## Migration

Existing consumers keep their current Jamfiles. A consumer opts in with the Hash backend header
and `/webcpp/hash//bitcoin_crypto`. Removing those selections restores the prior build. Land
the provider and its evidence independently of Bitcoin Genesis. Genesis can select it later.

## Open questions

- O1. Does the release review accept the documented limits of 31.1 HMAC erasure, or should a
  separate Bitcoin pin update precede shipping the keyed cells?
- O2. Which native targets will supply evidence for the optional combined shared build?
  Static remains the default in either case.
