## Why

Applications that hash small messages frequently can use Bitcoin Core's CPU-selected SHA-256
without constructing a block, opening a node or depending on chain state. WebCpp already pins
Bitcoin Core for ctaes and test data. Hash already selects implementations by algorithm and
backend. Putting this adapter in Hash lets any application use it and lets Bitcoin Genesis
consume the same interface.

## What Changes

- Add the explicit backend `webcpp::hash::backends::bitcoin_crypto` and the header
  `<webcpp/hash/backends/bitcoin_crypto.hpp>`. Keep all existing defaults and Boost.Hash2 aliases.
- Supply SHA-1, SHA-256, SHA-512, SHA3-256 and RIPEMD-160 through `digest_of` and `hasher`.
- Supply HMAC-SHA-256, HMAC-SHA-512 and standard SipHash-2-4 through `mac`.
- Compose HKDF-Extract, HKDF-Expand and HKDF from both HMACs for contiguous and fragmented input.
  Preserve the current WebCpp error, timing guard and output contracts.
- Expose [MuHash3072](reference/source/include/webcpp/hash/accumulators/muhash3072.hpp) as
  a multiset accumulator with insertion, removal, snapshot and partition arithmetic.
- Add `/webcpp/third_party//bitcoin_crypto` over the existing `third_party/libs/bitcoin` checkout.
  Expose it through `/webcpp/hash//bitcoin_crypto`. Use static linkage by default. In a build
  containing the kernel, use its objects and its initialization exactly once.
- Document the [remaining primitives](reference/inventory.md) separately. Decisions about cipher
  APIs, memory management and Bitcoin protocols belong to their respective proposals.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `hash` gains an optional provider for five digests, three MACs and HKDF over two HMACs.
  It also gains a separate MuHash3072 accumulator.

## Impact

- **Kind:** wrapper, with the existing WebCpp HKDF construction over Core HMAC.
- **Implementation:** [webcpporg/hash](https://github.com/webcpporg/hash/tree/719948c9bf46577109b818af68e6156d67597b99) for the public header,
  engines, capability matrix, tests and guide. [webcpporg/webcpp](https://github.com/webcpporg/webcpp)
  supplies the B2 dependency, private bridge build, configuration checks and link tests.
- **Status:** implemented in WebCpp 0.1.0. The [implementation record](reference/STATUS.md)
  links the merged code, the CI results and the original experiments.
- **Compatibility:** additive. The base Hash target remains usable without Bitcoin sources.
  No change to the Bitcoin gitlink, Base58Check, Crypto, default algorithms or wire encodings.
  The first measured profile is macOS arm64. Further targets require their own evidence.
