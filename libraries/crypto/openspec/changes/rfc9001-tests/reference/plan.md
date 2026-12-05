---
title: "webcpp::crypto, RFC 9001 Appendix A interop tests: Implementation Plan"
tags: [webcpp, crypto, gcm, aes, quic, rfc9001, tests, plan]
status: accepted
created: 2026-12-04
---

# webcpp::crypto, RFC 9001 Appendix A interop tests: Implementation Plan

**Goal:** RFC 9001 Appendix A.1 to A.4 reproduced byte for byte by crypto's public API on
OpenSSL, on BearSSL with ctaes, and on the defaults, on every target each builds on.

**Architecture:** tests only (`../design.md` R1 to R9). One header of vectors, one header of
checks templated on the AEAD and the block cipher, three programs, their Jamfile lines and the
capability table's evidence.

**Spec:** `../proposal.md`, `../design.md`, `../specs/crypto/spec.md`, `../tasks.md`.

Paths are relative to the library, `libs/crypto/` of the superproject. `$B2` is
`env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam`,
run from the superproject's root.

## Global Constraints

- English everywhere, no em dash, no trailer in commits; never edit a generated file (run
  `python3 doc/tables/generate.py`).
- Every vector is copied from https://www.rfc-editor.org/rfc/rfc9001.txt and names its section;
  a script checks that every hex string of the vectors' header occurs in the RFC's text.
- No public function is added (R1); nothing goes to known-failures.

## Task 1: the vectors and the checks

Files: `test/support/quic_rfc9001_vectors.hpp`, `test/support/quic_rfc9001.hpp`.

- [ ] Step 1: the vectors: section 5.2's salt, the connection ID, A.1's five HkdfLabels and
  secrets, A.2's CRYPTO frame (PADDING to 1,162 bytes), header, sample, mask and packet, A.3's
  payload, header, sample, mask and packet, A.4's Retry packet, section 5.8's key and nonce.
- [ ] Step 2: the checks, HKDF-Expand-Label as pieces:

```cpp
template <std::size_t N>
std::array<std::uint8_t, N> expand_label(std::span<std::uint8_t const> secret,
                                         std::span<std::uint8_t const> label) {
    hkdf_label const info(N, label);  // {length, label length, "tls13 ", label, 0}
    auto const info_pieces = info.pieces();
    std::array<std::uint8_t, N> output{};
    auto const expanded =
        webcpp::hash::hkdf_expand<webcpp::hash::hmac_sha2_256>(output, secret, info_pieces);
    require(BOOST_TEST(expanded.has_value()));
    return output;
}
```

  and the header protection's mask on one public AES block (R2):

```cpp
template <class Block>
std::array<std::uint8_t, 5> header_protection_mask(std::span<std::uint8_t const> hp,
                                                   std::span<std::uint8_t const> sample) {
    auto cipher = Block::from_key(hp);
    require(BOOST_TEST(cipher.has_value()));
    std::array<std::uint8_t, 16> block{};
    std::copy_n(sample.begin(), block.size(), block.begin());
    require(BOOST_TEST(cipher->encrypt(block).has_value()));
    std::array<std::uint8_t, 5> mask{};
    std::copy_n(block.begin(), mask.size(), mask.begin());
    return mask;
}
```

  then `protect` and `unprotect` (R5), `check_keys`, `check_client_initial`,
  `check_server_initial`, `check_tampered_initial`, `check_retry` (R6) and `check_appendix_a`.

## Task 2: the programs

Files: `test/quic_rfc9001_openssl_test.cpp`, `test/quic_rfc9001_bearssl_test.cpp`,
`test/quic_rfc9001_default_test.cpp`, `test/Jamfile`.

- [ ] Step 1: the three programs and their lines (R3):

```jam
crypto-run quic_rfc9001_openssl : quic_rfc9001_openssl_test.cpp
  : <library>/webcpp/crypto//openssl : native wasip2 wasip3 ;
crypto-run quic_rfc9001_bearssl : quic_rfc9001_bearssl_test.cpp
  : <library>/third_party//bearssl <library>/third_party//ctaes ;
crypto-run quic_rfc9001_default : quic_rfc9001_default_test.cpp
  : <library>/webcpp/crypto//gcm-default <library>/webcpp/crypto//aes_block-default ;
```

- [ ] Step 2: seen failing: one byte of the Retry key and of A.2's mask changed, the program
  fails on exactly those checks; restored, it passes.
- [ ] Step 3: `$B2 toolset=clang` natively, then `toolset=clang-wasip2`, `clang-wasip3` and
  `emscripten`, each program with and without exceptions.

## Task 3: the capability table

- [ ] `doc/tables/crypto.json`: `quic_rfc9001_openssl` under `gcm` and `aes_block` on OpenSSL,
  `quic_rfc9001_bearssl` under `gcm` on BearSSL and `aes_block` on ctaes (R8);
  `python3 doc/tables/generate.py`, then `--check`.

## Task 4: local verification

- [ ] clang-format and clang-tidy on the new files (macOS), the Linux lint through `heavy.sh`
  (`--files` with the new sources), the MSVC lane once on the three programs (14.3 and 14.5 x64).

## Task 5: delivery

- [ ] crypto's pull request and proposals' pull request; their CI green; merged. Then, once
  webcpp#65 is merged, the superproject's pull request moving `libs/crypto` to the merge, its CI
  green, merged; `tasks.md` ticked and the status written back.
