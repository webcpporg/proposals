# crypto one-verb Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `codecs::encode` and `codecs::decode` are crypto's verbs (owner decision 29, codecs'
owner decision 31): `crypto::encode` and `crypto::decode` are removed with no alias and every
caller migrated; crypto's check (`formats`' D3) is its declaration to codecs,
`codecs::value_formats`, its sentences unchanged; `formats::pem_t<F>` is codecs' over of
`basic_armor<detail::pem_label<F>>`, so no verb can write or read another label, and a PEM
result's capacity is exact; every PEM decode is codecs' `over` in place, `detail::decode_pem`
gone; every input past a pair's decode bound is codecs' `input_too_long` on every path (codecs'
owner decision 29), and each pair's largest valid input is pinned to decode.

**Architecture:** four tasks, C1 to C4, run in codecs' `one-verb` stream after its Task 6 and
before its Tasks 7 (the superproject) and 8 (the delivery), which deliver this change too. Each
task leaves crypto green over codecs' branch head: C1 moves the PEM decode onto codecs and the
over-long inputs onto `input_too_long` (codecs' Tasks 1 and 2 already make `formats`' tests of
those fail); C2 declares crypto's types to codecs, puts `pem_t` on `basic_armor` and the members
on codecs' verbs, crypto's verbs shrinking to forwards; C3 migrates every caller and deletes the
verbs; C4 is the page and the tables. The stream's paths, commands, lanes, lint step, preflight
and Global Constraints are codecs' plan's
(`libraries/codecs/openspec/changes/one-verb/reference/plan.md`), binding here.

**Tech Stack:** as codecs' plan, plus crypto's backends (libsodium, BearSSL at the fork's `ae63032`,
OpenSSL 3.5.9, libsecp256k1, the superproject's pins) and node's WebCrypto on Emscripten.

**Spec:** this change, `libraries/crypto/openspec/changes/one-verb/` (`design.md`: owner decision
29, approaches, D1 to D6, R1 to R15; `specs/crypto/spec.md`, binding); codecs' `one-verb` (its
owner decisions 28 to 31, D2, D3, D5, D9 to D11, R20, R21, R23, R24); crypto's `formats` design D2,
D3, D13, R18, R20, R24, R35, R37 and owner decisions 1, 16 and 23, as built.

**Decided:** one verb (owner decision 29, 2026-12-02); codecs' Q1 answered B (codecs' owner
decision 29): every input past a value codec's decode bound is `codecs::error::input_too_long`,
directly and through `over`; codecs' Q2 (the 4096 cap) does not touch crypto (its largest bound is
138); the label's mechanism is codecs' R23. Nothing is open. The public names codecs adds
(`value_formats`, `format_list`, `direction`, `check_conversion`, `basic_armor`) are
owner-approved (2026-12-02, "Quanto aos nomes, podem ficar assim").

## As built (2026-12-03)

The plan below is kept as it was run; codecs' plan's pre-flight findings F1 to F21, the
controller's rulings and the design's "As built" notes govern where the build differs:

- The generator is `python3 libs/crypto/doc/tables/generate.py` (F2), run by every task that
  adds a message test or changes one's text, with its `fixes` entry in `crypto.json`.
- `pem_decode_from_bytes` moved to codecs' R25 text in C1, not C2 (F1).
- Ed25519's version-2 PKCS#8 is `30 51 ...`, 83 bytes (`30 53` would be 85); RFC 8410 section
  10.3's version 2 is 116 bytes of DER; both `input_too_long` through every verb (F3, the final
  review's B1; the design's "Deferred: PKCS#8 v2").
- The members are defined in the four `curves/<curve>/formats.hpp` and, for the signatures, in
  `formats.hpp`; the curve headers hold declarations only and changed only in Doc Comments (F7).
- The resource member: `raw` and `pkcs8` from bytes `input_too_long` past their bound (F5); its
  PEM result `codecs::secret_bytes<formats::max_decode_input_size<formats::pkcs8_t, basic_keypair>>`;
  a composition refused with crypto's three-format sentence (C2's fix round) and a PEM from bytes
  with crypto's text sentence (the final review's B2).
- `pem` of a format that is no DER key returns `detail::refused_pem_t`, so that `pem`'s message is
  the build's only error through every verb on crypto's types (B3); `other_armor_v` compares a
  `basic_armor`'s label by its value through the base format.
- The timing set is six targets (`timing`, `timing_sodium`, `timing_coverage_{sodium,bearssl,secp256k1,openssl}`);
  no timing coverage test named `decode_pem` (F13).
- The JWK room's stand-in is declared on `toy_jwk_key` (F8); the table test's armor compositions
  follow F9; seven files C2's list missed were changed in C2 (F6).
- The removal tests build with `-fno-spell-checking` (F11).

## Global Constraints (in addition to codecs' plan's)

- Every name removed is removed with no alias, no using-declaration and no deprecation shim.
- crypto's sentences keep their texts verbatim (each message test's expected text unchanged but
  for its call); the list's and "no value_codec" messages become codecs' (codecs' D10).
- Generated files (`doc/generated/*`, `doc/llms.txt`, the capability tables' outputs) are
  regenerated by `python3 libs/crypto/doc/tables/generate.py` (as built), never edited.
- `include/webcpp/crypto/curves/*.hpp` (the curves' own headers) and
  `detail/format_members.hpp` stay free of codecs' headers (`formats`' R14).
- A test's expected `input_too_long` for a vector read from a file (Wycheproof) is derived from
  the case's length against `crypto::formats::max_decode_input_size<F, T>`, never from a list of
  case ids.

## Review Focus

1. **crypto's diagnostics through codecs' verbs, one error each.** `der` on an Ed25519, a BIP340
   and a recoverable signature; `raw(xonly)` decoded into a `secp256k1::public_key` (and encoded:
   it builds); `pkcs8` on WebCrypto-held Ed25519 and P-256 key pairs and `raw` on an X25519 one;
   a curve's formats header missing; a `forms_of` without the default form; `pkcs8` on a public
   key; `codecs::formats::hex` on a key; each through `codecs::encode`, `codecs::encode(...,
   std::span<std::uint8_t>)`, `codecs::decode<T>`, the member, and secp256k1's key pair decode
   with a resource. Expected: crypto's sentence (in `formats.hpp`) or codecs' list message (in
   codecs' header, the list printed as `webcpp::codecs::format_list<...>`), the build's only
   error. Task C2.
2. **The label.** `codecs::encode(formats::pem(formats::spki), key)` and the member: `PUBLIC KEY`;
   `codecs::over{codecs::formats::armor("CERTIFICATE"), formats::spki}` and
   `codecs::over{codecs::formats::basic_armor<detail::pem_label<formats::pkcs8_t>>{}, formats::spki}`
   through every verb: crypto's PEM sentence. Task C2.
3. **The capacities.** Every PEM pair's default result type: `text<113>`, `secret_text<119>`,
   `text<178>` (`text<134>` compressed), `secret_text<241>`, `text<174>` (`text<130>`
   compressed), `secret_text<237>`, each full for the pair's longest PEM. Task C2.
4. **PEM through codecs.** An RSA public key's PEM under `PUBLIC KEY` (294 bytes of DER) given to
   `codecs::decode<p256::public_key>(pem(spki), text)` and to the member; the same DER directly to
   `codecs::decode<p256::public_key>(spki, der)`. Expected: all `input_too_long`, none allocates,
   no write past 138 bytes. Task C1.
5. **The resource member.** `secp256k1::keypair::decode(formats::pem(formats::pkcs8), text,
   &arena)` with a valid PEM (the context from the arena, nothing from the heap), a payload of 136
   bytes (`input_too_long`, as `codecs::decode` gives), a bad base64 symbol (the armor's error);
   with `formats::spki` (codecs' list message). Tasks C1 and C2.
6. **Nothing left.** `grep -rnE 'crypto::(encode|decode)\b|decode_pem|pem_armor_of|fixes_pem_label|refuse_pair|pair_accepted|pem_label_v'`
   over libs/crypto: only the message tests that pin the removal. Task C3.

## The files

| File | Holds | Task |
| --- | --- | --- |
| `include/webcpp/crypto/formats.hpp` | the verbs' forward of PEM (C1), the declaration and `pem_t` (C2), the verbs deleted (C3) | C1, C2, C3 |
| `include/webcpp/crypto/curves/secp256k1/formats.hpp` | the key pair decode with a resource | C1, C2 |
| `include/webcpp/crypto/detail/format_members.hpp`, `detail/signature.hpp`, the curves' headers' member definitions | the members on codecs' verbs | C2 |
| `test/formats_pem_test.cpp`, `formats_verbs_test.cpp`, `support/format_checks.hpp`, the curves' formats tests, `test/fuzz/*` | the errors, in place, the largest input | C1 |
| `test/formats_table_test.cpp`, `formats_stand_in_test.cpp`, `test/messages/*`, `test/msvc/*` | the declaration, the label, the capacities, the diagnostics | C2 |
| every file of the C3 list | the migration | C3 |
| `README.md`, `doc/*.adoc`, `doc/tables/crypto.json`, `doc/generated/*`, `doc/llms.txt`, `doc/changelog.adoc` | the page | C4 |

---

### Task C1: PEM decodes through codecs' over in place, and the error past the bound

Model tier: standard. Size: M.

**Files:** (as `formats` built them; codecs' preflight re-reads them)
- Modify: `libs/crypto/include/webcpp/crypto/formats.hpp`,
  `libs/crypto/include/webcpp/crypto/curves/secp256k1/formats.hpp`
- Modify: `libs/crypto/test/formats_pem_test.cpp`, `formats_verbs_test.cpp`, the curves' tests
  listed in Step 1, `test/support/format_checks.hpp` (`check_largest_input`), the fuzz targets of
  `test/fuzz/`, the timing coverage tests that name `decode_pem`

**Interfaces:**

```cpp
namespace webcpp::crypto {
// crypto::decode, until Task C3 deletes it: the pair's check as built, then every format through
// codecs; a PEM of crypto's pair still with its inner format's label (removed in C2 with pem_t).
template <class Value, class Format, class Input>
[[nodiscard]] codecs::result<Value> decode(Format const& format, Input const& input) noexcept(
    detail::decode_is_noexcept<Value, Format, Input>());
//   ... the check ...
//   if constexpr (detail::fixes_pem_label_v<Format, Value>)
//       return codecs::decode<Value>(Format{detail::pem_armor_of<Value>(format), format.inner}, input);
//   else return codecs::decode<Value>(format, input);
// detail::decode_is_noexcept: codecs' verb's answer, the PEM branch through the fixed-label format.
}
// Removed: detail::decode_pem, decode_pem_with, decode_pem_into, decodes_in_place_v,
// states_decode_bound_v, pem_decode_is_noexcept, pem_text, pem_text_view, decode_pem's buffer type.

// curves/secp256k1/formats.hpp, basic_keypair::decode(format, input, memory_resource), the PEM path:
//   auto der = codecs::decode<codecs::secret_bytes<135>>(format.outer, input);  // no heap, wiped
//   if (!der) return der.error() == codecs::error::output_too_small
//                        ? codecs::error::input_too_long : der.error();      // design R13
//   return detail::secp256k1_keypair_of_pkcs8<Backend>(der->view(), memory_resource);
```

- [ ] **Step 1: Write the failing tests.** New and changed assertions call codecs' verbs (Task C3
  migrates the rest).
  - `formats_pem_test.cpp` over the toy: under the counter, `codecs::decode<toy_key>(pem(spki),
    std::string_view)` and `codecs::decode<toy_keypair>(pem(pkcs8), std::string_view)` allocate
    nothing (the assertion that codecs' path allocated, "the documented difference", is removed);
    the 16-byte "version 2" `pkcs8` decodes; 17 bytes are `codecs::error::input_too_long` through
    `crypto::decode`, `codecs::decode` and the member; the 294-byte payload under `PUBLIC KEY`
    `input_too_long`, the counter zero, and the same 294 bytes given directly to
    `codecs::decode<toy_key>(spki, der)` also `input_too_long`; the armor of no bytes still the
    toy's `invalid_encoding`; `pem(pkcs8)`'s decode records the erase of codecs' intermediate (12
    or 16 bytes) through secure's `WEBCPP_SECURE_TEST_WIPE_RECORD`; `crypto::decode` and
    `codecs::decode` give the same values and errors on every text of the test (as built);
    `static_assert`s that `codecs::decode` of each PEM pair of the toy and of every curve but a
    secp256k1 key pair is `noexcept`, and that a secp256k1 key pair's is not (R10).
  - The curves' PEM cases: P-256's RSA public key PEM (Review Focus 4) `input_too_long` through
    `codecs::decode` and the member with no heap; Ed25519's OpenSSL PEM of a private key through
    `codecs::decode` with no heap and the 48-byte intermediate wiped.
  - Every `formats` test that expects crypto's error for a direct input longer than its pair's
    bound now expects `codecs::error::input_too_long` (by name as built; the preflight confirms):
    - `formats_verbs_test.cpp` (the toy): an over-long direct input of each toy pair (13 bytes of
      `spki`, 17 of `pkcs8`, 9 of `raw`).
    - `formats_pem_test.cpp`: the toy's 17-byte `pkcs8` payload and the 294-byte payload.
    - `formats_ed25519_sodium_test.cpp`: the version-2 PKCS#8 (`30 51 02 01 01 ...`, 83 bytes,
      bound 48), directly and through `pem(pkcs8)`; the same case on OpenSSL in
      `formats_25519_openssl_oracle_test.cpp`.
    - `formats_x25519_sodium_test.cpp`: Wycheproof `x25519_asn_test.json`'s invalid SPKI and
      PKCS#8 cases longer than 44 and 48 bytes, and `x25519_pem_test.json`'s whose DER is.
    - `p256_formats_bearssl_test.cpp`: the PKCS#8 with `[0] parameters` (150 bytes; the 67-byte
      one stays `invalid_encoding`); `ecdh_secp256r1_ecpoint_test.json`'s invalid points longer
      than 65 bytes; the RSA SPKI PEM and its DER; its DER section's cases longer than 72 bytes.
    - `p256_wycheproof_bearssl_test.cpp`: its cases longer than 72 bytes.
    - `p256_webcrypto_oracle_test.cpp` (Emscripten) and `p256_openssl_oracle_test.cpp`: the
      150-byte PKCS#8.
    - `secp256k1_formats_test.cpp`: `ecdsa_secp256k1_sha256_test.json`'s keys through `raw` and
      `spki` longer than 65 and 88 bytes; `secp256k1_der_test.cpp`:
      `ecdsa_secp256k1_sha256_bitcoin_test.json`'s DER cases longer than 72 bytes.
    - The fuzz targets of `test/fuzz/`: each that asserts crypto's error for a refused input
      expects `input_too_long` for an input past its pair's bound.
  - The acceptance contract (R9): `format_checks.hpp` gains
    `template <class Format, class Value> void check_largest_input(Format, std::span<std::uint8_t const> largest)`
    (the input is exactly `max_decode_input_size<Format, Value>` long and decodes, directly and,
    for `spki` and `pkcs8`, through `pem(F)` by `codecs::decode` and the member; one byte appended
    is `input_too_long` on every path); called for every pair that decodes, in
    `formats_verbs_test.cpp` (the toy, its 16-byte "version 2" `pkcs8`),
    `formats_ed25519_sodium_test.cpp`, `formats_x25519_sodium_test.cpp`,
    `p256_formats_bearssl_test.cpp` and `secp256k1_formats_test.cpp`, with the inputs of the
    spec's scenario (a DER signature of 72 bytes is one whose r and s both have their high bit
    set, 33 bytes each; a public key's largest `raw` and `spki` are the uncompressed forms).
  - secp256k1's key pair decode with a resource (Review Focus 5) in `secp256k1_formats_test.cpp`:
    a valid PEM (the arena gives the context, the global counter zero), 136 bytes of payload
    (`input_too_long`, equal to `codecs::decode`'s), a bad base64 symbol (the armor's
    `invalid_character`), the DER buffer wiped (the wipe record).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//formats_pem libs/crypto/test//formats_verbs`:
  with codecs' Tasks 1 to 6 in place the direct tests give `input_too_long` and the heap
  assertions flip, so the old expectations fail; the PEM errors through `crypto::decode` still
  come from `detail::decode_pem` (`invalid_encoding`).
- [ ] **Step 3: Implement** the forward and the resource member's PEM path; delete
  `detail::decode_pem` and every name only it used.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example`; MSVC 14.3
  and 14.5 x64 debug over `libs/crypto/test//formats_pem` and every test file listed in Step 1;
  arm64 14.5 over crypto's timing set (a guarded function removed);
  `$W/heavy.sh one-verb $W/one-verb/ct-run/linux.sh crypto constant-time` (the secret PEM paths now
  through codecs' `over`) and `... crypto fuzz`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: PEM decodes through codecs' over in place, the two-step decode_pem removed; an input past a pair's bound is input_too_long on every path`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's timing set, crypto's
constant-time and fuzz lanes.

---

### Task C2: crypto's types declared to codecs, PEM's label in its type, the members on codecs' verbs

Model tier: most capable (the declaration's order and the diagnostics on four compilers). Size: L.

**Files:**
- Modify: `libs/crypto/include/webcpp/crypto/formats.hpp`, `detail/format_members.hpp`,
  `detail/signature.hpp`, `curves/ed25519.hpp`, `curves/x25519.hpp`, `curves/p256.hpp`,
  `curves/secp256k1.hpp` (the members' definitions, wherever `formats` placed them),
  `curves/secp256k1/formats.hpp`, `test/support/formats_toy.hpp`
- Modify: `libs/crypto/test/formats_table_test.cpp`, `formats_stand_in_test.cpp`,
  `formats_verbs_test.cpp`, `formats_pem_test.cpp`, `formats_before_after_test.cpp`
- Modify (each `.cpp` and its MSVC twin `test/msvc/<name>/app.cpp`): the message tests
  `der_on_ed25519`, `der_on_recoverable`, `der_on_schnorr`, `xonly_into_public_key`,
  `decode_refusal_reason_toy`, `refusal_reason_toy`, `pkcs8_on_asynchronous_ed25519`,
  `pkcs8_on_asynchronous_p256`, `raw_on_asynchronous_x25519`, `ed25519_formats_header_missing`,
  `x25519_formats_header_missing`, `format_header_missing_toy`, `forms_without_default` (the call
  becomes codecs'; the text and `@webcpp/crypto/formats.hpp` unchanged); `format_refused_toy`,
  `keypair_decode_resource_spki` (codecs' list message at
  `@webcpp/codecs/detail/core/contract.hpp:*`, the list as `webcpp::codecs::format_list<...>`,
  the PEM entry as `webcpp::codecs::over<webcpp::codecs::formats::basic_armor<webcpp::crypto::detail::pem_label<...>>, ...>`);
  `pem_decode_from_bytes` (codecs' R25 sentence "webcpp::codecs: this value codec decodes from
  text: a std::string_view, or a contiguous sized range of char")
- Create (each with its MSVC twin): `test/messages/pem_other_armor/` (`codecs::encode` of
  `codecs::over{codecs::formats::armor("CERTIFICATE"), formats::spki}` on a P-256 key: "webcpp::crypto:
  a key's PEM is formats::pem(formats::spki) or formats::pem(formats::pkcs8), whose label is the
  inner format's"), `test/messages/pem_other_basic_armor/` (the decode of
  `over<basic_armor<pem_label<pkcs8_t>>, spki_t<>>`, the same sentence), `test/messages/member_der_on_ed25519/`
  (`signature.encode(formats::der)`, the reason's sentence), `test/messages/foreign_format_on_key/`
  (`codecs::encode(codecs::formats::hex, key)`, codecs' list message); their lines in
  `test/messages/Jamfile`, `test/msvc/Jamfile` and wherever `crypto.json` lists message tests

**Interfaces:**

```cpp
// formats.hpp
namespace webcpp::crypto::detail {
template <class Inner> struct pem_label;                       // PUBLIC KEY for spki_t<Form>, PRIVATE KEY for pkcs8_t
}
// detail::format_list is deleted, with no alias; detail::all_formats and every formats_of name
// codecs::format_list.
namespace webcpp::crypto::formats {
template <class Inner>
using pem_t = codecs::over<codecs::formats::basic_armor<detail::pem_label<Inner>>, Inner>;
}
namespace webcpp::codecs {
template <class T>
    requires(crypto::detail::curve_of_v<T> != crypto::detail::curve_id::none)
struct value_formats<T> {
    using formats = /* crypto::detail::formats_of_t<T>, or codecs::format_list<> when void */;
    template <class Format>
    static constexpr bool has_format = /* !crypto::detail::format_refused<Format, T, formats> */;
    template <class Format, codecs::direction Direction>
    static constexpr bool has_reason = /* design D2's five reasons, in order */;
    template <class Format, codecs::direction Direction>
    static constexpr void refuse() noexcept;   // the formats-header sentences, forms_of's,
                                               // refuse_for_reason's four, the PEM armor's
};
}
// Deleted in C2: detail::pair_accepted, detail::refuse_pair, detail::checked_by_crypto_v,
// detail::fixes_pem_label_v, detail::pem_armor_of, detail::pem_inner, detail::pem_label_v,
// detail::format_list. crypto::encode and crypto::decode become one-line forwards to codecs'
// verbs (deleted in C3); detail::encode_is_noexcept and decode_is_noexcept answer codecs' verbs.
// The members: return codecs::encode(format, *this); return codecs::decode<T>(format, input).
// secp256k1's basic_keypair::decode(format, input, memory_resource) begins with
// codecs::check_conversion<codecs::direction::decode, basic_keypair, Format>().
```

- [ ] **Step 1: Write the failing tests.**
  - `formats_table_test.cpp`: over `detail::all_formats` and every type, `codecs::encodable` and
    `codecs::decodable` true exactly for the table's pairs (as built), and also for
    `codecs::over<codecs::formats::base64_t, formats::spki_t<>>` of every public key and false for
    `codecs::over<codecs::formats::armor_t, F>` of every pair and for `codecs::formats::hex_t` of
    every type; the PEM result types of Review Focus 3, each full; `formats::pem(F)` is a
    `pem_t<F>` whose armor's label is `pem_label<F>::value`.
  - `formats_pem_test.cpp`: every PEM pair through `codecs::encode` and the member writes its
    inner format's label; a text under another label is `invalid_prefix` through every verb.
  - `formats_stand_in_test.cpp`: the stand-in text format through `codecs::encode` and
    `codecs::decode` with the declaration (the room for JWK).
  - `formats_verbs_test.cpp`: the members give what codecs' verbs give, values and errors, and are
    `noexcept` exactly as codecs' verbs.
  - The message tests above (Review Focus 1, 2): each `alone`, its expected text as listed in
    Files, its MSVC twin a `compile-fail`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//formats_table libs/crypto/test/messages`:
  the capacities are the every-label ones; `codecs::encode` of a refused pair gives codecs'
  generic message; the other armor builds.
- [ ] **Step 3: Implement** the interfaces; the Doc Comments of `pem`, `pem_t`, the declaration,
  the members and the forwards.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example`; the doc;
  MSVC 14.3 and 14.5 x64 debug over `libs/crypto/test//formats_table libs/crypto/test//formats_pem libs/crypto/test//formats_verbs libs/crypto/test//formats_stand_in libs/crypto/test/msvc`;
  arm64 14.5 over crypto's timing set. Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: crypto's types are declared to codecs, with D3's sentences; PEM's label is in its type; the members call codecs' verbs`. Lint step.

**Lanes:** the five local lanes, the doc, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's timing set.

---

### Task C3: every caller on codecs' verbs, crypto's verbs deleted

Model tier: standard (mechanical, wide). Size: L.

**Files:** every file of libs/crypto that `grep -rlE 'crypto::(encode|decode)\b'` lists after Task
C2 but the guide and the tables (Task C4), about 110 files as `formats` built them: the curves'
headers' Doc Comments; `test/*.cpp` (the formats, oracle, allocation, timing coverage, keys,
verification policies tests), `test/support/{ec_formats,format_checks,formats_toy,secp256k1_checks}.hpp`,
`test/constant_time/paths.hpp`, `test/fuzz/*.cpp` and `test/fuzz/target.hpp`, `test/Jamfile`
(comments), `example/*.cpp` (`arena_signer`, `bitcoin_sighash`, `ecdsa_der`, `key_formats`,
`p256_key_formats`, `secp256k1_key_formats`, `signed_message`, `uploaded_key`, `wallet_wif`),
the message tests and MSVC twins not already moved by C2 (`der_short_name_removed_p256`).
Create (with MSVC twins): `test/messages/crypto_encode_removed/`, `test/messages/crypto_decode_removed/`.

- [ ] **Step 1: Write the failing tests.** `crypto_encode_removed`:
  `crypto::encode(crypto::formats::spki, key)`,
  `// expected-error@+1 {{no member named 'encode' in namespace 'webcpp::crypto'}}`;
  `crypto_decode_removed`: the same for `decode`. Run: both build (the forwards exist).
- [ ] **Step 2: Migrate.** In each file: `crypto::encode(` -> `codecs::encode(`,
  `crypto::decode<` -> `codecs::decode<`, with `namespace codecs = webcpp::codecs;` beside
  `namespace crypto = webcpp::crypto;` where the file has the latter and lacks the former;
  `<webcpp/codecs.hpp>` is not added (the formats headers include it); comments and Doc Comments
  that name the verbs say codecs'. The examples' `.expected` outputs are unchanged.
- [ ] **Step 3: Delete** `crypto::encode`, `crypto::decode` and their Doc Comments from
  `formats.hpp`; `detail::encode_is_noexcept` and `decode_is_noexcept` stay for the members.
  Review Focus 6's grep: only the two removal message tests.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example libs/crypto/test/fuzz`;
  MSVC 14.3 and 14.5 x64 debug over `libs/crypto/test libs/crypto/example`; arm64 14.5's timing
  set; `... ct-run/linux.sh crypto constant-time` and `... crypto fuzz`. Expected: pass, every
  example's output unchanged.
- [ ] **Step 5: Commit, lint.** `crypto: every caller writes codecs::encode and codecs::decode; crypto::encode and crypto::decode removed`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's timing set, crypto's
constant-time and fuzz lanes.

---

### Task C4: The page and the tables

Model tier: standard. Size: M.

**Files:**
- Modify: `libs/crypto/README.md`, `libs/crypto/doc/formats.adoc`, `curves.adoc`, `ed25519.adoc`,
  `x25519.adoc`, `p256.adoc`, `secp256k1.adoc`, `everyday.adoc`, `p2p.adoc`, `wallets.adoc`,
  `memory.adoc`, `errors.adoc`, `changelog.adoc` (its source entry), `doc/tables/crypto.json`
- Regenerate: `doc/generated/*`, `doc/llms.txt` (`python3 libs/crypto/doc/tables/generate.py`)

- [ ] **Step 1: The chapters.** Every conversion written with codecs' verbs; formats.adoc: codecs'
  verbs are crypto's (owner decision 29) and the members call them; crypto's check is its
  declaration to codecs, which sentence comes from where (crypto's reasons, codecs' list); PEM's
  label in its type, a hand-built armor refused, the exact capacities (D3); PEM decodes in place
  through codecs, "the documented difference" removed; errors.adoc's tables: `input_too_long`,
  category `webcpp.codecs`, for every input past a pair's bound (DER, raw, PEM), each pair's bound
  beside it; the PEM payload sentence of `formats`' D13 removed. Each sentence says what the
  headers' Doc Comments say.
- [ ] **Step 2: The tables.** `crypto.json`'s `api` fields: `codecs::encode, codecs::decode` where
  they named crypto's verbs; any `what` that names `decode_pem`, a PEM's every-label capacity or
  `invalid_encoding` for an over-long PEM; then `generate.py` and `generate.py --check`.
- [ ] **Step 3: The changelog's source entry:**
  `* Removed crypto::encode and crypto::decode: codecs::encode and codecs::decode are the verbs, the members unchanged.`,
  `* Changed PEM: its label is in its type, a PEM result is exactly as long as its longest text, and a hand-built armor over a key format does not build.`,
  `* Changed PEM decode: through codecs' over, in place; an input past a format's bound is codecs' input_too_long on every path.`
- [ ] **Step 4: Run.** The doc; `generate.py --check`, `generate_test.py`; the five local lanes
  over `libs/crypto/example` (the guide's tagged regions). Expected: pass, the doc build clean.
- [ ] **Step 5: Commit, lint.** `crypto: the guide, the README and the tables write codecs' verbs, PEM's label in its type and input_too_long past a format's bound`. Lint step.

**Lanes:** the doc, the generator's checks, the five local lanes over the examples.
