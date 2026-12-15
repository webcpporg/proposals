# Reference status

## Implementation in WebCpp 0.1.0

On 2026-12-15, [WebCpp](https://github.com/webcpporg/webcpp/tree/fe6c56028143a4901e2781f652287047a20e6b9e)
recorded [crypto at `bcc6fb87`](https://github.com/webcpporg/crypto/tree/bcc6fb8749f0a009ab001e7b4cfb48df62a054b3).
CI passed on [the library's main branch](https://github.com/webcpporg/crypto/actions/runs/49465568505)
and [the superproject's main branch](https://github.com/webcpporg/webcpp/actions/runs/49465602917).
The native provider builds ran on Linux x86-64 and macOS arm64. On macOS arm64, the
19 upstream crypto and hash tests passed with Core 31.1. The link checks covered both
standalone and kernel-owned static builds.

## Pull request checks

The [implementation](https://github.com/webcpporg/crypto/pull/36) at
[`bcc6fb8749f0a009ab001e7b4cfb48df62a054b3`](https://github.com/webcpporg/crypto/commit/bcc6fb8749f0a009ab001e7b4cfb48df62a054b3) passed
[the library checks](https://github.com/webcpporg/crypto/actions/runs/49349180924) and
[the integrated checks](https://github.com/webcpporg/webcpp/actions/runs/49349183856)
in [webcpp#81](https://github.com/webcpporg/webcpp/pull/81). These are pull request results.
The build uses the existing Core 31.1 pin and supports a static provider on native macOS
and Linux. Core 32.1 and the shared provider remain reference experiments.

## Original reference

2026-12-14. At the time of the reference tests, the proposal was a draft. All nine entries from the provider inventory have executable coverage.
The checked-in material belongs to the proposals. The production targets, generated tables,
platform matrix and Bitcoin Genesis PR had not changed.

## Environment

macOS arm64, Apple Clang 21, C++20, B2 5.5.3 and Boost 1.92. Crypto revision
`88f53b90001753338d8e2f11c6ee3b877ef505ec` with the Hash, Config, Secure and Core revisions
in [Hash's reproduction notes](../../../../../../hash/openspec/changes/archive/2026-12-15-bitcoin-crypto/reference/STATUS.md).
Core 31.1 is the existing pin. The separate 32.1 source archive is a compatibility check.
The local oracle was libsodium 1.0.22. It is a test dependency only.

## Results

| Program or check | 31.1 | 32.1 |
| --- | --- | --- |
| Crypto and CBC from the crypto archive | Pass | Pass |
| Crypto, Hash and Bitcoin consumers from the crypto archive | Pass | Pass |
| All consumers and an actual static kernel context | Pass | Pass |
| All consumers with one shared native provider | Pass | Pass |
| Single symbol owner, shared exports, client imports and missing target | Pass | Pass |
| Combined AEAD agreement with libsodium and rejection of modified tags | Pass | Pass |
| CBC guard entry and cleared adapter storage | Pass | Pass |
| Consumer without exceptions and RTTI | Pass | Pass |
| AddressSanitizer and UndefinedBehaviorSanitizer on the reference | Pass | Pass |

The initial 32.1 build with B2's ordinary release settings failed because Core's serialization
headers require assertions. The [Jamroot](source/Jamroot) uses an optimized variant with
assertions enabled on both versions. No upstream source was patched.

- [Crypto tests](source/test.cpp) call the real WebCpp AES, ChaCha20 and Poly1305 test helpers.
  They include FIPS 197 and [RFC 8439](https://www.rfc-editor.org/rfc/rfc8439) vectors, moves,
  counter limits, forgeries and overlapping spans. The combined API is checked against three
  known answers and [2,049 libsodium cases](source/differential.cpp) per version, lengths 0
  through 2,048, unaligned buffers, varying AAD, altered tags and guard bytes.
- [CBC](source/cbc/cbc_test.cpp) covers [NIST SP 800-38A F.2.5 and F.2.6](https://nvlpubs.nist.gov/nistpubs/Legacy/SP/nistspecialpublication800-38a.pdf),
  disjointness, invalid sizes and 256 possible final byte values. The guard check observes
  WebCpp's storage after erasure. It does not inspect upstream stack or allocator internals.
- [BIP 324](source/bitcoin/transport/transport_test.cpp) checks the [published packet vectors](https://github.com/bitcoin/bips/blob/master/bip-0324/packet_encoding_test_vectors.csv)
  at indices 1 and 999 with prederived directional keys, the 224-packet boundary, ignored
  packets, all three length octets, local retry and terminal failures. No sockets or handshake.
- [Merkle](source/bitcoin/commitments/commitments_test.cpp) compares 1 through 257 leaves
  against independent scalar Boost.Hash2 double SHA-256. It also exercises empty, malformed,
  repeated and unaligned inputs. The program runs the [MuHash tests](../../../../../../hash/openspec/changes/archive/2026-12-15-bitcoin-crypto/reference/source/muhash3072_test.cpp)
  and checks SHA-256 of the empty string through the Hash facade.

The shared library is a local same-ABI experiment. The no-exceptions test still compiles
the adapters with exceptions. The sanitizer runs link the original release Core archives.
These checks do not measure timing leakage or establish a general zero-allocation guarantee.
No WebAssembly, Windows or Linux builds were run.

## Reproduce

Follow the [Hash build procedure](../../../../../../hash/openspec/changes/archive/2026-12-15-bitcoin-crypto/reference/STATUS.md)
through the two archive exports, using the matching source and library versions. Keep the
relative locations of the two archived directories, or set `HASH_REFERENCE` to the absolute path
of Hash's `reference/source`. Run the following from this proposal's `reference/source`.

```bash
export CORE_PIN=9be056a
export SODIUM_ROOT=/opt/homebrew/opt/libsodium
EXTRA_CHECKS=1 bash run.sh
```

For 32.1 rebuild both archives and use `CORE_PIN=a5f2f61`, the prefix of the source archive's
verified SHA-256. This is a fixture label. Production canaries must use the registered
submodule revision. Unset `SODIUM_ROOT` to omit only the optional cross-check.
The [runner](source/run.sh) prints the temporary directory with build logs and link maps.
The scripts expect Darwin tools, the Apple compiler and a matching Boost include directory.

## Scope

The BIP 324 and Merkle fixtures exercise the provider alongside MuHash3072 and the Bitcoin
kernel. Adoption by [Bitcoin Genesis](https://github.com/webcpporg/proposals/pull/49)
is separate. Review the CBC secure allocator and Hash's HMAC erasure limits before
changing the Core pin.
