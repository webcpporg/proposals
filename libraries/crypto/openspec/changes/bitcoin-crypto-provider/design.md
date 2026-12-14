## Context

WebCpp already builds ctaes from the Bitcoin checkout. The [Core AES translation unit](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/aes.cpp)
also includes ctaes.c. When both are linked, pulling CBC from the archive may define the same
functions a second time. Meanwhile WebCpp's existing AEAD engine accepts a detached tag, and
[Core's API](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/chacha20poly1305.h) requires
an adjacent tag. Both differences affect the public contract.

## Goals and non-goals

Use the current WebCpp engine concepts where their contracts match. Keep caller storage bounded
and avoid copying an entire message to adapt a tag layout. Support applications with and without
the kernel. The draft excludes a new crypto implementation, full BIP 324 negotiation, networking,
consensus validation and any change to the current submodule pin.

## Decisions

### D1. Select the owner at the final link

Use `/webcpp/third_party//bitcoin_crypto` with a static archive as the default. Link the
kernel's archive alone when using its crypto objects. For the optional shared experiment,
link that same provider inside a single library with an explicit export list. Loading both
archives independently risks selecting two implementations of the same primitive.

| Consumer | AES symbols | SHA-256 selection |
| --- | --- | --- |
| Existing ctaes alone | Existing ctaes.c object | None required |
| Hash plus existing standalone ctaes, without Core AES | Existing ctaes.c object | Hash bridge |
| New Crypto provider alone | Core aes.cpp | No dependency on the Hash bridge |
| New provider plus Hash and Bitcoin consumers | Core aes.cpp | One Hash bridge initializer |
| New provider with the kernel | Kernel aes.cpp | Hash bridge delegates to kernel context |

Reuse the existing ctaes key schedule, canary and wiping code on top of the archive's C functions.
Build only the canary from WebCpp's existing ctaes target in this profile. The final build must
route explicit ctaes users through this owner or reject incompatible requests. The fixture
demonstrates the selected graph. A general detector for mixed downstream targets belongs in
the superproject.

Keep the assertions required by [Core's headers](https://github.com/bitcoin/bitcoin/blob/v32.1/src/util/check.h).
The B2 fixture's optimized `checked` variant uses `-O2` and leaves `NDEBUG` undefined.
The shared fixture exports WebCpp C++ calls, ctaes, the Hash tables and kernel C functions.
It requires a matched compiler and runtime. A stable cross-toolchain ABI remains open.

### D2. Match the existing algorithm types

```cpp
#include <webcpp/crypto/backends/bitcoin_crypto.hpp>
#include <webcpp/crypto/authenticators/poly1305.hpp>
#include <webcpp/crypto/ciphers/aes.hpp>
#include <webcpp/crypto/ciphers/chacha20.hpp>

namespace c = webcpp::crypto;
using provider = c::backends::bitcoin_crypto;
using block = c::ciphers::aes256<provider>;
using stream = c::ciphers::chacha20<provider>;
using authenticator = c::authenticators::poly1305<provider>;
```

The [adapter](reference/source/include/webcpp/crypto/backends/bitcoin_crypto.hpp) checks
engine concepts and specializes the draft's capability cells. Production regenerates the
tables from their source. AES retains the existing ctaes lifecycle. The raw stream accepts the
IETF nonce, with the first four and last eight bytes decoded little-endian. The WebCpp facade
guards the counter before Core can carry into the nonce. Poly1305 uses the existing single-use
API, with a fresh one-time key per message, including for an empty message. Verification
stays in WebCpp's public authenticator. The provider adds no XChaCha20 or AES-GCM row.

### D3. Require the tag space in the frame

Use `ciphers::combined_chacha20_poly1305<provider>`. A detached engine would need a
message-sized scratch buffer, a different upstream API or a local implementation of the
construction. The [bridge](reference/source/bridge.cpp) calls Core's AEAD directly. The
message occupies the prefix. The caller provides all 16 bytes of tail room on seal and
the complete ciphertext and tag on open. A successful open returns a borrowed mutable span
of the plaintext. An authentication failure clears the prefix.

```cpp
using frame_cipher = c::ciphers::combined_chacha20_poly1305<provider>;

// The caller has filled the prefix and reserved space for the tag.
// Use a fresh nonce for every seal under this key.
auto sealed = frame_cipher::seal(key, nonce, associated_data, frame);
if (!sealed)
    return sealed.error();
```

Inputs for key, nonce and associated data must be disjoint from the whole frame. Keep
`supports_capability_v<capabilities::chacha20_poly1305, provider>` false for the detached
contract. Do not infer extra writable space from a pointer past a span.

### D4. Bound CBC and keep the authentication requirement visible

The [CBC interface](reference/source/include/webcpp/crypto/unauthenticated_encryption/aes256_cbc_no_padding.hpp)
accepts whole blocks, a fresh unpredictable IV for encryption and disjoint output. The protocol
must authenticate the IV and ciphertext before decryption. Padding would change the length and
failure contract. The cap accounts for Core's signed addition in the final loop condition.
It is 2,147,483,616 bytes on the tested platform. The bridge wipes local engine storage and
contains construction exceptions. [Core 32.1](https://github.com/bitcoin/bitcoin/blob/v32.1/src/crypto/aes.h)
uses its secure allocator for the CBC schedule and IV. This prevents a blanket allocation-free
claim across revisions.

### D5. Keep Bitcoin's state machines in Bitcoin

The [packet reference](reference/source/bitcoin/transport/bip324.cpp) takes separate, already
derived length and payload keys for one direction. Use a fresh sender or receiver per direction.
Neither is copyable or movable. The length cipher and packet AEAD rekey every 224 packets as
specified in [BIP 324](https://bips.dev/324/). The three length bytes are unauthenticated.
Check the caller's maximum before accepting a body. A failed tag or length limit makes the
receiver unusable. A local buffer error can be retried without advancing the packet cipher.
The caller supplies the protocol's associated data, discards ignored contents and closes on
terminal failure. Handshake, derivation and socket ownership stay with the Bitcoin consumer.

The [Merkle reducer](reference/source/bitcoin/commitments/merkle.cpp) consumes consecutive
32-byte hashes in wire order. It overwrites the caller's working storage. It checks real sibling
equality before duplicating an odd tail and calls SHA256D64 for whole batches. Only the odd
tail needs a separate 64-byte pair. This agrees with [Core's reduction](https://github.com/bitcoin/bitcoin/blob/v31.1/src/consensus/merkle.cpp).
A block verifier must check the mutation indicator as well as the root. MuHash3072 is a
commutative multiset accumulator in Hash. Treating either as an ordinary streaming digest
would lose its defining operations.

## Risks

- The private Core C++ interface may change. Check state sizes, ABI, behavior, link ownership,
  upstream assertions and cleanup whenever the pin changes.
- A correct tag test cannot establish constant-time execution or upstream stack erasure.
  Keep the existing Crypto timing and wipe review and upstream test lanes.
- CBC and raw ChaCha20 provide no authenticity. Document the combined AEAD as the general
  message interface. Standalone Poly1305 requires a fresh one-time key from its protocol.

## Migration

Land the shared dependency and tests first. Enable the provider explicitly on measured targets.
Keep existing callers, default algorithms and third-party selections intact. Route the
Bitcoin examples to Genesis separately. Removing the optional target restores the prior graph.

## Open questions

- O1. Should combined buffers become a general AEAD capability across providers after the
  second provider establishes a compatible contract?
- O2. Which native shared deployments require a C boundary for the new WebCpp calls?
- O3. Does the CBC use case justify enabling the secure allocator on future Core pins, or
  should that mode stay an independent build option?
