## Why

webcpp::crypto writes and reads its keys and signatures through one function per format and per
curve: `curves::p256::encode_spki`, `decode_spki`, `encode_pkcs8`, `decode_pkcs8`, the same four
on Ed25519, X25519 and secp256k1, `to_der` and `from_der` on both ECDSA curves, and the root's
`pem::armour` and `pem::unarmour`, which a caller combines by hand with a label it must spell
right and a buffer it must size from a constant of the right curve. Every format is a name to
learn per curve, every pair of format and value that does not exist is a missing name rather than
a diagnostic, and the PEM label is a string the compiler cannot check. Verification hides its rule
on S: secp256k1 refuses a high S, P-256 accepts one, and the reader sees neither at the call. The
x-only key BIP340 and taproot use is a bare 32-byte array.

The crypto/sign-unified change gave signing one name per operation with the scheme as a value and
typed public keys; the uniform-types change gave every signature and X25519's keys a type of their
own. On 2026-11-22 the owner decided that formats follow the same shape: the format is a value
passed first, `crypto::encode(format, value)` and `crypto::decode<T>(format, input)` are the
names, and every invalid pair stops the build with the formats the type does take. On 2026-11-24
the owner regrouped the vocabulary (format tags in `crypto::formats`, scheme tags in
`crypto::signing_schemes`), made the verification policy a mandatory, compile-checked argument,
typed the x-only key, and put webcpp::codecs, one conversion contract for all of webcpp, before
this change, so that crypto's formats are codecs formats and PEM is codecs' armor. JWK stays
deferred until webcpp::json_schema works on webcpp::document.

## What Changes

- **The vocabulary regrouped (the first task)**: the scheme tags and `prehashed` move to
  `crypto::signing_schemes` (`signing_schemes::eddsa`, ..., `signing_schemes::schnorr`,
  `signing_schemes::prehashed`); the format tags and point forms are in `crypto::formats`; the
  verbs stay in `crypto::`.
- **A mandatory verification policy**: `crypto::verify(scheme, policy, signature, input, key)`
  and every other verification form, `recover` included, take a policy of
  `crypto::verification_policies` (`low_s_only`, `any_s`, `canonical`); each scheme accepts its
  own (secp256k1's ECDSA `low_s_only`, P-256's `low_s_only` or `any_s`, Ed25519's and BIP340's
  `canonical`), any other or none is a compile error naming them, and a high S under `low_s_only`
  is `invalid_signature`. Ed25519's `strict` goes.
- **Low S as members**: `is_low_s()` and `low_s()` on `p256::ecdsa_signature`,
  `secp256k1::ecdsa_signature` and `secp256k1::recoverable_signature` (whose recovery id flips);
  the free `normalize_low_s` and `is_low_s` go.
- **A typed x-only key**: `curves::secp256k1::xonly_public_key` (`from_bytes` lifting to even y,
  `bytes()`, `<=>`, `verify` of `schnorr`, `tweak_add` giving `tweaked_xonly_key{key, parity}`,
  `verify_tweak`), `keypair::xonly_public_key()` and `xonly_parity()`; `public_key::xonly()` and
  MuSig2's aggregate key give it; the free `tweak_xonly` and the span `verify` go.
- **Format tags as values**, in `<webcpp/crypto/formats.hpp>`: `formats::raw`, `formats::spki`,
  `formats::pkcs8`, `formats::der` (an ECDSA signature), and `formats::pem(F)`, which is
  `codecs::over` of codecs' armor with the label of `spki` or `pkcs8`; point forms as modifiers,
  `formats::raw(formats::compressed)`, `formats::spki(formats::compressed)`,
  `formats::raw(formats::xonly)`. One list of formats, `detail::all_formats`, from which the tests
  and the guide's table derive, built so that `formats::jwk` joins later as one more tag.
- **Registered into webcpp::codecs**: each pair is a `codecs::value_codec` in its curve's
  `curves/<curve>/formats.hpp`; `crypto::encode` and `crypto::decode` check crypto's list (a
  refused pair names the type's formats) and forward to codecs' verbs, so that codecs' tokens, its
  buffer form and its results (`bytes<N>`, `text<N>`, `secret_bytes<N>`, `secret_text<N>`, no
  heap, the private ones wiped) work unchanged; members `value.encode(format)` and
  `T::decode(format, input)` mirror them.
- **The valid pairs**, on Ed25519, X25519, P-256 and secp256k1: public keys take `raw`, `spki`,
  `pem(spki)`; key pairs take `pkcs8`, `pem(pkcs8)` and `raw` (their `secret()` and
  `from_secret`); ECDSA signatures take `raw` and `der`; Ed25519, Schnorr and recoverable
  signatures `raw` only; secp256k1's x-only key `raw`. The uncompressed point is the default of
  `raw` and `spki` on every EC curve (secp256k1's SPKI default changes), the compressed point
  available by name on every backend.
- **Removed, with no alias** (crypto has no release): `encode_spki`, `decode_spki`,
  `encode_pkcs8`, `decode_pkcs8` on every curve, `to_der`, `from_der`, `max_spki_size`,
  `max_pkcs8_size`, `max_der_size`, `spki_compressed_size`, `spki_uncompressed_size`, the header
  `pem.hpp` with `crypto::pem`, the family `families::pem` and `/webcpp/crypto//pem-default`. Every
  caller in libs/crypto moves.
- **On the hash side, in the same stream** (hash's own change `base58-with-checksum`):
  `hash::checksums::double_sha256` and `hash::formats::base58_with_checksum`, Base58Check, as
  codecs' `basic_base58` with hash's checksum.

Not changed: what each format's bytes are (every SPKI, PKCS#8, DER and PEM of an uncompressed key
is byte for byte the foundation's), strict decoding of the DER formats, the backends, the timing
guard rule.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `crypto`: keys and signatures are written and read by one pair of names with the format as a
  value, registered into codecs, every invalid pair refused at compile time; verification takes a
  mandatory policy; the ECDSA signatures normalize themselves; secp256k1's x-only key is a type.

## Impact

- **Kind:** a wrapper (`"port-of": null`), as the genesis.
- **Breaking:** yes, before the first release. Order: webcpp::codecs merges; then hash's
  `base58-with-checksum`; then this change; then phase 3 of webcpp::trystero's port of Trystero
  0.27 (stream trystero-027), which adapts to it.
- **Implementation:** webcpporg/crypto (`signing.hpp`, `include/webcpp/crypto/formats.hpp`, each
  curve's header and `formats.hpp`, `curves/secp256k1/musig.hpp`, tests, fuzz targets, examples,
  benches, the constant-time lane, `doc/`, `doc/tables/crypto.json` and the generated files),
  webcpporg/hash (its own change), the superproject's pointers, fixtures and guidelines.
- **Status:** approved by the owner on 2026-11-22 and revised by the owner's decisions of
  2026-11-23 to 2026-11-26 (`decided`); accepted with `reference/plan.md`.
