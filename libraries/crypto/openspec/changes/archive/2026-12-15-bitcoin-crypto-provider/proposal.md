## Why

An application that uses Bitcoin Core's crypto archive can reuse its ctaes schedules, stream
cipher and authenticators through WebCpp. Building the archive alongside a separate copy of
ctaes risks duplicate definitions as soon as a consumer calls AES-CBC. Bitcoin's packet
encryption and Merkle tree also need an owner for their state and byte conventions.

## What Changes

- Add `webcpp::crypto::backends::bitcoin_crypto` and the explicit B2 target
  `/webcpp/crypto//bitcoin_crypto`. Use the [Hash proposal](../../../../../hash/openspec/changes/archive/2026-12-15-bitcoin-crypto/proposal.md)'s
  existing third-party target. Preserve the current default providers.
- Reuse the AES-128, AES-192 and AES-256 block engines. Adapt RFC 8439 ChaCha20 and
  single-use Poly1305 to the existing engine concepts.
- Offer ChaCha20-Poly1305 in one caller-owned buffer, with 16 bytes reserved at the end
  for the tag. A separate type describes this layout accurately.
- Isolate AES-256-CBC without padding in `unauthenticated_encryption`. Restrict it to
  protocols providing their own authentication.
- Exercise the provider with [two BIP 324 packet ciphers](reference/source/include/webcpp/bitcoin/transport/bip324.hpp),
  [an in-place Merkle reducer](reference/source/include/webcpp/bitcoin/merkle.hpp) and the
  [Hash multiset accumulator](../../../../../hash/openspec/changes/archive/2026-12-15-bitcoin-crypto/reference/source/include/webcpp/hash/accumulators/muhash3072.hpp).
  These examples keep the Bitcoin wire protocol outside the Crypto API.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `crypto` gains an optional symmetric provider and two explicit buffer contracts.

## Impact

- **Kind:** wrapper around Bitcoin Core's unmodified crypto code.
- **Implementation:** [webcpporg/crypto](https://github.com/webcpporg/crypto/tree/bcc6fb8749f0a009ab001e7b4cfb48df62a054b3) owns the backend and
  public cipher API. [webcpporg/webcpp](https://github.com/webcpporg/webcpp) owns target selection.
  Hash owns MuHash3072 and supplies the shared SHA-256 initializer.
- **Status:** implemented in WebCpp 0.1.0. The [implementation record](reference/STATUS.md)
  links the merged code, the CI results and the original experiments.
- **Compatibility:** keep the existing Bitcoin submodule and static default. Crypto alone needs
  neither a node nor a kernel. The Bitcoin examples are candidates for [Genesis](https://github.com/webcpporg/proposals/pull/49).
  This provider changes no Bitcoin PR, cipher defaults, wallet formats or consensus rules.
