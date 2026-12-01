# crypto pem-forward Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `crypto::decode` of a PEM format forwards to `codecs::decode`, which after codecs'
`over-in-place` decodes in place with no heap; crypto's two-step `detail::decode_pem` goes; every
input past a pair's decode bound is codecs' `input_too_long` on every path (codecs' owner decision
29), and each pair's largest valid input is pinned to decode.

**Architecture:** one task, Task P1, run in codecs' `over-in-place` stream after its Task 4 and
before its Tasks 5 (the superproject) and 6 (the delivery), which deliver this change too. The
stream's paths, commands, lanes, lint step, preflight and Global Constraints are codecs' plan's
(`libraries/codecs/openspec/changes/over-in-place/reference/plan.md`), binding here.

**Tech Stack:** as codecs' plan, plus crypto's backends (libsodium, BearSSL, OpenSSL 3.5.9,
libsecp256k1, the superproject's pins) and node's WebCrypto on Emscripten.

**Spec:** this change, `libraries/crypto/openspec/changes/pem-forward/` (`design.md` R1 to R6,
`specs/crypto/spec.md`, binding), codecs' `over-in-place` (its design D2, D3, D5, owner decision 29), crypto's
`formats` design R24, R35, R37.

**Decided:** codecs' Q1 is answered B (codecs' owner decision 29, 2026-11-30): the core refuses
every input past a value codec's decode bound with `codecs::error::input_too_long`, directly and
through `over`. Every `formats` test listed in Step 1 that expected crypto's error for such an
input now expects `input_too_long`. codecs' Q2 (the 4096 cap) does not touch crypto (its largest
bound is 138).

---

### Task P1: crypto's PEM decode forwards to codecs

Model tier: standard. Size: M.

**Files:** (as `formats` built them; the codecs plan's preflight re-reads them)
- Modify: `libs/crypto/include/webcpp/crypto/formats.hpp`
- Modify: `libs/crypto/test/formats_pem_test.cpp`, `formats_verbs_test.cpp`, the curves' tests
  listed in Step 1, `test/support/format_checks.hpp` (the heap difference, if it states it; the new
  `check_largest_input`), the fuzz targets of `test/fuzz/`, the timing coverage tests that name
  `decode_pem`
- Modify: the guide's formats chapter and errors page (its error tables: `input_too_long`, category
  `webcpp.codecs`, for every input past a pair's bound, DER, raw and PEM), the changelog's source
  entry, and `doc/tables/crypto.json` where it lists `decode_pem` or an error per format; the
  generated files rerun

**Interfaces:**

```cpp
namespace webcpp::crypto {
// Checks the pair as before (formats' Task 4), then:
template <class Value, class Format, class Input>
[[nodiscard]] codecs::result<Value> decode(Format const& format, Input const& input) noexcept {
    // ... the pair's check, unchanged ...
    static_assert(noexcept(codecs::decode<Value>(format, input)),
                  "webcpp::crypto: a decode of a crypto format allocates nothing and cannot throw: "
                  "the inner format states max_decode_input_size");
    return codecs::decode<Value>(format, input);
}
}
// Removed: crypto::detail::decode_pem.
```

- [ ] **Step 1: Write the failing tests.**
  - `formats_pem_test.cpp` over the toy: under the counter, `codecs::decode<toy_key>(pem(spki),
    std::string_view)` and `codecs::decode<toy_keypair>(pem(pkcs8), std::string_view)` allocate
    nothing (the assertion that it allocated, "the documented difference", is removed); the
    16-byte "version 2" `pkcs8` decodes through both verbs; 17 bytes are
    `codecs::error::input_too_long` through both (owner decision 29); the 294-byte payload under `PUBLIC KEY`
    `input_too_long` through both, the counter zero, and the same 294 bytes given directly to
    `crypto::decode<toy_key>(spki, der)` also `input_too_long`; the armor of no bytes still the toy's
    `invalid_encoding` (the value codec's own refusal of 0 bytes); `pem(pkcs8)`'s decode records
    the erase of codecs' intermediate (12 or 16 bytes) through secure's
    `WEBCPP_SECURE_TEST_WIPE_RECORD`; `crypto::decode` and `codecs::decode` give the same values
    and errors on every text of the test (unchanged rule);
    `static_assert(noexcept(codecs::decode<toy_key>(formats::pem(formats::spki), std::string_view{})))`.
  - The curves' PEM cases: P-256's RSA public key PEM (Review Focus 5) `input_too_long` through
    both verbs with no heap; Ed25519's OpenSSL PEM of a private key through `codecs::decode` with
    no heap (the spec's scenario).
  - Every `formats` test that expects crypto's error for a direct input longer than its pair's
    bound (from `formats`' plan, Tasks 4 to 10, by name as built; the preflight confirms the
    names) now expects `codecs::error::input_too_long`:
    - `formats_verbs_test.cpp` (Task 4, the toy): an over-long direct input of each toy pair
      (13 bytes of `spki`, 17 of `pkcs8`, 9 of `raw`) - a new assertion where `formats` asserted
      none, an `invalid_encoding` where it did.
    - `formats_pem_test.cpp` (Task 4): the toy's 17-byte `pkcs8` payload and the 294-byte payload
      (above).
    - `formats_ed25519_sodium_test.cpp` (Task 6): the version-2 PKCS#8 (`30 53 02 01 01 ...`, 83
      bytes, bound 48), directly and through `pem(pkcs8)`; the same case on OpenSSL in
      `formats_25519_openssl_oracle_test.cpp` (as renamed by Task 6), the spec's "PKCS#8 version 2
      is refused" on both backends.
    - `formats_x25519_sodium_test.cpp` (Task 7): Wycheproof `x25519_asn_test.json`'s invalid
      SPKI and PKCS#8 cases longer than 44 and 48 bytes, and `x25519_pem_test.json`'s whose DER
      is; the test computes the expected error from the case's length.
    - `p256_formats_bearssl_test.cpp` (Task 8): the PKCS#8 with `[0] parameters` (150 bytes,
      bound 138; the 67-byte one stays `invalid_encoding`); Wycheproof `ecdh_secp256r1_ecpoint_test.json`'s
      invalid points longer than 65 bytes (the others stay `invalid_public_key`); the RSA SPKI
      PEM and its DER (Review Focus 5); its DER section's `ecdsa_secp256r1_sha256_test.json`
      cases longer than 72 bytes (the others keep `invalid_signature`).
    - `p256_wycheproof_bearssl_test.cpp` (Task 8, DER through the format): its cases longer than
      72 bytes.
    - `p256_webcrypto_oracle_test.cpp` (Task 8, Emscripten) and `p256_openssl_oracle_test.cpp`
      (native): the 150-byte PKCS#8 of the spec's "A P-256 key from WebCrypto".
    - `secp256k1_formats_test.cpp` (Task 10): Wycheproof `ecdsa_secp256k1_sha256_test.json`'s keys
      through `raw` and `spki` longer than 65 and 88 bytes; `secp256k1_der_test.cpp` (Task 10):
      `ecdsa_secp256k1_sha256_bitcoin_test.json`'s DER cases longer than 72 bytes.
    - The fuzz targets of `test/fuzz/` (Tasks 5 to 10): each that asserts crypto's error for any
      refused input expects `input_too_long` for an input past its pair's bound.
    Where a test reads its expected error from a file (Wycheproof), it derives `input_too_long`
    from the case's length against `crypto::formats::max_decode_input_size<F, T>`, never by a
    list of case ids.
  - The acceptance contract (R2a): `format_checks.hpp` gains
    `template <class Format, class Value> void check_largest_input(Format, std::span<std::uint8_t const> largest)`
    (the input is exactly `max_decode_input_size<Format, Value>` long and decodes, directly and,
    for `spki` and `pkcs8`, through `pem(F)` by both verbs; one byte appended is `input_too_long`
    on every path); called for every pair that decodes, in `formats_verbs_test.cpp` (the toy, its
    16-byte "version 2" `pkcs8`), `formats_ed25519_sodium_test.cpp`, `formats_x25519_sodium_test.cpp`,
    `p256_formats_bearssl_test.cpp` (and its OpenSSL twin) and `secp256k1_formats_test.cpp`, with
    the inputs of the spec's scenario (a DER signature of 72 bytes is one whose r and s both
    have their high bit set, 33 bytes each; a public key's largest `raw` and `spki` are the
    uncompressed forms).
  - A message test `decode_not_noexcept` (crypto's message layout, its `crypto.json` entry and
    MSVC twin where crypto builds one): a toy pair of the test's own whose value codec states no
    `max_decode_input_size`, its `pem_t` decoded through `crypto::decode` from a
    `std::string_view`, stops at R3's `static_assert` (if `formats`' R37 check fires first for such
    a pair, the test pins the order: R37's message first, and R3's is then pinned with a pair
    whose bound is above 4096).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//formats_pem libs/crypto/test//formats_verbs`:
  with codecs' Tasks 1 to 4 in place the direct tests already give `input_too_long` (the core's
  refusal) and the heap assertions flip, so the old expectations fail; the PEM errors still come
  from `detail::decode_pem` (`invalid_encoding`) and the message test compiles. Every curve test
  listed above fails on its old expectation until Step 1's edits.
- [ ] **Step 3: Implement** the forward and the `static_assert`; delete `detail::decode_pem` and
  every name only it used; the guide (formats chapter: PEM decodes in place through codecs, the
  "documented difference" removed; errors page's tables: `codecs::error::input_too_long` for any
  input past a pair's bound, DER, raw or PEM, and the bound of each pair beside it), the
  changelog's source entry (`* Changed PEM decode: through codecs' over, in place; an input past a
  format's bound is codecs' input_too_long on every path.`), `crypto.json` and its generated
  files through `generate.py`.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example`; the doc;
  `generate.py --check`; MSVC 14.3 and 14.5 x64 debug over `libs/crypto/test//formats_pem` and
  every test file listed in Step 1; arm64 14.5 over crypto's timing set (a guarded function removed);
  `$W/heavy.sh codecs-over $W/codecs-over/ct-run/linux.sh crypto constant-time` (the secret PEM
  paths now through codecs' `over`) and `... crypto fuzz` (the PEM targets; a target that
  asserted `invalid_encoding` for a long payload asserts `input_too_long`). Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: PEM decodes through codecs' over in place; the two-step decode_pem removed`. Lint step.

**Lanes:** the five local lanes, the doc, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's timing set,
crypto's constant-time and fuzz lanes.
