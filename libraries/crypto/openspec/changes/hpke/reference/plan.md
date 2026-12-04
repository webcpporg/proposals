---
title: "webcpp::crypto, HPKE (RFC 9180): Implementation Plan"
tags: [webcpp, crypto, hpke, rfc9180, mls, plan]
status: accepted
created: 2026-12-04
---

# webcpp::crypto, HPKE (RFC 9180): Implementation Plan

**Goal:** RFC 9180's HPKE in `webcpp::crypto::public_key_encryption::hpke`, composed from crypto's
X25519 and P-256 agreements, webcpp::hash's HKDF over pieces and crypto's AES-GCM and
ChaCha20-Poly1305, every CFRG vector of those suites passing on every target and OpenSSL's HPKE
agreeing within its limits.

**Architecture:** `../design.md` D1 to D12, R1 to R24, B1 to B15. Four headers, no backend of
its own; the asynchronous forms in `async.hpp`; one new error value.

**Spec:** `../proposal.md`, `../design.md`, `../specs/crypto/spec.md`, `../tasks.md`.

Paths are relative to the library, `libs/crypto/` of the superproject, unless they start with the
superproject's root. `$B2` is `env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2
--user-config=.local/user-config.jam`, run from the superproject's root.

## Global Constraints

- English everywhere, no em dash, no trailer in commits; never edit a generated file (run
  `python3 doc/tables/generate.py`, then `--check`).
- Every public function that computes on a secret holds `secure::timing_guard` first, is
  `noexcept` and returns a `result`; every intermediate secret is a `secure::secret<N>`.
- Nothing allocates; no variable-length input is capped (owner decision 6).

## Task 1: the test data and the error value

Files: the superproject's `.gitmodules`, `third_party/libs/hpke` (cfrg/draft-irtf-cfrg-hpke at
`5f503c5`, shallow), `third_party/Jamfile`, `tools/test/third_party_test.py`,
`CODING-GUIDELINES.md`, `AGENTS.md`, `doc/releases/0.1.0.adoc`; crypto's
`include/webcpp/crypto/error.hpp`, `test/error_test.cpp`, `doc/errors.adoc`.

- [x] Step 1: `/third_party//hpke`, as `/third_party//bips` is:

```jam
path-constant HPKE : libs/hpke ;
.hpke = [ regex.replace $(HPKE) "\\\\" "/" ] ;
.hpke-files = [ glob libs/hpke/test-vectors.json ] ;
alias hpke : : <conditional>@hpke-checked-out : :
    <define>"\"WEBCPP_TEST_HPKE=\\\"$(.hpke)\\\"\""
    [ webcpp.data $(HPKE) ]
    <dependency>$(.hpke-files) ;
explicit hpke ;
```

- [x] Step 2: `error::message_limit_reached = 21`, "the context has sealed or opened as many
  messages as its nonce allows"; `error_test` counts 21 values.

## Task 2: the labeled key derivation

Files: `include/webcpp/crypto/public_key_encryption/hpke/key_derivation.hpp`.

- [x] Step 1: the tags and the concept (D2), then RFC 9180's labeled HKDF over pieces (D4):

```cpp
template <class KeyDerivation>
[[nodiscard]] boost::system::result<void> hpke_labeled_expand(
    std::span<std::uint8_t const, KeyDerivation::hash_size> pseudorandom_key,
    std::span<std::uint8_t const> suite_identifier, std::span<std::uint8_t const> label,
    std::span<std::uint8_t const> application_info,
    std::span<std::uint8_t> output_key_material) noexcept {
    std::array<std::uint8_t, 2> const length_bytes{
        static_cast<std::uint8_t>(output_key_material.size() >> 8U),
        static_cast<std::uint8_t>(output_key_material.size() & 0xffU)};
    auto const expanded = hash::hkdf_expand<typename KeyDerivation::hmac_type>(
        output_key_material, pseudorandom_key,
        {length_bytes, hpke_version_label, suite_identifier, label, application_info});
    if (!expanded) {
        secure::erase_secret(output_key_material);
        return error::backend_failure;
    }
    return {};
}
```

## Task 3: the key encapsulations

Files: `include/webcpp/crypto/public_key_encryption/hpke/key_encapsulation.hpp`.

- [x] Step 1: `basic_encapsulated_key<K>`, the concept `key_encapsulation_mechanism`, the two
  tags with their sizes, `key_derivation_type`, `family_type`, `keypair_type<B>` and
  `public_key_type<B>` (D2, D3, R5, R14).
- [x] Step 2: `detail::hpke_dhkem<K, B>`: `extract_and_expand`, `encapsulate` and `decapsulate`
  with an optional sender, the agreements joined in a secret, the context on the stack.
- [x] Step 3: `derive_from_seed`: X25519's `sk` unclamped (R7), P-256's candidate loop, its verdict
  `p_curve_scalar_valid`'s, declassified; a seed shorter than 32 bytes refused (R6).

## Task 4: the key schedule, the contexts and the suite

Files: `include/webcpp/crypto/public_key_encryption/hpke/context.hpp`,
`include/webcpp/crypto/public_key_encryption/hpke.hpp`, `include/webcpp/crypto.hpp`.

- [x] Step 1: the cipher tags, `suite_cipher`, `sealing_cipher`, `default_backends` and
  `backends<K, C>` (R15), the key schedule (D5):

```cpp
schedule.key_schedule_context[0] = mode;
std::ranges::copy(psk_id_hash->bytes(), schedule.key_schedule_context.begin() + 1);
std::ranges::copy(info_hash->bytes(), schedule.key_schedule_context.begin() + 1 + hash_size);
auto extracted = hpke_labeled_extract<key_derivation>(shared_secret, suite_identifier,
                                                      secret_label, pre_shared_key);
```

- [x] Step 2: `detail::hpke_context_core<Suite>` (the AEAD, the base nonce, the exporter secret,
  the 64-bit sequence number), `sender_context` and `recipient_context`, move-only, wiped.
- [x] Step 3: `suite<K, D, C, Backend>`: the four `begin_sending`, the four `begin_receiving`, the
  four single-shot `seal` and `open` (`requires sealing_cipher<Cipher>`), each name's catch-all
  (R16), `derive_from_seed`; `pre_shared_key`; the free forms; `detail::hpke_access`.

## Task 5: the tests

Files: `test/support/hpke_vectors.hpp`, `test/hpke_vectors_default_test.cpp`,
`test/hpke_vectors_bearssl_test.cpp`, `test/hpke_test.cpp`, `test/hpke_allocation_test.cpp`,
`test/hpke_openssl_test.cpp`, `test/Jamfile`.

- [x] Step 1: the 64 CFRG entries through every path, on the defaults and with BearSSL's AEADs
  (R20); seen failing first with one label changed (576 failed exports).
- [x] Step 2: the four modes, refusals, minimums, sequence limit, Marmot's two recovery-key
  vectors; seen failing first with the pre-shared key's bound at 31 (16 suites).
- [x] Step 3: no allocation and the long inputs against the joined computation (R18).
- [x] Step 4: OpenSSL's HPKE, both directions, every suite and mode (R19).

## Task 6: the asynchronous forms

Files: `include/webcpp/crypto/async.hpp`, `test/hpke_async_test.cpp`.

- [x] Step 1: `detail::hpke_complete`, the members' and the free forms' definitions (R13), the
  browser's refusal (R8).

## Task 7: messages, coverage, the constant-time lane

Files: `test/messages/hpke_*`, `test/msvc/hpke_*`, `test/support/hpke_coverage.hpp`,
`test/timing_coverage_sodium_test.cpp`, `test/timing_coverage_bearssl_test.cpp`,
`test/constant_time/paths.hpp`, `test/constant_time/dudect_test.cpp`, `test/user_globals_test.cpp`.

- [x] Step 1: twelve message tests and their MSVC twins (R23).
- [x] Step 2: every HPKE function's guard on libsodium and BearSSL.
- [x] Step 3: HPKE's two paths (R22) and dudect's key schedule with its A/A control.

## Task 8: the page and the delivery

Files: `doc/public_key_encryption.adoc`, `doc/async.adoc`, `doc/overview.adoc`,
`doc/secret_key_encryption.adoc`, `doc/changelog.adoc`, `doc/tables/crypto.json`, `README.md`,
`example/hpke_base.cpp`, `example/hpke_base.expected`, `example/Jamfile`.

- [x] Step 1: the guide's HPKE section with D12's table; the example; `crypto.json` (the
  namespace's row, the operation, the use case, the twelve fixes, the lane's path); the generated
  files rerun.
- [ ] Step 2: every lane, the pull requests, the merges, the superproject's gitlink.
