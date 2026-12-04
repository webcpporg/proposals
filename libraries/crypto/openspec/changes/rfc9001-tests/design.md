## Context

Read on crypto's `main` of 2026-12-04 (`c3c584b`) and hash's (`dc0068a`):

- `ciphers::gcm<aes128<B>>` (`ciphers/gcm.hpp`) seals in place, `seal(nonce, associated_data,
  data)` returning the 16-byte tag, and opens in place, `open(nonce, associated_data, data, tag)`,
  `data` zeroed on `authentication_failed`; on BearSSL and OpenSSL. `aes128_gcm` is
  `gcm<aes128<>>`, AES-GCM's default: OpenSSL natively, BearSSL on wasip2, wasip3 and Emscripten
  (`/webcpp/crypto//gcm-default`).
- `ciphers::aes128<B>` (`ciphers/aes.hpp`) is the public AES block cipher: `from_key(key)`, then
  `encrypt(blocks)` in place on whole 16-byte blocks, on OpenSSL and ctaes; BearSSL has none
  (`aes_on_bearssl`, refused at build time). `aes128<>` is the block cipher's default: OpenSSL
  natively, ctaes on WebAssembly (`/webcpp/crypto//aes_block-default`).
- `hash::hkdf_extract<hash::hmac_sha2_256>(salt, input_key_material)` and
  `hash::hkdf_expand<hash::hmac_sha2_256>(output, pseudorandom_key, byte_pieces{...})`
  (`<webcpp/hash/hkdf.hpp>`, hash's change `hkdf-pieces`), on hash's default backend (Boost.Hash2)
  on every target.
- ChaCha20-Poly1305 is public as an AEAD (`ciphers::chacha20_poly1305<B>`); raw ChaCha20 is not:
  it is inside the AEAD's engines alone, and the change `../primitives` plans
  `ciphers::chacha20<B>::apply_keystream`.
- The GCM tests are one program per backend (`test/gcm_bearssl_test.cpp`, `gcm_openssl_test.cpp`)
  over shared checks (`test/support/gcm_checks.hpp`), each built with exceptions on and off by
  the Jamfile's `crypto-run`.

RFC 9001 Appendix A: A.1 the Initial keys of the Destination Connection ID 0x8394c8f03e515708
(with section 5.2's `initial_salt`), A.2 the client's Initial (1,200 bytes, packet number 2 on 4
bytes), A.3 the server's Initial (packet number 1 on 2 bytes), A.4 a Retry packet and its
integrity tag (section 5.8's fixed key and nonce), A.5 a ChaCha20-Poly1305 short header packet.

## Goals / Non-Goals

**Goals:** every value of A.1 to A.4 reproduced byte for byte by crypto's public API, in both
directions (protect gives the RFC's packet, unprotect gives back the RFC's header and payload),
on OpenSSL, on BearSSL (with ctaes for the block), and on the defaults of every target.

**Non-goals:** a QUIC API, a public HKDF-Expand-Label, packet number decoding (RFC 9000 Appendix
A.3), A.5, key updates, the AEAD limits of RFC 9001 section 6.6.

## Decisions (the stream's rulings)

- **R1. Tests only, no public function.** TLS 1.3's `HKDF-Expand-Label` is written in
  `test/support/quic_rfc9001.hpp`: the label `HkdfLabel` (RFC 8446 section 7.1) is passed to
  `hash::hkdf_expand` as pieces, `{length, label length, "tls13 ", label, context length}`, with no
  buffer. QUIC and TLS 1.3 belong to a later library, not to crypto; with no public function, no
  timing guard or coverage test changes.
- **R2. A single AES block is public.** Header protection's `AES-ECB(hp, sample)` is
  `aes128<B>::from_key(hp)` and `encrypt` on a copy of the 16-byte sample: no new API. BearSSL has
  no block cipher, so its program pairs `gcm<aes128<backends::bearssl>>` with
  `aes128<backends::ctaes>`, the pair the defaults make on WebAssembly.
- **R3. Three programs, one support header.** `quic_rfc9001_openssl` (OpenSSL for both, native,
  wasip2, wasip3), `quic_rfc9001_bearssl` (BearSSL and ctaes, every target, Emscripten included),
  `quic_rfc9001_default` (`aes128_gcm` and `aes128<>` through the two default aliases, every
  target); each also `_no_exceptions`. The checks are templates over the GCM's and the block's
  backends in `test/support/quic_rfc9001.hpp`; the vectors are in
  `test/support/quic_rfc9001_vectors.hpp`, each with its RFC section.
- **R4. HKDF on hash's default backend.** HKDF is webcpp::hash's and tested there on every hash
  backend; these tests use `hash::hmac_sha2_256` on the default (Boost.Hash2) in every program,
  so that each program differs only in crypto's backends.
- **R5. Both directions, and one refusal.** Protect: seal with the nonce `iv XOR packet number`
  and the unprotected header as associated data, sample at packet number offset + 4, mask the
  first byte's low 4 bits (long header) and the packet number bytes, equal to the RFC's packet.
  Unprotect: unmask from the same sample, read the packet number length from the unmasked first
  byte, open, equal to the RFC's header and payload. A packet with one bit flipped in its
  ciphertext is `authentication_failed` with the payload zeroed. The packet number is the RFC's
  (2 and 1); its reconstruction from the truncated field is QUIC's, not crypto's.
- **R6. The Retry tag both ways.** The tag is `seal` of an empty plaintext under section 5.8's key
  and nonce, the Retry pseudo-packet (ODCID length, ODCID, the Retry packet without its tag) as
  associated data, equal to A.4's last 16 bytes; `open` of the empty plaintext with the RFC's tag
  succeeds, with a changed ODCID it is `authentication_failed`.
- **R7. A.5 left out.** Its payload AEAD is public, but its header protection needs raw ChaCha20
  (`ChaCha20(hp, counter, nonce, {0,0,0,0,0})`), which crypto does not expose; A.5 joins these
  tests in the change `../primitives`, with `ciphers::chacha20`. Testing A.5's payload alone would
  check half a vector and is not done.
- **R8. The capability table.** `doc/tables/crypto.json` adds `quic_rfc9001_openssl` to the
  evidence of `gcm` and `aes_block` on OpenSSL, `quic_rfc9001_bearssl` to `gcm` on BearSSL and
  `aes_block` on ctaes; `generate.py` regenerates the pages. No changelog line: nothing a user
  calls changes.
- **R9. Provenance.** The vectors are copied from the RFC Editor's text of RFC 9001
  (https://www.rfc-editor.org/rfc/rfc9001.txt): section 5.2 (`initial_salt`), section 5.8 (the
  Retry key and nonce), Appendix A.1 to A.4; each constant names its section.

## Risks / Trade-offs

- [The packet number length comes from the unmasked first byte] The unprotect path reads it as a
  receiver must; a wrong mask shows as a wrong length and a failed open, not as a silent pass.
- [The defaults' program repeats a pair] Natively it is the OpenSSL pair again; on WebAssembly the
  BearSSL and ctaes pair. It pins that the defaults a user writes, `aes128_gcm` and `aes128<>`,
  do QUIC on every target.

## As built

Built on 2026-12-04 on crypto's branch `crypto/rfc9001-tests` (webcpporg/crypto#24), as designed.
Two things the lint asked for, which change nothing of the rulings: the labels are
`std::string_view` constants viewed as bytes (`bytes_of`, as `secp256k1_ethereum_test.cpp` does),
not C arrays; the header protection's bit operations are on `unsigned`. Local verification: clang
and gcc-15 natively, wasip2 and wasip3 6 of 6 each; Emscripten 4 of 4 (no OpenSSL there); MSVC
14.3 and 14.5 x64 debug 6 of 6 each; the checks seen failing with one byte of the Retry key and of
A.2's mask changed; the macOS lint and the Linux lint clean.
