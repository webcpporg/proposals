## Why

The roadmap's item "crypto aes128-gcm" asked for AES-128-GCM. It already exists:
`ciphers::aes128_gcm` is `gcm<aes128<>>` (`<webcpp/crypto/ciphers/aes256_gcm.hpp>`), OpenSSL
natively and BearSSL on WebAssembly. On 2026-12-01 the owner shrank the item to what is still
missing: evidence, with published vectors, that webcpp::crypto (with webcpp::hash's HKDF) does
QUIC version 1's packet protection byte for byte, as RFC 9001 Appendix A shows it. QUIC is the
first protocol a webcpp user is likely to build on AES-128-GCM, and its appendix exercises the
pieces together: HKDF-Extract and HKDF-Expand-Label, the AEAD with a nonce from the packet
number, the header protection's single AES block, and the Retry integrity tag.

## What Changes

- **Tests only.** New test programs of `libs/crypto/test` run RFC 9001 Appendix A.1 to A.4 on
  every backend pair that provides AES-128-GCM and the AES block cipher: OpenSSL with OpenSSL,
  BearSSL with ctaes (BearSSL has no block cipher), and the families' defaults.
- **No QUIC API and no new public function.** TLS 1.3's HKDF-Expand-Label ("tls13 " labels) is
  written in the test's support header over `hash::hkdf_expand`'s pieces form; header protection
  calls the public `ciphers::aes128<B>::encrypt` on one 16-byte block.
- **A.5 (ChaCha20-Poly1305 short header) is left out:** crypto exposes the ChaCha20-Poly1305
  AEAD but not raw ChaCha20, which its header protection needs; it is the planned
  `ciphers::chacha20` of the later change `primitives`, which adds A.5's vector.
- The capability table names the new tests among the evidence of AES-GCM and the AES block
  cipher (`doc/tables/crypto.json`, its generated pages regenerated).

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `crypto`: AES-128-GCM and the AES block cipher are tested against RFC 9001 Appendix A's QUIC
  packet protection vectors on every backend that provides them.

## Impact

- **Kind:** a change to a wrapper (`"port-of": null`), tests and the generated table only.
- **Implementation:** the branch `crypto/rfc9001-tests` of the library, by
  `reference/plan.md`; the superproject only moves its gitlink.
- **Status:** decided by the owner on 2026-12-01 (the item shrunk to these tests); the calls
  left to the stream are the rulings of `design.md`.
- **Dependencies:** none new. HKDF is webcpp::hash's, which crypto already depends on.
- **Other proposals:** `../primitives` (raw ChaCha20) adds RFC 9001 A.5 when it lands.
