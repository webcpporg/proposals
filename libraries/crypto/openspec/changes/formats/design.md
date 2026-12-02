## Context

This change builds on what crypto's `main` holds today, all merged before it:

- **crypto/sign-unified**: typed public keys (`ed25519::public_key`,
  `p256::basic_public_key<B>`, `secp256k1::public_key`), scheme tags as values, one list of
  schemes (`detail::all_schemes`), the backend first among template parameters, and four mirrored
  forms per operation (member and free, synchronous and asynchronous; its D9).
- **crypto/uniform-types**: a type for every signature (`ed25519::signature`,
  `p256::ecdsa_signature`, `secp256k1::ecdsa_signature`, `recoverable_signature`,
  `schnorr_signature`, each a `detail::basic_signature<Tag, Size>`), X25519's typed keys
  (`x25519::public_key`, `x25519::basic_keypair<B>`), the key pair concepts `keypair`,
  `signing_keypair` and `agreement_keypair`, and the final names of 2026-11-23 (owner decision
  20): factories named by their input (`from_secret`, `from_bytes`, `from_coordinates`,
  `from_key`, `from_keys`, `from_keypair`; `make` removed), `secret()` and `public_key()`,
  `public_key_size` and `secret_key_size`, the namespaces `secret_key_encryption` (with
  `secret_key_encryption::aead`, its `nonce` and `associated_data` parameters),
  `public_key_encryption` and `key_exchange`.
- **webcpp::secure**: `secure::timing_guard`, `secure::erase_secret`, `secure::secret<N>`,
  `secure::declassify` and the blocks of `secure::constant_time`, which crypto, hash and codecs
  share with no copy.

And on one library that lands before it:

- **webcpp::codecs** (`libraries/codecs/openspec/changes/genesis/`, owner decisions 1 to 27, as
  built in webcpporg/codecs): one conversion contract for all of webcpp. A format is a copyable
  value with a `static constexpr` `name` (the concept `codecs::format`); `codecs::codec<Format>`
  converts bytes to text and back; `codecs::value_codec<Format, Value>` converts a typed value,
  with `output_kind`, an optional `secret` flag and an optional `max_encoded_size` that makes the
  default result fixed; `codecs::encode(format, value[, token | span])` and
  `codecs::decode<Value>(format, input)` are the verbs, with the tokens of `codecs::tokens`
  (`automatic`, `fixed<N>`, `secret`, `return_string`, `append_to`, `assign_to`) and the results
  `text<N>`, `bytes<N>`, `secret_text<N>`, `secret_bytes<N>`; `codecs::encodable<V, F>` and
  `codecs::decodable<V, F>` are the concepts; `codecs::is_secret` and
  `codecs::fixed_byte_storage` are a library's specialization points; `codecs::over{outer, inner}`
  composes two formats; RFC 7468's armor is `codecs::formats::armor(label)` in
  `<webcpp/codecs/armor.hpp>`; errors are `codecs::error` (`invalid_character`, `invalid_length`,
  `invalid_padding`, `checksum_mismatch`, `invalid_prefix`, `mixed_case`, `output_too_small`,
  `input_too_long`) in the category `webcpp.codecs`, and a value codec's own errors reach the
  caller unchanged. Its base58 is `codecs::formats::basic_base58<MaximumBytes, Alphabet,
  Checksum>`, whose checksum a library outside codecs registers (codecs' owner decisions 25 and
  26).

The formats as they are on crypto's `main`:

| Curve | Public key | Key pair | Signature |
|---|---|---|---|
| Ed25519 | `encode_spki` (44), `decode_spki`; `public_key::from_bytes`, `bytes()` (32) | `encode_pkcs8` (48), `decode_pkcs8`; `from_secret(seed)`, `secret()` | `ed25519::signature` (64) |
| X25519 | `encode_spki` (44), `decode_spki` giving `std::array<uint8_t, 32>` | `encode_pkcs8` (48) of a `secret<32>`, `decode_pkcs8` giving `secret<32>` | none |
| P-256 | `encode_spki` (91), `decode_spki`; `from_bytes`, `from_coordinates`, `uncompressed()` (65) | `encode_pkcs8` (138), `decode_pkcs8`; `from_secret(scalar)`, `secret()` | `p256::ecdsa_signature` (64); `to_der` (8 to 72), `from_der`; free `normalize_low_s`, `is_low_s` |
| secp256k1 | `encode_spki` (56 compressed by default, 88 uncompressed), `decode_spki` (either); `from_bytes` (33 or 65), `compressed()`, `uncompressed()`, `xonly()` (a 32-byte array) | `encode_pkcs8` (135), `decode_pkcs8`; `from_secret`, `secret()`, `tweak_xonly` | `ecdsa_signature` (64), `recoverable_signature` (65), `schnorr_signature` (64); `to_der`, `from_der`; free `normalize_low_s`, `is_low_s`, `tweak_xonly` over 32-byte spans |

and the root's `pem::armour(label, der, out)` and `pem::unarmour(label, text, out)` (RFC 7468,
64-character lines, LF, strict), on libsodium's constant-time base64 (`families::pem`). Every
encoder writes into a caller's span sized by a per-curve constant; every decoder accepts exactly
the bytes its encoder writes (foundation D30). The scheme tags are `crypto::eddsa`, ...,
`crypto::schnorr` and `crypto::prehashed`; `crypto::verify(scheme, signature, input, key)` takes
no policy but Ed25519's optional trailing `curves::ed25519::strict`; secp256k1 refuses a high S
and P-256 accepts any.

## Intent

A call site should read as what it does, and a mistake should not compile:

```cpp
namespace formats = webcpp::crypto::formats;
namespace schemes = webcpp::crypto::signing_schemes;
namespace policies = webcpp::crypto::verification_policies;

auto const pem_text = crypto::encode(formats::pem(formats::spki), public_key);   // the label is right by construction
auto const key = crypto::decode<p256::keypair>(formats::pem(formats::pkcs8), text);
auto const der = crypto::encode(formats::der, signature);                       // only an ECDSA signature compiles
auto const ok = crypto::verify(schemes::ecdsa_sha256, policies::low_s_only, signature, message, peer_key);
```

Four properties motivate the change: readability (one verb per direction, the format named at the
call as the scheme is, the verification's rule named at the call), ease (no buffer to size, no
label to spell, no per-curve name to find), compile-time errors (a format the type does not have,
or a policy the scheme does not take, is a diagnostic that lists the ones it has, not a missing
name), and one conversion vocabulary across webcpp (crypto's formats are codecs formats: the same
verbs, tokens, results and composition as hex, base64 and the armor).

## Goals / Non-Goals

**Goals:** the signing vocabulary regrouped (scheme tags in `crypto::signing_schemes`, format tags
and point forms in `crypto::formats`, the verbs in `crypto::`); a mandatory verification policy
on every verification, each scheme declaring the ones it accepts; low-S normalization as members
of the ECDSA signature types; a typed secp256k1 x-only public key; one `encode` and one `decode`
for every key and signature format of Ed25519, X25519, P-256 and secp256k1 (`raw`, `spki`,
`pkcs8`, `der`, `pem(F)`), registered into webcpp::codecs, in four mirrored forms with one
implementation, PEM as codecs' armor over the DER formats; a fixed result with no heap, and a span
form; a check of every pair with the type's list of formats in the diagnostic; one list of
formats from which the tests and the guide derive, built so that JWK joins later as one more tag
with no change to any interface; every caller in libs/crypto moved; the old names removed. On the
hash side, in the same stream: webcpp::hash's double SHA-256 checksum and Base58Check registered
into codecs (D14).

**Non-goals:** JWK (deferred by the owner, see "Deferred: JWK"); X.509 and certificates (another
session's change); asynchronous forms of encode and decode (pure functions over bytes the program
holds); compressed PEM; encrypted PKCS#8 (PKCS#5, `ENCRYPTED PRIVATE KEY`); curves and key types
crypto does not have today (P-384, P-521, RSA, and the keys only OpenSSL or Botan have): each joins
the formats with its own change; a public base64 or base64url function of crypto's (codecs has
them); streaming forms of the key formats (a key is one small value).

**Anti-goals:** a format chosen at run time (an enum or a string) on the main path, which would
lose the compile-time size and the compile-time refusal; any function that infers a curve or a
format from a number of bytes; a PEM label a caller spells; a verification whose rule on S is a
default the reader cannot see at the call.

## Approaches

**A. The format as a template parameter, `crypto::encode<crypto::spki>(key)`.** It reads well for
a plain tag, but a composed or parameterized format (`pem(spki)`, `spki(compressed)`) becomes a
type expression (`encode<pem_t<spki_t>>`) or a class-type template argument whose diagnostics are
poor; a member form in a dependent context needs `key.template encode<spki>()`; and the schemes,
which this change mirrors, are values. Rejected.

**B. Members only, `key.encode(crypto::spki)` and `T::decode(...)`.** The member reads well and is
kept as a mirror, but generic code (a test over every pair, a program that stores keys of several
curves) wants one free name, and the owner chose the free function as the main form. Rejected as
the only form.

**C. Per-format names, as today.** Twelve names per curve and a constant per buffer; an invalid
pair is a missing name; PEM's label is a string. Rejected (the reason for this change).

**D. Pipes and stream manipulators.** Hidden state, an error as a stream flag, a heap stream.
Rejected for hidden state and error handling.

**E. A run-time format, `encode(format_id::spki, key)`.** No compile-time maximum, so no fixed
result; an invalid pair is a run-time error. Rejected.

**F. Return values.** (a) a heap container; (b) a fixed buffer sized at compile time, with a span
overload (chosen by the owner, decision 3); (c) the span alone.

**G. crypto's own conversion machinery** (`crypto::encoded<N, Form>`, `detail::codec<Format, T>`,
`max_encoded_size`, crypto's own PEM): the first drafts' design, approved on 2026-11-22. It
duplicates what webcpp::codecs now is for all of webcpp (a fixed and a secret result, a value
codec per format and type, composition, the armor). Superseded by owner decision 19.

**H (chosen).** Tags as values passed first, in `crypto::formats`; each pair a
`codecs::value_codec` specialization in its curve's formats header; PEM as `codecs::over` of
codecs' armor and a DER format; `crypto::encode` and `crypto::decode` as crypto's own verbs that
check crypto's list of pairs and forward to codecs'; mirrored members; one list.

## Owner decisions (2026-11-22, binding)

First round:

1. **Format tags are values passed as the first argument**, as the schemes are: `crypto::raw`,
   `crypto::spki`, `crypto::pkcs8`, `crypto::der` (an ECDSA signature), and `crypto::pem(F)`,
   which composes over `spki` or `pkcs8` and takes its label (`PUBLIC KEY`, `PRIVATE KEY`) from the
   inner format, so that the label can never be wrong. One list of formats, as `all_schemes`, from
   which the concepts and the documentation derive. (`crypto::jwk` was in this list; decision 14
   defers it. The tags move to `crypto::formats` by decision 16.)
2. **Free functions are the main form**, `crypto::encode(format, value)` and
   `crypto::decode<T>(format, input)`, with mirrored members `value.encode(format)` and
   `T::decode(format, input)`, one implementation. (The implementation is codecs', decision 19.)
3. **Return values, option (b)**: a ready value with no heap, `result<encoded<N>>`, a fixed buffer
   whose N is the format's maximum for that type at compile time, with the actual length and
   `bytes()` / `text()` views; plus an overload writing into a caller's `std::span`. (The fixed
   result is codecs' `bytes<N>`, `text<N>` and their secret forms, decision 19 and ruling R19.)
4. **A concept gates every pair** (`encodes<Format, T>`, `decodes<Format, T>`), with a message
   listing the formats valid for that type. Public keys: `raw`, `spki`, `pem(spki)`; key pairs:
   `pkcs8`, `pem(pkcs8)`; a key pair's `raw` is its `secret()` (not duplicated; ruled in R2); ECDSA
   signatures (P-256, secp256k1): `der`; Ed25519 and Schnorr signatures refuse `der`. (The
   concepts are codecs' `encodable` and `decodable`; the message with the list stays crypto's,
   ruling R22.)
5. **Old names are removed with no aliases**: `encode_spki`, `decode_spki`, `encode_pkcs8`,
   `decode_pkcs8`, `to_der`, `from_der`, `pem::armour` and `pem::unarmour` as public API, and the
   `max_*_size` constants the new form supersedes; every caller migrates.
6. *(JWK in this change: superseded by decision 14.)*
7. **Out of scope**: X.509 and certificates, asynchronous forms of encode and decode, compressed
   PEM, encrypted PKCS#8.

Second round, answering the first draft's open questions:

8. *(A constant-time reader for a private JWK's text: deferred with JWK by decision 14; recorded
   in "Deferred: JWK".)*
9. *(A bounded-memory parse mode in document: withdrawn by decision 14; the deferred JWK's bounds
   come from JSON Schema instead.)*
10. **Typed signatures are a separate small change merged first** (crypto/uniform-types); this
    change builds on them.
11. **The uncompressed point is the default of `spki` and `raw` on every curve**, the compressed
    point always available by name; secp256k1's SPKI default changes.
12. *(A private JWK given to a public key's decode is refused: deferred with JWK, kept as its
    rule.)*
13. **X25519 is typed by uniform-types, so this change covers it**; its old functions are removed
    as the others are.

Change of plan, the same day:

14. **JWK leaves this change**: it ships `raw`, `spki`, `pkcs8`, `der` and `pem(F)` only, the list
    designed so that `jwk` joins later as one more tag with no interface change. JWK comes after
    webcpp::json_schema gains document support, so that a JWK's shape and limits are a JSON Schema
    that document applies while parsing (the chain is in "Deferred: JWK"). The document
    bounded-parse change is not written.

Third round, the same day:

15. **The deferred JWK keeps crypto's own constant-time reader for a private JWK's `d`**: the
    JSON Schema that json_schema on document applies handles a JWK's shape and limits only
    (members, constants, sizes, unknown members), never `d`'s secret bytes, which crypto's small
    reader reads in constant time as "Deferred: JWK" describes.

## Owner decisions (2026-11-23 to 2026-11-26, binding)

These came after the decisions above; where they differ, they win. Each is recorded with its date.

16. **The namespaces of the vocabulary (2026-11-24, option B+).** The format tags and the point
    forms live in `crypto::formats`: `formats::raw`, `formats::spki`, `formats::pkcs8`,
    `formats::der`, `formats::pem(...)`, `formats::compressed`, `formats::uncompressed`,
    `formats::xonly`. The verbs `crypto::encode` and `crypto::decode` stay in `crypto::`. The
    signature scheme tags move to `crypto::signing_schemes` (`eddsa`, `eddsa_prehashed`,
    `ecdsa_sha256`, `ecdsa_sha256_recoverable`, `ecdsa_keccak256_recoverable`, `schnorr`), and
    `prehashed` stays with them, `crypto::signing_schemes::prehashed`. This is the first task of
    the change.
17. **A mandatory verification policy (2026-11-24).** `verify` takes a verification policy from
    `crypto::verification_policies`: `low_s_only`, `any_s`, `canonical`. Each scheme declares the
    policies it accepts: secp256k1's ECDSA, the recoverable schemes included, `low_s_only` only;
    P-256's ECDSA `low_s_only` or `any_s`; `eddsa`, `eddsa_prehashed` and `schnorr` `canonical`. A
    missing or a wrong policy is a compile error whose message names the accepted ones; a high-S
    signature under `low_s_only` is a run-time verification error. Normalization moves to members
    of the ECDSA signature types (`is_low_s()`, `low_s()`; a recoverable signature's `low_s()`
    flips its recovery id); the free `is_low_s` and `normalize_low_s` are removed. Trystero adapts
    in its phase 3.
18. **A typed secp256k1 x-only public key (2026-11-24), in this change (tasks.md 2.4).**
    `curves::secp256k1::xonly_public_key`: `from_bytes`, which lifts x to the point of even y;
    `bytes()`; `<=>` through `secp256k1_xonly_pubkey_cmp`; `verify` of `schnorr`; `tweak_add`,
    giving `tweaked_xonly_key{key, parity}`; `verify_tweak` through
    `secp256k1_xonly_pubkey_tweak_add_check`. The key pair gains `xonly_public_key()` and
    `xonly_parity()`. `formats::raw(formats::xonly)` decodes to an `xonly_public_key`.
19. **webcpp::codecs comes before this change, and crypto registers into it (2026-11-24, codecs'
    owner decisions 7, 10 and 13).** crypto's key formats are codecs formats, registered through
    codecs' specialization points (`codec`, `value_codec`) in each curve's formats header, and use
    codecs' verbs and tokens. RFC 7468's armor is codecs' `formats::armor(label)`, and
    `formats::pem(spki)` becomes `codecs::over` of the armor and a DER format. Where this design's
    own machinery (`encoded<N, Form>`, `max_encoded_size`, `detail::codec`, its PEM) overlaps
    codecs, codecs' is reused; each such call is a ruling below (R18 to R25).
20. **The final names of 2026-11-23** (already on crypto's `main` through uniform-types): the
    factories named by their input, `make` removed; `secret()`, `public_key()`; the namespaces
    `secret_key_encryption` (`secret_key_encryption::aead`, `nonce`, `associated_data`),
    `public_key_encryption` and `key_exchange`; `public_key_*` and `secret_key_*` sizes. This design
    uses those names.
21. **JWK stays deferred** until json_schema works on document (decision 14 unchanged); the list
    of formats stays open for it (R17).
22. **The hash side belongs to this stream (codecs' owner decisions 7, 25 and 26, 2026-11-24 and
    2026-11-26).** webcpp::hash gains the double SHA-256 checksum and registers
    `base58_with_checksum` (Base58Check: base58 of the payload followed by the first 4 bytes of its
    double SHA-256) into codecs, as the third template parameter of codecs' `basic_base58`, the
    checksum registered outside codecs. D14 and ruling R31 say how.

## Owner decision (2026-11-30, binding)

23. **Two bounds, stated separately now.** Every crypto value codec states, besides
    `max_encoded_size` (the largest output its encoder writes), its own decode bound: the largest
    encoded input its decoder accepts (`max_decode_input_size`, ruling R37). Today both are equal
    for every pair (Ed25519's and X25519's `pkcs8` 48, P-256's 138, ...). R24's in-place PEM decode
    sizes its intermediate by the inner format's decode bound, not its `max_encoded_size`, and a
    payload longer than the decode bound is refused as today. Why: a later acceptance of PKCS#8
    v2 ("Deferred: PKCS#8 v2") must be implementation, documentation and tests only, with no
    interface change.

## Owner decisions during implementation (2026-12-01, binding)

24. **P-256's compressed point on BearSSL is decompressed on BearSSL's own internal integers**
    ("Prefiro a interna do BearSSL"), not on a square root of crypto's: crypto's fixed-limb square
    root, written first, was removed.
25. **The shape of 24, which it amends ("Pode mandar sim")**: the decompression is C++ in
    `backends/bearssl.hpp`, the body of `p_curve_engine<families::p256, backends::bearssl>::decompress`
    and its helpers, calling BearSSL's internal i31 functions (`br_i31_*`) through prototypes copied
    from BearSSL's `src/inner.h` into `detail/bearssl_i31.hpp`, a header C and C++ both compile;
    `inner.h` reaches no C++ header. The C test `bearssl_i31_prototypes` compiles `inner.h` and then
    that header, so that a prototype that differs from BearSSL's is a conflicting declaration. The C
    file of decision 24's first shape (`src/p256_decompress_bearssl.c`), its `third_party/Jamfile`
    and MemorySanitizer wiring were removed, and the without-b2 and canary texts name
    `src/canary_bearssl.c` alone again. D5, R16 and "Risks" say this shape.
26. **Never modify third-party code (2026-12-02, the golden rule).** A defect found in a
    dependency is reported to the owner, who reports it upstream; webcpp does not carry fixes of
    its own. The c-suites lane found a P-521 nonce bias in the fork commit `32381d6` (its
    `bits2int` fix shifted by the order's bit length before the right shift; fixed on the fork by
    `webcpporg/bearssl#1`, `27611cc`), which is why the rule is now written down.
27. **BearSSL is pinned at the fork's upstream-submission commit `ae63032`** (branch
    `upstream/ecdsa-bits2int-constant-time`: upstream `7bea48e` plus exactly one commit, the
    `bits2int` constant-time fix, `src` equal to `27611cc`'s), until upstream applies the patch;
    then the pin returns to upstream. Neither pristine `7bea48e` (the constant-time lane would go
    red on upstream's ECDSA leak) nor the fork's `webcpp` branch. `crypto.json` names one source,
    that branch and commit; the guidelines' chapter 5 rule 1 loses the "minimal fix on a webcpp
    branch" exception.
28. **The owner submitted the patch upstream on 2026-12-02**, by email, with a minimal reproducer
    and the MSan and Valgrind evidence (the leak is wider than one in 256: i15 on P-256 and i31 on
    P-521 leak the nonce's top bit on every second nonce). No pull request, no further contact
    from the stream.

The standing rules of every library apply (the owner's, recorded in the workspace and in the
guidelines): a library builds without exceptions and may throw where they are available (no
blanket no-throw rule); public names are spelled out, an algorithm's proper name staying as it is;
no two-word naming rule; MSVC verification is 14.3 and 14.5 x64 debug, plus arm64 on 14.5 for the
DIT and timing tests only; a fix round verifies scoped (the affected tests on one lane and the
lint; a special lane only when its subject changed), and every lane runs on a task's first
implementation and on the final head; sizes and speed are measured on release builds only; every
new secret operation holds webcpp::secure's `timing_guard` (the DIT guard).

## Decisions

### D1. The vocabulary: three namespaces, one list each

**`crypto::signing_schemes`** (owner decision 16), in `<webcpp/crypto/signing.hpp>`: the types
`eddsa_t`, `eddsa_prehashed_t`, `ecdsa_sha256_t`, `ecdsa_sha256_recoverable_t`,
`ecdsa_keccak256_recoverable_t`, `schnorr_t`, each an empty type with an explicit default
constructor, their objects `eddsa`, ..., `schnorr`, and the marker `prehashed<N>` with its
deduction guides. `detail::all_schemes`, `detail::scheme_traits`, the concepts `can_sign` and
`can_verify`, and the verbs `crypto::sign`, `crypto::verify` and their asynchronous forms stay
where they are. The old names `crypto::eddsa_t`, ..., `crypto::prehashed` are removed with no
alias.

**`crypto::verification_policies`** (owner decision 17), in `<webcpp/crypto/signing.hpp>`: the
types `low_s_only_t`, `any_s_t`, `canonical_t`, empty with explicit default constructors, their
objects `low_s_only`, `any_s`, `canonical`, and `detail::all_policies`, a `policy_list` of the
three. D9 says what each scheme accepts.

**`crypto::formats`** (owner decisions 1 and 16), in `<webcpp/crypto/formats.hpp>`:

- `raw_t<Form>` and `raw`, `spki_t<Form>` and `spki`, where `Form` is a point form tag:
  `default_form_t` (the uncompressed point, D5), `compressed_t`, `uncompressed_t`, `xonly_t`, with
  objects `formats::compressed`, `formats::uncompressed`, `formats::xonly`; `raw(formats::compressed)`
  and `spki(formats::compressed)` are `constexpr` calls that return `raw_t<compressed_t>{}` and
  `spki_t<compressed_t>{}`.
- `pkcs8_t` and `pkcs8`, `der_t` and `der`.
- `pem`, an object whose `constexpr operator()(Inner)` returns
  `pem_t<Inner> = codecs::over<codecs::formats::armor_t, Inner>`, configured with
  `codecs::formats::armor(detail::pem_label_v<Inner>)`, for an `Inner` that is `spki_t<Form>` or
  `pkcs8_t`, and stops the build for any other with "PEM carries a DER key: pem(formats::spki) or
  pem(formats::pkcs8)". `detail::pem_label_v` is `"PUBLIC KEY"` for every `spki_t<Form>` and
  `"PRIVATE KEY"` for `pkcs8_t`; no function of crypto takes a label from its caller (R23).
- Every tag is a `codecs::format`: copyable, with `static constexpr std::string_view name`
  (`"raw"`, `"spki"`, `"pkcs8"`, `"der"`), its explicit default constructor kept, so that `{}`
  never stands for a format (R25).

The one list, beside the tags: `detail::format_list<...>` and `detail::all_formats`, a
`format_list` of `raw_t<default_form_t>`, `spki_t<default_form_t>`, `pkcs8_t`, `der_t`,
`pem_t<spki_t<default_form_t>>` and `pem_t<pkcs8_t>`. The point forms are modifiers of a listed
format, not entries; `detail::base_format_t<F>` maps `raw_t<compressed_t>` to
`raw_t<default_form_t>` and so on. `detail::is_format_v` derives from the list. Each value type
declares the formats it has in one place, beside its value codecs: `detail::formats_of<T>` is a
`format_list`, every member of which must be in `all_formats` (a `static_assert` beside the
declaration), and `detail::forms_of<Format, T>` lists the point forms it accepts.

`<webcpp/crypto/config.hpp>` declares the namespaces `crypto::formats`,
`crypto::signing_schemes` and `crypto::verification_policies`, so that a name used without its
header is "no member named 'spki' in namespace 'webcpp::crypto::formats'".

**Room for JWK (decisions 14 and 21).** Nothing assumes a closed set of formats or of input kinds:
a format's input kind is its value codec's (`output_kind::bytes` or `output_kind::text`), the
result is codecs', and crypto's check folds over the list. JWK joins as a tag `jwk_t` /
`formats::jwk`, one line in `all_formats`, `jwk_t` in the `formats_of` of the types that have it,
its value codecs in a header of its own; no existing call, signature or check changes. A test adds
a stand-in text format to a copy of the list and checks that the check, codecs' results and the
verbs take it with no change, so that the room stays real (R17).

*Changed 2026-12-02, as built:* the format list and the check are proven first on a toy value type
of the tests' own (`test/support/formats_toy.hpp`: a key of 8 bytes, a key pair of 8 secret bytes,
a signature of 4 bytes, a point whose `raw(xonly)` encodes only), before any curve registers; its
key pair's `pkcs8` also decodes a longer "version 2", so that `detail::bounds_may_differ_v`, false
for every pair of crypto's, shows the shape of the deferred PKCS#8 v2. The stand-in text format of
R17 is `stand_in_text_t` there, added to a copy of the list (`formats_stand_in_test`). The tests'
other support is crypto's own: a wipe record (`test/support/wipe_record.hpp`, on hash's model), a
lent default memory resource, the asynchronous stand-in backend, shared format checks.

### D2. The verbs, the members, and where each part lives

| | Encode | Decode |
|---|---|---|
| Free (main) | `crypto::encode(format, value)` returns `result<bytes<N>>`, `result<text<N>>` or their secret forms | `crypto::decode<T>(format, input)` returns `result<T>` |
| Free, a token | `crypto::encode(format, value, token)`, any token of codecs' or Boost.URL's | (the typed decode builds `T`) |
| Free, caller's memory | `crypto::encode(format, value, output)` returns `result<std::size_t>` | |
| Member | `value.encode(format)` | `T::decode(format, input)` |

One implementation, codecs': each pair is a `codecs::value_codec<Format, T>` specialization in
its curve's formats header (R21). `crypto::encode` and `crypto::decode` are function templates in
`<webcpp/crypto/formats.hpp>` that check the pair against crypto's list first (D3) and then
return `codecs::encode` and `codecs::decode<T>` of the same arguments (R18); a program may call
codecs' verbs directly with the same formats and gets the same bytes and codecs' generic
diagnostic. The members call crypto's verbs.

*Changed 2026-12-02, as built:* (1) a member's `noexcept` is conditional as the verb's is, through
`detail::encode_is_noexcept` and `detail::decode_is_noexcept`, declared in the codecs-free
`detail/format_members.hpp` and defined in `formats.hpp`: true for every pair of crypto's into its
default result or a span, false for a foreign allocating format or token and for a secp256k1 key
pair's decodes (D4). `crypto::decode` is `noexcept` as codecs' verb is on the forwarded path, and
as the inner value codec is on the PEM path (pre-flight F31). (2) The signatures' members are
declared once on `detail::basic_signature` (`detail/signature.hpp`) and defined once in
`formats.hpp`, not per curve; D2 and R14's "each class" is met by the one template. (3) For a PEM
of crypto's pair, `crypto::encode` and `crypto::decode` run the armor with the inner format's fixed
label, `detail::pem_label_v<Inner>`, whatever outer armor a hand-built `formats::pem_t` holds
(decision 1: the label can never be wrong); `codecs::encode` with such a hand-built format keeps
its own armor. (4) The "builds without X" tests are `crypto_openssl_alone_test` and
`secp256k1_keccak_alone_test`, which include their curve's `formats.hpp`.

Where each part lives (R14): `formats.hpp` includes `<webcpp/codecs.hpp>` and
`<webcpp/codecs/armor.hpp>`, holds the tags, the list, the check, the verbs and
`max_encoded_size`, and includes no curve and no backend. Each curve's `curves/<curve>/formats.hpp`
includes its curve and `formats.hpp`, specializes `codecs::value_codec` and `detail::formats_of`
for its types, and defines its types' members, which each class declares as member templates with
a deduced return type: a curve's own header never includes a formats header, and calling a member
without its curve's `formats.hpp` is the compiler's "deduced return type used before it is
defined". So a program that uses P-256's formats includes `curves/p256/formats.hpp` and pulls no
other backend, and the "builds without X" tests stay and gain the formats headers. The target
`/webcpp/crypto//crypto` gains `<library>/webcpp/codecs//codecs` (header-only, on config and
secure alone, which crypto already names; R32).

`input` is `std::span<std::uint8_t const>` for a binary format (`raw`, `spki`, `pkcs8`, `der`)
and `std::string_view` for a text format (`pem(F)`), as each value codec's `output_kind` says;
each decode takes exactly its kind, so that PEM text is never read as DER (R4). *As built:* a
PEM decode takes every text codecs takes, a type that converts to `std::string_view` or a
contiguous sized range of `char` (`std::span<char const>`, `std::vector<char>`), in place.

The results are codecs' (R19): a value codec that states `max_encoded_size` gives `bytes<N>`
(a binary format) or, through `over`, `text<N>` (PEM); a value codec with `secret = true` (the
private formats: `pkcs8`, `pem(pkcs8)` and a key pair's `raw`) gives `secret_bytes<N>` and
`secret_text<N>`, move-only, copied by `clone()` alone, wiped when destroyed or moved from. They
compare by content (the public ones), view through `view()` on an lvalue, and refuse a view of a
temporary at compile time. `crypto::formats::max_encoded_size<Format, T>` is the value codec's
`max_encoded_size`, the capacity N (R20), and `crypto::formats::max_decode_input_size<Format, T>`
its decode bound, the longest input its `decode` accepts (owner decision 23, R37); a value codec
that decodes states both, an encode-only one (`raw(xonly)` of a `secp256k1::public_key`) the
first alone. The span form takes `std::span<std::uint8_t>` for a
binary format and `std::span<char>` for PEM, refuses one shorter than the exact encoding with
codecs' `output_too_small` and writes nothing on any error (R34). *As built:* codecs' buffer
form checks the exact size before it calls a value codec, so `crypto::encode` into a short span
reports `output_too_small` before a moved-from key pair's `invalid_state`; a value codec called
directly reports its value's fault first (`invalid_state`, `der`'s `invalid_signature`), then
`output_too_small`, as codecs' `encode_fault` rule orders value faults before size. Nothing is
written either way.

Backends: a `T` that names its backend (`p256::basic_public_key<B>`, `basic_keypair<B>`) decodes
on it; a `T` that has none (`ed25519::public_key`, `x25519::public_key`, `secp256k1::public_key`,
`secp256k1::xonly_public_key`) decodes on its family's default, as `from_bytes` does. PEM's base64
is codecs' armor, constant time on every call; `families::pem` and its backend go (R23).

### D3. The check and the diagnostic

`crypto::encode` and `crypto::decode` check the pair before anything else: for a value type of
crypto's (one with a `detail::formats_of` declaration) and a crypto format, a `static_assert` whose
message is fixed text ("webcpp::crypto: this type has no such format; the formats it has are the
format_list named in this assertion") and whose condition is
`detail::format_refused<Format, T, detail::formats_of_t<T>>`, whose template arguments every
compiler prints in the failed requirement, so that the type's list appears in the diagnostic with
no string written by hand. Pairs with a reason of their own add a sentence: `der` on Ed25519's or
BIP340's signature ("Ed25519 and BIP340 signatures have no DER form; their 64 bytes are the
signature"), `der` on a recoverable signature ("a recoverable signature has no DER form"),
`raw(formats::xonly)` decoded into a `secp256k1::public_key` ("an x-only key decodes into
curves::secp256k1::xonly_public_key"), a private format on a backend whose keys live in WebCrypto
(D7), a type whose curve's `formats.hpp` is not included ("include
<webcpp/crypto/curves/<curve>/formats.hpp>"), and `pem(der)` (D1). For a value type that is not
crypto's, the verbs leave the check to codecs. *As built (pre-flight F14):* a reason is
`detail::refusal_reason_v<Format, T>` for both directions and `detail::decode_refusal_reason_v<Format, T>`
for decoding alone, consulted by `crypto::decode` first, so that `raw(xonly)` of a
`secp256k1::public_key` encodes and refuses to decode. The concepts are codecs' own,
`codecs::encodable<T, Format>` and `codecs::decodable<T, Format>` (R22). A test of message
compilation (`webcpp.compile-diagnostic`) pins each message.

### D4. The valid pairs

| Type | `raw` | `spki` | `pem(spki)` | `pkcs8` | `pem(pkcs8)` | `der` |
|---|---|---|---|---|---|---|
| `ed25519::public_key` | 32 | 44 | 113 | - | - | - |
| `x25519::public_key` | 32 | 44 | 113 | - | - | - |
| `p256::basic_public_key<B>` | 65; `compressed` 33 | 91; `compressed` 59 | 178; `compressed` 134 | - | - | - |
| `secp256k1::public_key` | 65; `compressed` 33; `xonly` 32 (encode only) | 88; `compressed` 56 | 174; `compressed` 130 | - | - | - |
| `secp256k1::xonly_public_key` | 32 (`raw` and `raw(xonly)`) | - | - | - | - | - |
| `ed25519::basic_keypair<B>` | 32, secret (R2) | - | - | 48 | 119 | - |
| `x25519::basic_keypair<B>` | 32, secret (R2) | - | - | 48 | 119 | - |
| `p256::basic_keypair<B>` | 32, secret (R2) | - | - | 138 | 241 | - |
| `secp256k1::basic_keypair<B>` | 32, secret (R2) | - | - | 135 | 237 | - |
| `p256::ecdsa_signature` | 64 | - | - | - | - | 8 to 72 |
| `secp256k1::ecdsa_signature` | 64 | - | - | - | - | 8 to 72 |
| `secp256k1::recoverable_signature` | 65 | - | - | - | - | - |
| `secp256k1::schnorr_signature` | 64 | - | - | - | - | - |
| `ed25519::signature` | 64 | - | - | - | - | - |

Each number is the exact size `encode` writes (`codecs::encoded_size`), and for the binary formats
also `max_encoded_size`; every pair marked `-` stops the build. The PEM sizes are RFC 7468's: for
P-256, an SPKI of 91 bytes is 124 base64 characters in 2 lines, 27 characters before and 25 after,
178 in all; a PKCS#8 of 138 bytes is 184 characters in 3 lines, 28 before and 26 after, 241 in all.
A PEM result's capacity is codecs' bound of the armor over every label (the label of 64
characters): 221 for 44 bytes, 225 for 48, 286 for 91, 242 for 59, 347 for 138, 282 for 88, 238
for 56, 343 for 135 (R20). P-256's compressed SPKI is the same AlgorithmIdentifier around a BIT
STRING of 34 bytes, 59 in all.

Decoding takes the same pairs, but for `raw(xonly)` on `secp256k1::public_key` (D3). Each decoder
keeps today's strictness (foundation D30): it accepts exactly what its encoder writes. A modifier
names the one form encoded; a decode with the default form accepts the point forms the type's
`from_bytes` accepts (secp256k1's `spki` and `raw` take 33 or 65 bytes, as today, and so do
P-256's now). `raw` and `raw(xonly)` of an `xonly_public_key` decode 32 bytes as BIP340's lift of
x, the key of even y (D12).

*Changed 2026-12-02, as built:*

- A secp256k1 key pair's `raw`, `pkcs8` and `pem(pkcs8)` decodes are `noexcept(false)`: the key
  pair's signing context is one allocation from `std::pmr::get_default_resource()`, as
  `basic_keypair::from_secret` without a resource makes it, and that allocation may throw (the
  owner's exception rule; the old `decode_pkcs8` was not `noexcept` either). The arena capability of
  the removed `decode_pkcs8(..., resource)` is kept as its migration: the member
  `secp256k1::basic_keypair::decode(format, input, std::pmr::memory_resource*)` (`raw`, `pkcs8`,
  `pem(pkcs8)`; bytes only for `raw` and `pkcs8`), one detail implementation shared with the value
  codec (R2), whose default-resource form the value codec is. Every other pair is `noexcept`.
- A key's `raw` decode is its `from_bytes` (R2), so its errors are `from_bytes`' (`invalid_public_key`
  for every size or prefix it refuses, on P-256 and secp256k1), while `spki` refuses any layout it
  does not write, a bad point inside included, with `invalid_encoding` (pre-flight F25).
- R37's bound check, `detail::check_bounds<Format, T>()`, is asserted beside each curve's
  `formats_of` for every non-PEM pair that decodes; a PEM pair's bound is its inner format's, which
  the PEM decode reads (pre-flight F13).
- The oracles found: Wycheproof's `ecdh_secp256r1_ecpoint_test.json` holds eight compressed points,
  tcId 2 the compressed form of tcId 1's point (it decodes to that point and agrees on the case's
  shared x) and seven that are no point (`invalid_public_key`); OpenSSL's `EC_POINT_oct2point`
  decodes the same points to the same results (pre-flight F23, corrected in Task 8). X25519's
  `x25519_asn_test.json` `acceptable` cases decode and agree, or give the error the agreement tests
  expect where the shared secret is zero (F24). P-256's `from_bytes` takes the compressed point
  (F25).

### D5. The point forms (owner decision 11)

The default form of every EC format is the uncompressed point: `raw` of a P-256 key is
WebCrypto's `raw` (65 bytes), `spki` writes what OpenSSL's `i2d_PUBKEY`, node and WebCrypto write.
`formats::compressed` is offered on every EC curve and every backend: encoding writes the parity
byte and x, which needs no backend; decoding a compressed P-256 point on BearSSL, which decodes
uncompressed points alone, computes y = (x^3 - 3x + b)^((p + 1) / 4) mod p (p = 3 mod 4) on
BearSSL's internal i31 integers, checked by squaring it and negated when its parity is not the
prefix's, on public data, then checks the point as `from_bytes` does (R16; owner decisions 24 and
25: C++ in `backends/bearssl.hpp`, the `br_i31_*` prototypes in `detail/bearssl_i31.hpp`, pinned
by the C test `bearssl_i31_prototypes`). libsecp256k1 decompresses secp256k1's points itself.
*As built:* P-256 has one backend, BearSSL; crypto has no OpenSSL P-256 engine, so "every backend"
of P-256 is BearSSL, and OpenSSL is the tests' oracle (`p256_openssl_oracle_test`), not a backend.
The fallback engine's `decompress` returns false, so a future asynchronous P-256 backend refuses a
compressed point with `invalid_public_key` until it supplies one. No size constant is added for
the compressed point (`compressed_public_key_size` was written and removed): its size is
`formats::max_encoded_size<formats::raw_t<formats::compressed_t>, p256::public_key>`, or the size
of `compressed()`'s array. `formats::xonly` is secp256k1's `raw` only.
The public key's accessors `bytes()`, `uncompressed()`, `compressed()` and `xonly()` stay: they
are the value's own bytes, which `raw` calls, not a second format API; P-256's
`basic_public_key` gains `compressed()` on every backend; secp256k1's `xonly()` returns the typed
`xonly_public_key` (D12).

### D6. DER on the typed signatures

DER needs the curve (P-256's encoder refuses r or s not below n; secp256k1's parses through
libsecp256k1), which the type gives, and Ed25519's, BIP340's and the recoverable signature refuse
`der` by type. `encode(formats::der, signature)` writes strict DER (8 to 72 bytes); its exact size
is computed from r and s before any write (codecs' contract, R34).
`decode<p256::ecdsa_signature>(formats::der, bytes)` reads strict DER only, the same code as
today's `to_der` and `from_der` behind the new names. *As built:* P-256's DER is BearSSL's (its one
backend), checked against OpenSSL as an oracle; the value codec reports `invalid_signature` for r
or s out of range before `output_too_small`.

### D7. WebCrypto and non-extractable keys

Encode and decode are synchronous: they read bytes the program holds. A browser backend (part B of
the asynchronous family) whose key pair lives in a WebCrypto `CryptoKey` holds no secret bytes, and
a non-extractable key has none to give. The private value codecs (`pkcs8`, `pem(pkcs8)`, a key
pair's `raw`) are therefore not specialized for a backend whose `detail::asynchronous_backend_v` is
true, and `crypto::encode` says so with a message naming WebCrypto's `exportKey`; the public
formats of such a key are computed from the public key the backend keeps. When part B lands, its
own change decides whether an `async_export` exists; nothing here blocks it.

### D8. What is removed and what moves

Removed with no alias: on Ed25519, X25519, P-256 and secp256k1 `encode_spki`, `decode_spki`,
`encode_pkcs8`, `decode_pkcs8`, `max_spki_size`, `max_pkcs8_size`; secp256k1's
`spki_compressed_size` and `spki_uncompressed_size`; on P-256 and secp256k1 `to_der`, `from_der`,
`max_der_size`, `normalize_low_s` and `is_low_s` (D10); secp256k1's free `tweak_xonly` (D12) and
the `verify` of `schnorr` over a 32-byte span (D12); Ed25519's `strict_t` and `strict` (D9); the
scheme tags and `prehashed` in `crypto::` (D1); the header `<webcpp/crypto/pem.hpp>` with the
namespace `crypto::pem` (`armour`, `unarmour`, `public_key_label`, `private_key_label`,
`armoured_size`, `algorithm`), `detail::pem_engine`, the family `families::pem`, its default
backend and the alias `/webcpp/crypto//pem-default`, from `crypto.json`, the capability tables and
the generated files (R23). Each curve's `formats.hpp` keeps its fixed DER layouts and holds its
value codecs. Every caller in libs/crypto moves in the task that removes the name: tests,
examples, the page, the constant-time harnesses and suppressions, the benches, the message tests,
the MSVC tests, the superproject's crypto Jamfile fixtures, `doc/tables/crypto.json` and its
generated files (rerun, never edited). secp256k1's private member template
`public_key::encoded<N>` is renamed `serialized<N>`, so that it never shadows a format's name
inside the class.

*Changed 2026-12-02, as built:* `decode_pkcs8(..., resource)` of secp256k1 moves to
`keypair::decode(format, input, resource)` (D4); the migration table and the changelog name every
removed name with its replacement. crypto's MSVC `user_globals_test` (pre-flight F16, replaced)
covers the crypto headers that include no codecs header: it includes crypto's public headers by
name, leaving out `formats.hpp` and every `curves/<curve>/formats.hpp` (codecs' locals would hide
its globals under C4459, and the owner rejected a two-word naming rule for new code), and
`generate.py --check` pins that list to `crypto.hpp`'s minus the formats headers. Every message
test has its MSVC twin under `test/msvc`, or its Jamfile states why MSVC cannot build it, which
`generate.py --check` checks too.

### D9. Verification policies (owner decision 17)

Every form of verification takes the policy as its second argument, after the scheme:
`crypto::verify(scheme, policy, signature, input, key)`, `key.verify(scheme, policy, signature,
input)`, `async_verify(executor, scheme, policy, signature, input, key, token)` and its member, and
secp256k1's `recover(scheme, policy, signature, input)` (R27, R28). What each accepts:

| Scheme | Key | Accepted policies | What the policy does |
|---|---|---|---|
| `ecdsa_sha256` | `secp256k1::public_key` | `low_s_only` | libsecp256k1's rule, as today: a high S is `invalid_signature` |
| `ecdsa_sha256_recoverable`, `ecdsa_keccak256_recoverable` (`recover`) | none (recovered) | `low_s_only` | a high S is `invalid_signature` before recovery (new: libsecp256k1's recovery accepts it) |
| `ecdsa_sha256` | `p256::basic_public_key<B>` | `low_s_only`, `any_s` | `low_s_only`: S above (n - 1) / 2 is `invalid_signature` before any backend call; `any_s`: today's behaviour, WebCrypto's |
| `eddsa`, `eddsa_prehashed` | `ed25519::public_key` | `canonical` | libsodium's strict rules, today's `strict`: S below L, canonical R and A, A not of small order |
| `schnorr` | `secp256k1::public_key`, `secp256k1::xonly_public_key` | `canonical` | BIP340's verification, which accepts only r below p and s below n |

`detail::accepted_policies<Scheme, Key>` is a `policy_list` declared beside each curve's verifier.
A policy the scheme does not take stops the build in a `static_assert` whose message names the
accepted ones (one fixed text per row, "webcpp::crypto: verify: crypto::signing_schemes::ecdsa_sha256
on a secp256k1 key takes crypto::verification_policies::low_s_only") and whose failed requirement
names the list. A call with the old arity (no policy) reaches a catch-all whose message says
"verify takes a verification policy after the scheme" and names the policies of the scheme. Every
verification holds `secure::timing_guard` first, as today; `low_s_only`'s check on P-256 reads the
public signature with no backend call.

*Changed 2026-12-02, as built:* Ed25519ph's streaming `prehashed_signer::verify` takes the policy
first too, `verify(verification_policies::canonical, signature, key)`, the old arity a catch-all
naming `canonical`. Where a verifier takes the concrete `canonical_t` (D12's x-only key, member and
free), constrained catch-alls beside it take any other policy and run the same check, so that a
wrong policy is the row's named message, not "no matching function". The asynchronous P-256 verify
checks `low_s_only` before its engine, as the synchronous one does.

### D10. Low S as members of the ECDSA signatures (owner decision 17)

`p256::ecdsa_signature`, `secp256k1::ecdsa_signature` and `secp256k1::recoverable_signature`
gain:

```cpp
[[nodiscard]] bool is_low_s() const noexcept;                          // 0 < r < n and 0 < s <= (n - 1) / 2
[[nodiscard]] boost::system::result<basic_signature> low_s() const noexcept;  // r || n - s when s is high
```

`low_s()` returns the signature unchanged when S is low, `invalid_signature` when r or s is 0 or
not below n (R29). On a recoverable signature, replacing s by n - s negates the nonce point R, so
`low_s()` flips bit 0 of the recovery id: the recovered key stays the signer's. The members live
on `detail::basic_signature<Tag, Size>`, constrained by `requires Tag::ecdsa`, and call the tag's
static functions, which each curve's header defines (P-256: crypto's scalar arithmetic on public
bytes, no backend; secp256k1: `secp256k1_ecdsa_signature_normalize` with the static context after
its self-test, holding `secure::timing_guard`). Ed25519's and BIP340's signatures have neither
member.

### D11. Formats as codecs formats: the specializations (owner decision 19)

Each pair of D4 is one specialization, in the curve's `formats.hpp`:

```cpp
template <class Backend>
struct codecs::value_codec<crypto::formats::pkcs8_t, crypto::curves::p256::basic_keypair<Backend>> {
    static constexpr codecs::output_kind output = codecs::output_kind::bytes;
    static constexpr bool secret = true;
    static constexpr std::size_t max_encoded_size = 138;        // the longest encoding encode writes
    static constexpr std::size_t max_decode_input_size = 138;   // the longest input decode accepts (R37)
    static std::size_t encoded_size(crypto::formats::pkcs8_t const&, basic_keypair<Backend> const&) noexcept;
    static codecs::result<std::size_t> encode(crypto::formats::pkcs8_t const&, basic_keypair<Backend> const&,
                                              std::span<std::uint8_t> output) noexcept;
    static codecs::result<basic_keypair<Backend>> decode(crypto::formats::pkcs8_t const&,
                                                         std::span<std::uint8_t const> input) noexcept;
};
```

A specialization's functions are `noexcept`, return crypto's errors unchanged (codecs adds none),
write at the start of the output or write nothing, and a secret one holds `secure::timing_guard`
and wipes every buffer of its own with `secure::erase_secret`, codecs wiping its own intermediates
(R35). PEM needs no specialization of crypto's: codecs' `value_codec<over<Outer, Inner>, Value>`
composes the armor with the inner value codec; `crypto::decode` of a PEM format runs its two steps
in place (R24). The public ones compare equal across forms: `crypto::encode`,
`codecs::encode`, the member and the span form give the same bytes.

*Changed 2026-12-02, as built:* every function of a specialization is `noexcept` but a secp256k1
key pair's `decode` (D4). Since `secret` is optional in codecs' contract and the public value
codecs leave it out, crypto reads it through its own `detail::value_codec_secret_v<Format, Value>`,
true only when the member exists and is true (pre-flight F12).

### D12. The typed x-only key (owner decision 18)

```cpp
namespace webcpp::crypto::curves::secp256k1 {
class xonly_public_key {
public:
    static constexpr std::size_t size = 32;
    template <class Backend = default_backend_t<families::secp256k1>>
    [[nodiscard]] static boost::system::result<xonly_public_key> from_bytes(
        std::span<std::uint8_t const> key_bytes) noexcept;                // BIP340's lift_x: the point of even y
    [[nodiscard]] std::array<std::uint8_t, 32> bytes() const noexcept;
    [[nodiscard]] friend std::strong_ordering operator<=>(xonly_public_key const&, xonly_public_key const&) noexcept;
    [[nodiscard]] friend bool operator==(xonly_public_key const&, xonly_public_key const&) noexcept;
    template <class Backend = default_backend_t<families::secp256k1>, class Signature, class Input>
    [[nodiscard]] boost::system::result<void> verify(signing_schemes::schnorr_t, verification_policies::canonical_t,
                                                     Signature const& signature_value, Input const& message_input) const noexcept;
    template <class Backend = default_backend_t<families::secp256k1>>
    [[nodiscard]] boost::system::result<tweaked_xonly_key> tweak_add(std::span<std::uint8_t const, 32> tweak) const noexcept;
    template <class Backend = default_backend_t<families::secp256k1>>
    [[nodiscard]] boost::system::result<void> verify_tweak(std::span<std::uint8_t const, 32> tweak,
                                                           tweaked_xonly_key const& tweaked) const noexcept;
};
struct tweaked_xonly_key {
    xonly_public_key key;
    int parity;   // 0 when the tweaked point's y is even, 1 when odd
};
}
```

`from_bytes` refuses another size and 32 bytes that are no point's x with `invalid_public_key`;
`<=>` orders as the 32 bytes do (`secp256k1_xonly_pubkey_cmp`); `tweak_add` is
`secp256k1_xonly_pubkey_tweak_add` then `secp256k1_xonly_pubkey_from_pubkey`, refusing a tweak not
below n, or one that gives no key, with `invalid_secret_key`; `verify_tweak` is
`secp256k1_xonly_pubkey_tweak_add_check`, `invalid_public_key` when `tweaked` is not this key
tweaked by `tweak` with that parity. There is no public default constructor: libsecp256k1 aborts
on an unset key, so every value is a valid key (R30). The key pair gains
`xonly_public_key() -> result<xonly_public_key>` and `xonly_parity() -> result<int>`
(`secp256k1_keypair_xonly_pub`; `invalid_state` on a moved-from key pair); `public_key::xonly()`
returns `xonly_public_key`; MuSig2's `aggregate_key::xonly_public_key()` returns the typed key;
the free `crypto::verify(schnorr, canonical, signature, message, key)` takes a
`secp256k1::public_key` or an `xonly_public_key`, the overload over a 32-byte span removed; the
free `tweak_xonly` is removed, its work `xonly_public_key::tweak_add`'s; `basic_keypair::tweak_xonly`
stays. Every function that calls libsecp256k1 holds `secure::timing_guard` and joins
`timing_coverage_secp256k1_test.cpp`.

### D13. Errors

A value codec's error is crypto's, unchanged: `invalid_encoding` for bytes no encoder writes,
`invalid_public_key`, `invalid_signature`, `invalid_key_size`, `invalid_secret_key`. The armor's
faults are codecs' (`invalid_prefix` for a boundary or a label, `invalid_length` for a line,
`invalid_character` and `invalid_padding` for the base64), in the category `webcpp.codecs`; a
short output is codecs' `output_too_small`; an input past a bound codecs checks is codecs'
`input_too_long`. A PEM whose payload is longer than its inner format's longest encoding is
crypto's `invalid_encoding`, on both paths (R24). The guide's errors page lists which category
each refusal is in.

### D14. The hash side (owner decision 22)

A change of webcpp::hash of its own, `libraries/hash/openspec/changes/base58-with-checksum/`, run
first in this stream (R31):

```cpp
// <webcpp/hash/checksums.hpp>, target /webcpp/hash//hash
namespace webcpp::hash::checksums {
struct double_sha256 {
    static constexpr std::size_t size = 4;
    static void compute(std::span<std::uint8_t const> payload, std::span<std::uint8_t, size> out) noexcept;
};
}
// <webcpp/hash/base58_with_checksum.hpp>, target /webcpp/hash//base58_with_checksum (hash and codecs)
namespace webcpp::hash::formats {
using base58_with_checksum_t =
    codecs::formats::basic_base58<100, codecs::formats::bitcoin_alphabet, checksums::double_sha256>;
inline constexpr base58_with_checksum_t base58_with_checksum{};
}
```

`compute` writes the first 4 bytes of SHA-256(SHA-256(payload)) over Boost.Hash2's `sha2_256`,
which branches on no data and indexes no table by a data byte, so that it is constant time when
codecs runs it on a secret (a WIF key); it holds `secure::timing_guard` and wipes its digests.

## Rulings

The numbers of the first drafts are kept; R3 (typed signatures) moved to crypto/uniform-types, R11
(X25519 kept out) was withdrawn by owner decision 13, and the JWK rulings (R6 to R10, R12, R13)
moved to "Deferred: JWK" with decision 14. R18 onwards follow the decisions of 2026-11-23 to
2026-11-26; each says what was ruled, why, and the cost if the ruling is wrong.

- **R1** (owner decision 11): the uncompressed point is the default of `raw` and `spki` on every EC
  curve; `formats::compressed` names the other form everywhere.
- **R2: a key pair's `raw` is `secret()` and `from_secret` under the format's name**: `encode(raw, kp)`
  calls `kp.secret()` and returns its bytes as `secret_bytes<32>`, `decode<K>(raw, bytes)`
  calls `K::from_secret(bytes)`; one implementation each, so that generic code over formats
  round-trips every type. `secret()` and `from_secret` stay the documented primary forms.
- **R4: decoding is typed by its input**: binary formats take a byte span, text formats a
  `std::string_view`; nothing sniffs PEM from DER.
- **R5** (replaced by owner decision 18): `raw(xonly)` decodes into `secp256k1::xonly_public_key`,
  the even-y key; `spki` has no x-only form.
- **R14** (the builder's check): the members and value codecs live in each
  `curves/<curve>/formats.hpp`; `formats.hpp` includes no curve and no backend; the "builds
  without X" tests stay and cover the formats headers.
- **R15** (the builder's check): the scope is the curves crypto has today, Ed25519, X25519, P-256
  and secp256k1; P-384, P-521, RSA and the keys only OpenSSL or Botan have join in the change that
  brings them.
- **R16: P-256's compressed point is decoded by crypto on BearSSL**, a square root on public data
  (D5), its result checked by `from_bytes`; Wycheproof's and OpenSSL's compressed points are its
  oracle. *Changed 2026-12-01 (owner decisions 24 and 25):* the square root runs on BearSSL's
  internal i31 integers, C++ in `backends/bearssl.hpp` over the prototypes of
  `detail/bearssl_i31.hpp`, which the C test `bearssl_i31_prototypes` checks against `inner.h`;
  crypto's own fixed-limb arithmetic is not built.
- **R17: the list leaves room for JWK** (D1), proven by a test with a stand-in text format.
- **R18. Ruling: `crypto::encode` and `crypto::decode` are crypto's function templates that check
  crypto's list and forward to codecs' verbs, tokens and buffer form unchanged** - why: owner
  decision 16 keeps the verbs in `crypto::`, decision 19 makes the conversion codecs', and decision
  4 of 2026-11-22 wants the type's list in the diagnostic, which codecs' generic refusal cannot
  name - cost if wrong: if the owner wanted plain using-declarations of codecs' verbs, the wrappers
  shrink to two lines and the diagnostics lose the list; no caller changes.
- **R19. Ruling: `crypto::encoded<N, Form>` is not built; the results are codecs' `bytes<N>`,
  `text<N>`, `secret_bytes<N>` and `secret_text<N>`** - why: codecs' owner decisions 3 and 4 are
  the same promise (a fixed buffer, an actual size, a secret form wiped and move-only), and two
  result types for one conversion would split webcpp - cost if wrong: none for callers beyond the
  accessor names (`view()` and the conversions, where the first drafts said `bytes()` and
  `text()`).
- **R20. Ruling: each value codec states `max_encoded_size`; `crypto::formats::max_encoded_size<Format, T>`
  reads it, and a PEM result's capacity is codecs' bound of the armor over every label** - why:
  codecs sizes `over`'s result from the outer link's label-independent bound; a crypto copy of
  the exact PEM sizes would be a second size rule - cost if wrong: a PEM result is 106 to 108
  characters larger on the stack than its text (347 for P-256's `pem(pkcs8)` against 241);
  `size()` is exact.
  The decode side has its own bound (owner decision 23): `max_decode_input_size`, equal to
  `max_encoded_size` for every pair today, sizes the in-place PEM decode (R24); a PEM decode's
  capacity is never read from the encoder's bound.
- **R21. Ruling: `detail::codec<Format, T>` is not built; each pair is a `codecs::value_codec`
  specialization** - why: codecs' owner decision 7 says crypto registers through `value_codec` in
  each curve's formats header - cost if wrong: none; the functions are the same.
- **R22. Ruling: crypto's concepts `encodes` and `decodes` are not built; codecs'
  `encodable<V, F>` and `decodable<V, F>` are the concepts, and crypto keeps `detail::all_formats`,
  `detail::formats_of<T>` and `detail::forms_of` for its diagnostic, its tests, the guide's table
  and JWK's room** - why: one concept per question across webcpp - cost if wrong: a program that
  wanted `crypto::encodes<F, T>` writes `codecs::encodable<T, F>` (the arguments reversed).
- **R23. Ruling: `formats::pem(F)` is `codecs::over<codecs::formats::armor_t, F>` configured with
  F's label; PEM decoding accepts what codecs' armor accepts (lines ended by LF or CRLF, the last
  line ending optional; nothing before BEGIN or after END), the DER inside stays strict; crypto's
  `pem.hpp`, `crypto::pem`, `detail::pem_engine`, `families::pem` and `/webcpp/crypto//pem-default`
  are deleted, not moved into `detail`** - why: codecs' owner decision 13 makes the armor codecs'
  format, constant time on every call with no backend, so crypto's PEM family has nothing left to
  do - cost if wrong: CRLF lines are newly accepted, a loosening of foundation D30 for the armor
  only (the bytes inside are unchanged); restoring LF-only needs an option of codecs' armor.
- **R24. Ruling: `crypto::decode` of a PEM format runs its two steps in place, the armor through
  codecs' buffer form into a stack buffer of the inner format's decode bound,
  `max_decode_input_size` (owner decision 23; wiped for `pkcs8`), then the inner value codec; a
  payload longer than that buffer is crypto's `invalid_encoding`** - why: codecs' `over` holds a decode's intermediate in place only when the
  text's size is static, and a PEM arrives as a `std::string_view`, which would put the DER on the
  heap and break owner decision 3's "no heap"; the order of checks stays `over`'s (the armor's
  configuration, then its structure and base64, then the DER), and the errors the same as through
  `codecs::decode` - cost if wrong: about 20 lines in crypto; if codecs later decodes `over` in
  place under the inner value codec's decode bound (open question Q1 of the plan), the path
  becomes a forward. A program that calls `codecs::decode` with a PEM format and a dynamic text gets the same
  result and a heap intermediate from `over`'s allocator, which the guide says. *As built:* the
  in-place path takes every text codecs takes (D2), a crypto PEM pair never forwards to codecs, the
  DER buffer is wiped on every path, an exception's included, and the label is the inner format's
  whatever the given armor holds (D2).
- **R25. Ruling: the format tags keep their explicit default constructors and gain
  `static constexpr std::string_view name`; `raw_t<Form>` and `spki_t<Form>` are named `"raw"`
  and `"spki"` whatever the form** - why: `codecs::format` asks for copyable and a name, and the
  explicit constructor keeps `{}` from standing for a format as it does for a scheme - cost if
  wrong: a name per form is one line each.
- **R26. Ruling: the scheme tags, their types and `prehashed` move to `crypto::signing_schemes` in
  the same header; `detail::all_schemes`, `scheme_traits`, `can_sign`, `can_verify`,
  `crypto::sign` and `crypto::verify` stay** - why: owner decision 16 names what moves; the
  concepts and verbs are the operation, not the scheme - cost if wrong: moving a concept later is
  one rename.
- **R27. Ruling: the policy is the second argument of every verification form, after the scheme,
  and Ed25519's trailing `strict` goes; `canonical` is its rules** - why: a mandatory argument
  placed last reads as an option; the scheme and the policy together say how to verify, and the
  data follow - cost if wrong: moving the argument is mechanical, every caller changes once
  either way.
- **R28. Ruling: `secp256k1::recover` takes the policy too, `low_s_only` only, and refuses a high S
  at run time before recovery** - why: owner decision 17 names the recoverable schemes among
  secp256k1's ECDSA with `low_s_only` only; Ethereum's own rule since EIP-2 for transactions - cost
  if wrong: a program recovering a high-S signature (Ethereum's precompile accepts one) calls
  `low_s()` first, which keeps the signer.
- **R29. Ruling: `low_s()` returns `result<signature>`, `invalid_signature` for r or s out of
  range; `is_low_s()` returns `bool`, false for out of range; both take no backend parameter
  (each curve's ECDSA has one backend for this public arithmetic)** - why: the free functions'
  behaviour, as members - cost if wrong: none for valid signatures.
- **R30. Ruling: `xonly_public_key` has no public default constructor; `tweaked_xonly_key` holds an
  `xonly_public_key` and an `int` parity; `public_key::xonly()` and MuSig2's
  `aggregate_key::xonly_public_key()` return the typed key; the free `verify` of `schnorr` over a
  32-byte span and the free `tweak_xonly` are removed; x-only bytes that are protocol data (silent
  payments' inputs, BIP341's tweak inputs) stay bytes** - why: libsecp256k1 aborts on an unset
  key, so a typed key must always be valid; verification is typed only (owner, 2026-11-22), so a
  verifiable key must have the type - cost if wrong: a caller who wants the bytes adds `.bytes()`.
- **R31. Ruling: the hash side is a small hash change of its own,
  `libraries/hash/openspec/changes/base58-with-checksum/`, run first in this stream, before
  crypto's tasks: `hash::checksums::double_sha256` in `<webcpp/hash/checksums.hpp>` on hash's base
  target, `hash::formats::base58_with_checksum` in `<webcpp/hash/base58_with_checksum.hpp>` on a new
  target `/webcpp/hash//base58_with_checksum`, the only part of hash that depends on codecs** - why:
  it is another repository with its own spec, crypto's formats do not use it, and run first it
  merges on its own; a target of its own keeps hash's base free of codecs - cost if wrong: one more
  pull request in the order; folding it into a hash task group of this change is a move of text.
- **R32. Ruling: `/webcpp/crypto//crypto` depends on `/webcpp/codecs//codecs`, with no target of its
  own for the formats** - why: codecs is header-only on config and secure, which crypto already
  names, and every curve's formats header needs it - cost if wrong: a later split is one alias.
- **R33. Ruling: crypto gains a fuzz lane on codecs' model** (libFuzzer on Linux clang 18, release,
  `-fsanitize=fuzzer,address,undefined`, 60 seconds a target, a fixed seed, driven by
  `fuzz.mjs`; every target also built as a replay program on every lane over its corpus) - why: the
  spec asks a fuzz target per decoder from its first commit, and codecs' lane is the one webcpp has
  - cost if wrong: none; the replay keeps the assertions on every lane. *As built (pre-flight F19,
  F20):* `test/fuzz/Jamfile` declares `webcpp.lane fuzz : <every target> : native ;`, each curve
  task appending its targets; `tools/ci/matrix.py` installs `llvm-18` and `libclang-rt-18-dev` for
  crypto's own fuzz lane; each target defines `LLVMFuzzerTestOneInput`, which the replay's
  `support/fuzz_replay_main.cpp` calls, as codecs' do; the corpora are plain inputs; hash's
  Base58Check target decodes into a fixed buffer, never the heap.
- **R34. Ruling: the span form refuses an output shorter than the exact encoding with codecs'
  `output_too_small`, not one shorter than `max_encoded_size` with `invalid_input_size`** - why:
  codecs' buffer form checks the exact size, and two rules for one form would differ by format -
  cost if wrong: a caller who sized by the maximum is unaffected.
- **R35. Ruling: a secret value codec holds `secure::timing_guard` itself and wipes its own buffers,
  though codecs also engages the guard for the operation** - why: crypto's rule (every function
  that touches a secret or calls a backend holds the guard first) keeps holding when a value codec
  is called by `over` or a token codecs does not mark secret; nested guards are free (secure's
  design) - cost if wrong: a few nanoseconds per call.
- **R37. Ruling: the decode bound is named `max_decode_input_size`, a `static constexpr
  std::size_t` member of each crypto value codec that decodes, read through
  `crypto::formats::max_decode_input_size<Format, T>`; `formats.hpp` checks that every crypto
  value codec that decodes states it and, today, that it equals `max_encoded_size`, a check that
  the change accepting PKCS#8 v2 relaxes for `pkcs8`** - why: codecs has no matching notion (its
  `codec::max_decoded_size(text_size)` bounds a decode's output from its input's size, the other
  direction, and its `value_codec` states only `max_encoded_size`), so the name is crypto's,
  formed on codecs' vocabulary (`max_` and `_size`, "decode input" saying which side) and not
  `max_decoded_size`, which would read as codecs' output bound; codecs ignores a member it does not
  know - cost if wrong: a rename across five headers if codecs later adopts another name (Q1
  recommends this one).
- **R36. Ruling: X25519's `decode<x25519::public_key>(spki)` gives the typed key, where
  `decode_spki` gave an array** - why: decision 13 and D4 - cost if wrong: none.

## Before and after

```cpp
namespace formats = webcpp::crypto::formats;
namespace schemes = webcpp::crypto::signing_schemes;
namespace policies = webcpp::crypto::verification_policies;

// Before: a P-256 public key to PEM.
std::array<std::uint8_t, p256::max_spki_size> der{};
auto const der_size = p256::encode_spki(public_key, der);
std::array<char, pem::armoured_size(pem::public_key_label.size(), p256::max_spki_size)> text{};
auto const text_size = pem::armour(pem::public_key_label, std::span(der).first(*der_size), text);

// After.
auto const text = crypto::encode(formats::pem(formats::spki), public_key);  // text->view()
auto const same = public_key.encode(formats::pem(formats::spki));

// Before: a key pair from PKCS#8 PEM.
std::array<std::uint8_t, p256::max_pkcs8_size> der{};
auto const n = pem::unarmour(pem::private_key_label, pem_text, der);
auto const key = p256::decode_pkcs8(std::span(der).first(*n));

// After.
auto const key = crypto::decode<p256::keypair>(formats::pem(formats::pkcs8), pem_text);
auto const same = p256::keypair::decode(formats::pem(formats::pkcs8), pem_text);

// Before: sign, then DER; verify a WebCrypto peer's signature, then normalize.
auto const signature = key.sign(crypto::ecdsa_sha256, message);
auto const size = p256::to_der(*signature, der);
auto const ok = crypto::verify(crypto::ecdsa_sha256, peer_signature, message, peer_key);
auto const low = p256::normalize_low_s(peer_signature);

// After.
auto const signature = key.sign(schemes::ecdsa_sha256, message);
auto const der = crypto::encode(formats::der, *signature);
auto const ok = crypto::verify(schemes::ecdsa_sha256, policies::any_s, peer_signature, message, peer_key);
auto const low = peer_signature.low_s();

// Refused at compile time, the diagnostic naming format_list<raw_t<default_form_t>>.
auto const no = crypto::encode(formats::der, *ed_key.sign(schemes::eddsa, message));
// Refused at compile time: secp256k1's ECDSA takes low_s_only.
auto const no_either = crypto::verify(schemes::ecdsa_sha256, policies::any_s, k1_signature, message, k1_key);

// A Nostr key in 32 bytes, its Schnorr signature, a taproot tweak.
auto const nostr_key = crypto::decode<secp256k1::xonly_public_key>(formats::raw(formats::xonly), bytes);
auto const valid = nostr_key->verify(schemes::schnorr, policies::canonical, event_signature, event_id);
auto const output_key = internal_key.tweak_add(tap_tweak);

// X25519 and the point forms, new.
auto const x = crypto::encode(formats::spki, *x25519_key.public_key());
auto const small = crypto::encode(formats::raw(formats::compressed), p256_public_key);

// A caller that manages memory, and a token of codecs'.
std::array<std::uint8_t, formats::max_encoded_size<formats::spki_t<>, p256::public_key>> out{};
auto const written = crypto::encode(formats::spki, public_key, std::span(out));
std::string pem_string;
auto const appended = crypto::encode(formats::pem(formats::spki), public_key, codecs::tokens::append_to(pem_string));
```

## Allocation analysis

| Operation | Heap | Stack |
|---|---|---|
| `encode` of every format, default result | none | the result (at most 347 characters, P-256's `pem(pkcs8)` capacity) and `over`'s in-place intermediate of the inner format's bound (at most 138 bytes), wiped for `pkcs8` |
| `encode` into a span | none | `over`'s intermediate for PEM |
| `encode` into a token that allocates | the token's own `prepare` only | as above |
| `decode` of `raw`, `spki`, `pkcs8`, `der` | none | today's: a re-encoding buffer to check strictness, wiped for `pkcs8` |
| `crypto::decode` of `pem(F)` | none | the DER buffer of the inner format's decode bound, `max_decode_input_size` (at most 138 bytes today, 83 for Ed25519 and X25519 once PKCS#8 v2 is accepted), wiped for `pkcs8` (R24, owner decision 23) |
| `codecs::decode` of `pem(F)` from a dynamic text | `over`'s intermediate, from its allocator | the result |
| `verify` with a policy, `low_s()`, `is_low_s()` | none | 64 bytes |
| `xonly_public_key` operations | none | libsecp256k1's structures, static context |

secp256k1's decoders keep their existing behaviour (libsecp256k1's static context, no allocation),
but for a key pair's (*changed 2026-12-02, as built*, D4): its signing context is one allocation
from `std::pmr::get_default_resource()`, or from the resource given to
`keypair::decode(format, input, resource)`, as `from_secret` makes it.
Every public function that calls a backend keeps `secure::timing_guard` first and joins its
backend's coverage test, as the data-independent-timing change requires.

## Trystero 0.27

Trystero 0.27.0 (the pinned checkout the trystero-027 stream's oracle records from,
`packages/core/src/identity.ts`) uses JWK through WebCrypto: it generates its P-256 signing keys
and exports them with `exportKey('jwk')` (`generateP256KeyMaterial`), imports a user identity with
`importKey('jwk', {crv, d, ext, key_ops, kty, x, y})` (`importUserIdentity`), carries public keys
on the wire as the compact text `x.y` of the JWK's two coordinates (`jwkToCompactPub`,
`compactPubToJwk`, `pubJwkToUncompressedBytes`), and stores records with a `signPubJwk`
(`identity-idb.ts`). Its exported user key is `trystero_uk_` and the base64url of the JSON
`{d, x, y}`, a JWK without `kty` and `crv`, and its import also takes a JWK text whose `kty` and
`crv` may be absent. webcpp::trystero reads that today with webcpp::document itself
(`protocol/identity.hpp`, `parse_user_key`), building the key from the coordinates. That leniency
is Trystero's protocol, not RFC 7517, so phase 3 of the port does not wait for crypto's JWK: it
keeps its own reading and builds the typed keys through this change's `raw` forms
(`p256::keypair::from_secret(d)`, `p256::public_key::from_bytes` of `0x04 || x || y`), verifies
its peers with `crypto::verify(signing_schemes::ecdsa_sha256, verification_policies::low_s_only,
...)` (Trystero requires low S of its peers) and normalizes with `signature.low_s()`; when
crypto's JWK lands, webcpp::trystero can use it where it exchanges a full JWK with WebCrypto.

## Deferred: PKCS#8 v2 (owner decision 23)

Not in this change. A later change accepts, on decoding only, RFC 5958's OneAsymmetricKey version
2 for Ed25519 and X25519: the seed followed by `[1] publicKey`, 83 bytes, the public key checked
against the one computed from the seed (a mismatch is `invalid_encoding`), `[0] attributes`
still refused; the encoder keeps writing version 1 (48 bytes). Its whole cost is implementation,
documentation and tests: `max_decode_input_size` of `pkcs8` (and through it the PEM decode's
buffer) becomes 83 for those two types while `max_encoded_size` stays 48, R37's equality check is
relaxed for that pair, and no signature, type or name changes. Until then a version 2 PKCS#8 is
`invalid_encoding`, as the spec's scenario says.

## Deferred: JWK

The owner deferred JWK on 2026-11-22 (decision 14). This section records what the first drafts
designed, so that the later change starts from it, and the chain it waits for.

**The chain.** JWK comes last of three steps, none of them written here:

1. **json_schema's genesis** (`libraries/json_schema/openspec/changes/genesis/`, a draft: "a JSON
   Schema validator for every dialect"): drafts 4 to 2020-12 and OpenAPI 3.0, an IR compiled into a
   flat plan run by a small VM, errors as values, allocation only through the program's
   allocators, user vocabularies; today its parser dependency is Boost.JSON.
2. **json_schema on document**, the step document's genesis names as its open question O1 ("moving
   xstate, trystero and json_schema from Boost.JSON to document: each is its own proposal"): the
   validator reads webcpp::document values, and document's streaming parser applies a compiled
   schema while it parses, so that what the schema forbids (a member not allowed, a string longer
   than its `maxLength`, a value of the wrong type or constant) is refused as it streams, before it
   is buffered, and what the schema does not need is skipped. This schema-driven, bounded parsing
   replaces the bounded-parse mode the second draft asked of document.
3. **crypto's JWK** (owner decision 15 divides the work: the schema checks shape and limits,
   crypto's own small reader reads a private key's `d` in constant time): each key type's JWK is a
   JSON Schema (required `kty`, `crv`, `x`, `y` and,
   for a private key, `d`; `kty` and `crv` as `const`; `x`, `y` and `d` with `minLength` and
   `maxLength` 43 and a base64url `pattern` or a custom `format`; `additionalProperties` true, or
   bounded by `maxProperties` and a `maxLength` on unknown members; possibly a small vocabulary or
   meta keywords of crypto's own for "base64url of N bytes" and "secret"), compiled once, which
   document applies while parsing a JWK. JWK joins this change's list as `formats::jwk` with no
   interface change (D1), a value codec of `output_kind::text` per key type.

**What the first drafts designed, kept for that change** (the details are in this change's history
on branch `crypto/formats`):

- RFC 7517, 7518, 8037 and 8812: EC P-256 and secp256k1 (`x`, `y`, `d`), OKP Ed25519 and X25519
  (`x`, `d`), base64url without padding of 32 bytes, 43 characters.
- Its own header `<webcpp/crypto/jwk.hpp>` and target `/webcpp/crypto//jwk`, the only part of
  crypto that depends on document.
- Encoding to text into the fixed result with no heap: members in lexicographic order, no white
  space, nothing but the required members (no `alg`, `use`, `key_ops`, `kid`, `ext`), so that the
  public text is RFC 7638's thumbprint input. Sizes: Ed25519 79 public, 129 private; X25519 78 and
  128; P-256 126 and 176; secp256k1 130 and 180. Encoding to a document or into a document value,
  in the storage the program picks.
- Decoding: duplicates of the five members refused, unknown members ignored, `kty`, `crv` and sizes
  checked, a public JWK refused as a key pair, a private JWK refused as a public key (owner decision
  12), `x` and `y` required to be `d`'s public key, exhaustion an error value (`jwk_too_large`),
  never termination, with or without exceptions.
- A private JWK's `d` read in constant time (owner decision 8): after `"d":"`, 43 bytes copied
  without a branch on them, the next byte required to be `"`, decoded by codecs' constant-time
  base64url, an escape in `d` refused; traced by the constant-time lane as PKCS#8 is; every byte
  that held `d` wiped. Owner decision 15 settles who does it: crypto's own small reader.
- Decoding from an existing document value (a JWK Set's element, a JWT header's member) with no
  allocation (`contains` before `operator[]`, since a handle of a missing member holds its key);
  the rule that a private JWK read out of a program's document had its `d` through document's
  parser, not constant time.
- `crypto::thumbprint(key)`: RFC 7638 with SHA-256, on webcpp::hash.
- What document does today, verified in libs/document at 284ac01: its streaming parser builds the
  whole document (selectors only choose deliveries), buffers the text of every string and key whole
  before storing it (`detail/handler.hpp`, `on_string_part`, `on_key_part`), so a 10 KB unknown
  member costs its full size; and without exceptions an allocator's failure ends the program
  (`detail/allocation.hpp`). Step 2 of the chain is where both are answered.

## Risks / Trade-offs

- **Parser attack surface.** The PEM, DER, SPKI, PKCS#8 and raw decoders read untrusted bytes.
  Every decoder gets a fuzz target from its first commit (`test/fuzz/<family>_<format>_fuzz.cpp`,
  each asserting no crash, no allocation, the round-trip property for what it accepts and the wipe
  of its buffers), seeded with Wycheproof's and the RFCs' vectors and WebCrypto's exports; run on
  the fuzz lane and replayed on every lane (R33).
- **secp256k1's SPKI default changes** (R1); a program that stored compressed SPKIs still decodes
  them.
- **P-256's square root on BearSSL** (R16) is new arithmetic, on public data only, checked by the
  point validation that follows it. *Changed 2026-12-01 (owner decisions 24 and 25):* it is
  BearSSL's own i31 arithmetic reached through hand-declared prototypes of an internal header; a
  BearSSL pin that changes one of them fails the C test `bearssl_i31_prototypes` (a conflicting
  declaration) before anything links.
- **BearSSL's ECDSA `bits2int` leaks the nonce's length (the Minerva class)** in upstream
  `7bea48e`, on every curve's i15 and i31 code. *Decisions 26 to 28 (2026-12-02):* the pin is at
  `ae63032`, upstream plus the one submitted patch (`src` identical to the earlier fork fix
  `27611cc`, whose P-521 bias in `32381d6` the c-suites lane found); the owner submitted it
  upstream by email; the pin moves back to upstream once it is applied. Until then the
  constant-time lane runs green on the patched code, and a pin on upstream alone would turn it red.
- **The secret base58 decode on wasip2** (hash's Base58Check, measured by crypto's dudect) shows a
  timing difference under wasmtime (|t| 15 to 19 against an A/A of about 2; natively under DIT 1 to
  3), located in codecs' secret base58 conversion, not the checksum. It is printed and not judged on
  wasip2, as X25519's agreement is; a codecs follow-up (a division-free constant-time conversion,
  after measuring the mechanism) is recorded.
- **A mandatory policy breaks every verification call** (owner decision 17): every caller in
  libs/crypto moves in the task that adds it; webcpp::trystero moves in its phase 3; nothing else
  in the superproject calls `verify` today.
- **High S under `low_s_only` is a run-time error**, newly for P-256's callers that choose it and
  for secp256k1's `recover` (R28); `low_s()` is the remedy and the guide says so.
- **A deduced-return member without its curve's `formats.hpp`** gives the compiler's message, not
  ours, as the asynchronous members do; the guide says which header to include.
- **PEM through `codecs::decode` from a dynamic text allocates** (R24); `crypto::decode` does not.
- **JWK waits for two other changes**; programs that need JWK now (webcpp::trystero) read their own
  shapes with document and build typed keys through `raw`.

## Migration Plan

webcpp::codecs merges; then, in this stream: hash's `base58-with-checksum` (D14), then this
change, on branches `hash/base58-with-checksum` of webcpporg/hash, `crypto/formats` of
webcpporg/crypto and the superproject, and this change's branch of webcpporg/proposals; then
webcpp::trystero's phase 3 of the 0.27 port, which adapts to the new names. JWK follows the chain
of "Deferred: JWK". Every lane runs locally on each task's first implementation and on the final
head; merged by the stream under the owner's standing instruction; one CI run at the end.

## Open Questions

None that blocks the change: the owner's decisions 1 to 25 settle it. The plan
(`reference/plan.md`) lists one question for the owner that changes codecs rather than crypto
(its Q1, R24's cost line), with a recommendation; the plan does not depend on its answer.
