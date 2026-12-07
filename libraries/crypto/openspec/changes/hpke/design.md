## Context

This change builds on crypto/uniform-types as merged (`libraries/crypto/openspec/changes/uniform-types/`):

- typed X25519 keys, `curves::x25519::public_key` (`from_bytes`, `bytes()`, 32 bytes) and
  `curves::x25519::basic_keypair<B>` (`from_secret`, `generate`, `public_key()`, `secret()`,
  `agree(peer)` returning `result<secret<32>>`, `weak_public_key` for an all-zero result);
- P-256's `curves::p256::basic_public_key<B>` (`from_bytes`, which checks the point is on the
  curve, `uncompressed()`, 65 bytes) and `basic_keypair<B>` (`from_secret`, refusing a scalar 0 or
  not below n with `invalid_secret_key`, `generate`, `agree(peer)` returning the raw x coordinate,
  `result<secret<32>>`);
- the AEADs as the crypto-wide naming decisions going into uniform-types put them: the concepts
  and the free forms in `crypto::secret_key_encryption::aead` (the concept `aead::cipher`), the
  algorithm types in `crypto::ciphers` (`ciphers::aes128_gcm` and `aes256_gcm`, that is
  `gcm<aesN<B>>`, and `ciphers::chacha20_poly1305`), each made by `from_key(key)`,
  sealing in place with `seal(nonce, associated_data, data)` returning the 16-byte tag and opening
  in place with `open(nonce, associated_data, data, tag)`, `data` zeroed on failure (`iv` is
  `nonce` and `additional_data` is `associated_data` everywhere; the secret box moves to
  `crypto::secret_key_encryption::secretbox`, which HPKE does not use);
- the factory names (`from_secret`, `from_bytes`, `from_key`, `generate`, kx's
  `derive_from_seed`), the four mirrored forms (member and free, synchronous and asynchronous,
  the asynchronous members declared in each class and defined in `async.hpp`), and the rule that a
  conversion or a computation that calls no backend is synchronous only (uniform-types' R4);
- the namespaces by purpose: `public_key_encryption` holds the boxes and the sealed boxes, and
  "a future HPKE (RFC 9180) lives in `public_key_encryption`" (uniform-types' decision 8);
  `crypto::hybrid` is reserved for post-quantum hybrids.

webcpp::hash, which crypto already depends on (Ed25519ph's and ECDSA's hashes), offers HKDF
over Boost.Hash2's HMAC types (`hash::hmac_sha2_256`, `hash::hmac_sha2_512`). Its change
`hkdf-pieces` (`libraries/hash/openspec/changes/hkdf-pieces/`, decided by the owner on
2026-11-23 for HPKE and landing before this change) adds the overloads HPKE calls:
`hash::hkdf_extract(salt, byte_pieces input_key_material)` and
`hash::hkdf_expand(output_key_material, pseudorandom_key, byte_pieces application_info)`, where
`byte_pieces` is a list of byte spans written `{a, b, c}`, fed one after another to the streaming
HMAC, with no cap on the input keying material or the application info and no allocation, on
every hash backend. The single-buffer forms keep their 32,768-byte cap
(`hkdf_max_application_info_size`); the pieces forms have none.

The research behind this change (2026-11-23) read RFC 9180, RFC 9420's uses of HPKE, Marmot's
specification at marmot-protocol/marmot @ 36757fe, OpenSSL's `OSSL_HPKE_*` (3.2 and later; the
superproject builds 3.5.9), BoringSSL's `EVP_HPKE_*`, and the CFRG test vectors at
cfrg/draft-irtf-cfrg-hpke @ 5f503c5 (`test-vectors.json`, 128 entries, byte-identical to
`master`). Its findings that shape this design:

| Finding | Consequence here |
|---|---|
| MLS puts the serialized `EncryptContext` in HPKE's `info`; a Welcome's is the whole encrypted GroupInfo, kilobytes | no cap on `application_info`; the labeled HKDF passes its inputs as pieces to webcpp::hash's HKDF (D4) |
| OpenSSL caps `info` at 1024 bytes, psk, psk_id, ikm and the export context at 66, psk_id NUL-terminated | OpenSSL serves as a cross-check within those limits only (D11) |
| BoringSSL has no psk modes, no HKDF-SHA512, no export-only AEAD | not a model; RFC 9180 in full |
| the DHKEM uses its own KDF (HKDF-SHA256 for X25519 and P-256), which may differ from the suite's (the vectors pair DHKEM(X25519) with HKDF-SHA512) | the key encapsulation carries its own key derivation (D2) |
| the CFRG file's X25519 `skRm`, `skEm`, `skSm` are unclamped (DeriveKeyPair's raw output) | the vector test compares the unclamped bytes and the clamped ones (R7) |
| the vectors have no sequence field: 257 encryptions per entry, in order | the test seals and opens them in order on one context (D11) |
| the vectors need a deterministic ephemeral key (`ikmE`) | a test-only seam in `detail` (R9) |
| no vectors exist for P-384 or HKDF-SHA384 | those stay out (Non-goals) |
| both libraries keep a 64-bit sequence and fail at 2^64 - 1, incrementing only on success | the same (D6) |

## Goals / Non-Goals

**Goals:** all of RFC 9180 sections 4 to 7 for the suites crypto's curves allow: the four modes,
the multi-shot contexts and the single-shot `seal` and `open`, the secret exporter, the
export-only cipher, `DeriveKeyPair` as a public `derive_from_seed`; key encapsulations
DHKEM(X25519, HKDF-SHA256) and DHKEM(P-256, HKDF-SHA256), key derivations HKDF-SHA256 and
HKDF-SHA512, ciphers AES-128-GCM, AES-256-GCM, ChaCha20-Poly1305 and export-only, in every
combination; readable names with a table to the RFC's; the mode implied by the arguments, misuse
refused at compile time; no size cap on any variable-length input; no heap; every CFRG vector of
those suites passing; OpenSSL agreeing within its limits.

**Non-goals:**

- **P-384, P-521 and X448** (DHKEM 0x0011, 0x0012, 0x0021) and **HKDF-SHA384** (0x0002): crypto
  has none of those curves, and the CFRG file has no P-384 or HKDF-SHA384 vectors. Each joins
  with the change that brings its curve; the suite template takes it with no interface change.
- **Post-quantum KEMs** (ML-KEM-768, ML-KEM-1024, X-Wing): `crypto::hybrid`'s future, and HPKE
  suites for them come with it.
- **MLS's `EncryptWithLabel` and `DecryptWithLabel`** (RFC 9420 section 5.1.3), its
  `EncryptContext` serialization and its `HPKECiphertext`: MLS constructions over HPKE's base
  single-shot calls, belonging to a future webcpp::mls, as do MLS's `ExpandWithLabel`,
  `DeriveSecret` and its exporter.
- **BIP-39**, which Marmot's recovery key starts from: a mnemonic encoding outside crypto; its
  entropy reaches `derive_from_seed` through HKDF, which is the program's (D11's Marmot test).
- **A wire format**: HPKE defines none (RFC 9180 section 10); the caller encodes the
  encapsulated key and the ciphertexts.
- **Re-sequencing a receiver** (OpenSSL's `set_seq`), any access to the sequence number, and
  out-of-order delivery: the order is the application's (RFC 9180 section 5.2); a lost message
  ends the context.
- **The single-shot `SendExport` and `ReceiveExport`**: `begin_sending` followed by
  `export_secret` is the same in two lines (R10).
- **A run-time suite** (a suite chosen by its three identifiers at run time): suites are types;
  a program that reads MLS's suite number switches over the suite types it supports, as
  webcpp::mls will.
- **HPKE in the browser backend** (part B of the asynchronous family): WebCrypto has no HPKE; a
  composed asynchronous chain over WebCrypto's X25519, P-256, HKDF and AES-GCM is part B's to
  decide (R8).

## Owner decisions (2026-11-23, binding)

1. **Full RFC 9180, composed from crypto's own primitives**: ECDH of X25519 and P-256,
   webcpp::hash's HKDF, the `ciphers::` AEADs. No new backend. OpenSSL's HPKE appears only in the
   tests, as a cross-check within its limits.
2. **Headers and namespace**: `<webcpp/crypto/public_key_encryption/hpke.hpp>` and
   `public_key_encryption/hpke/{key_encapsulation,key_derivation,context}.hpp`; namespace
   `webcpp::crypto::public_key_encryption::hpke`. `crypto::hybrid` stays reserved for
   post-quantum hybrids.
3. **Suites**: `key_encapsulation::x25519_hkdf_sha256`, `key_encapsulation::p256_hkdf_sha256`;
   `key_derivation::hkdf_sha256`, `hkdf_sha512`; `cipher::aes128_gcm`, `aes256_gcm`,
   `chacha20_poly1305`, `export_only`; `hpke::suite<KeyEncapsulation, KeyDerivation, Cipher[,
   Backend]>`, with a concept for each of the three parameters. P-384, P-521 and X448 are out (no
   curves, no P-384 vectors), listed as non-goals.
4. **Readable names instead of the RFC's acronyms**: aad is `associated_data`, info is
   `application_info`, psk and psk_id are `pre_shared_key` and `pre_shared_key_id`, bundled as
   `hpke::pre_shared_key{key, id}`; enc is `encapsulated_key`; pkR and skR are
   `recipient_public_key` and `recipient_keypair`; skS and pkS are `sender_keypair` and
   `sender_public_key`; `DeriveKeyPair(ikm)` is `derive_from_seed(seed)`, public, kx's name; the
   exporter is `export_secret(purpose, length)`; SetupS and SetupR are `begin_sending` and
   `begin_receiving`, returning sender and recipient contexts with `seal`, `open` and
   `export_secret`; the single-shot calls are `suite::seal` and `suite::open`. A table maps every
   RFC name to crypto's.
5. **The mode follows from the arguments**, with no mode tags: `begin_sending(recipient_public_key,
   application_info)` is base; adding `hpke::pre_shared_key{...}` is psk; adding `sender_keypair`
   is auth; both is auth_psk; mirrored on the receiving side with `sender_public_key`. Misuse
   (auth without a sender key, for instance) does not compile.
6. **No size caps** on `application_info`, `associated_data`, the pre-shared key, the ids, or an
   export's purpose (MLS puts kilobytes into info). The sequence number is internal and never
   exposed; its overflow is an error result. The export-only cipher has no `seal` or `open`, at
   compile time.
7. **crypto's conventions after uniform-types and formats**: `result<>` errors, the four mirrored
   forms (member and free, synchronous and asynchronous), `erase_secret` of secrets,
   `constant_time_equal` where relevant, typed keys from `x25519` and `p256`.
8. **Out of crypto**: `EncryptWithLabel` and `DecryptWithLabel` are MLS constructions, a non-goal
   belonging to a future webcpp::mls; BIP-39 is outside crypto. Marmot
   (marmot-protocol/marmot @ 36757fe) and MLS suite 0x0001 are the motivating consumers.
9. **Tests**: every RFC 9180 test vector of the supported suites (the unclamped X25519 keys
   handled), all four modes, export; OpenSSL's HPKE as a cross-check within its limits; a long
   `application_info` (several kilobytes).

The owner answered this change's open questions and approved it on 2026-11-23 (binding):

10. **HKDF from webcpp::hash, over pieces** (was open question 1): webcpp::hash first gains an
    HKDF whose input keying material and application info are read in pieces, with no cap and no
    heap, on every hash backend (hash's change `hkdf-pieces`, which lands before this one), and
    HPKE's labeled HKDF calls it. HKDF computed in crypto on HMAC is dropped (R1).
11. **The free forms stay in `hpke::`** (was open question 2): `hpke::begin_sending<Suite>(...)`,
    `hpke::seal(sender, ...)` and the rest, not `crypto::` (R2).
12. **`export_secret<N>(purpose)` returns `secret<N>`**, with the caller-buffer form
    `export_secret(purpose, output)` for a length known at run time (was open question 3, R3).
13. **Minimum lengths** (was open question 4): a pre-shared key and a seed shorter than 32 bytes
    are refused (R6).
14. **AEAD names, crypto-wide** (the decisions going into uniform-types): the AEAD concepts and
    free forms live in `crypto::secret_key_encryption::aead` (concept `aead::cipher`); algorithm
    types stay in `crypto::ciphers` (`gcm<aes128<B>>`, `chacha20_poly1305<B>`, ...); the secret
    box moves to `crypto::secret_key_encryption::secretbox`; `iv` is `nonce` and
    `additional_data` is `associated_data` everywhere. HPKE's `hpke::cipher::` suite parameters
    wrap `ciphers::` types (D2).

## Approaches

**Composition.** (a) Wrap OpenSSL's `OSSL_HPKE_*` as a backend: its 1024-byte `info` cap breaks
MLS Welcomes, its psk_id is a C string, it allocates a context per call, and it would make
OpenSSL mandatory for HPKE on wasm and Emscripten, where X25519 is libsodium's and P-256
BearSSL's. (b) Wrap BoringSSL's: not built by the superproject, and it lacks the psk modes,
HKDF-SHA512 and export-only. (c) Compose RFC 9180 from crypto's primitives (chosen by the
owner): the construction is short (a labeled HKDF, two DHKEMs, a key schedule, a nonce counter),
every primitive is already tested, constant-time-checked and available on every target, and the
RFC's own vectors are the oracle.

**The mode.** (a) A mode tag, `begin_sending(hpke::auth, ...)`: a mode with the wrong inputs is a
run-time `VerifyPSKInputs` error, as in OpenSSL. (b) One function per mode,
`begin_sending_auth_psk(...)`: four names per role and per call, eight setups and eight
single-shot calls. (c) Overloads whose arguments imply the mode (chosen by the owner): the inputs
a mode needs are the inputs it takes, so no mode can be given the wrong ones.

**Variable-length inputs.** (a) Copy each labeled input into a contiguous buffer and call
`hash::hkdf_extract` and `hkdf_expand`: a heap allocation, or a fixed cap, for `info` and the
export purpose, and `hkdf_expand`'s 32,768-byte cap on its info. (b) Compute HKDF in crypto on
webcpp::hash's HMAC, fed in pieces: no cap and no copy, but HKDF in two libraries. (c) webcpp::hash
gains an HKDF over input pieces, which HPKE calls (chosen by the owner, R1; hash's change
`hkdf-pieces`): no input is copied, none is capped, and HKDF stays in one place.

## Decisions

### D1. Headers and what each holds

| Header | Holds |
|---|---|
| `public_key_encryption/hpke/key_derivation.hpp` | `hpke::key_derivation::hkdf_sha256`, `hkdf_sha512`; the concept `hpke::key_derivation_function`; `detail::hpke_labeled_extract` and `detail::hpke_labeled_expand` (D4) |
| `public_key_encryption/hpke/key_encapsulation.hpp` | `hpke::key_encapsulation::x25519_hkdf_sha256`, `p256_hkdf_sha256`, their `encapsulated_key` types and `derive_from_seed`; the concept `hpke::key_encapsulation_mechanism`; the DHKEM's `encapsulate`, `decapsulate` and their authenticated forms in `detail` (D3) |
| `public_key_encryption/hpke/context.hpp` | `hpke::cipher::aes128_gcm`, `aes256_gcm`, `chacha20_poly1305`, `export_only`; the concepts `hpke::suite_cipher` and `hpke::sealing_cipher`; `hpke::sender_context<Suite>` and `hpke::recipient_context<Suite>`; the key schedule in `detail` (D5, D6) |
| `public_key_encryption/hpke.hpp` | `hpke::suite<...>`, `hpke::pre_shared_key`, the free forms (D7, D8); it includes the three above |

Each part includes what it needs and no backend beyond its curve's and cipher's own headers,
which pull their default backends as today (`curves/x25519.hpp` libsodium, `curves/p256.hpp`
BearSSL, `ciphers/aes256_gcm.hpp` and `ciphers/chacha20_poly1305.hpp` theirs). The convenience
header `<webcpp/crypto.hpp>` includes `hpke.hpp`. HPKE has no family in the capability table: it
calls no backend of its own, and its suites are supported where their curve and cipher are
(builder's call B9).

### D2. The suite parameters and their concepts

Each parameter is an empty tag type with `static constexpr` members, as the format and scheme
tags are; the sizes keep RFC 9180's values under readable names. A cipher parameter
(`hpke::cipher::`) wraps an algorithm type of `crypto::ciphers` (its `aead_type<B>`); it is not one,
so a `ciphers::` type cannot be given where a suite's cipher is expected.

| Tag | `id` | Sizes |
|---|---|---|
| `key_derivation::hkdf_sha256` | 0x0001 | `hash_size` 32 (Nh); `hmac_type` = `hash::hmac_sha2_256`, the HMAC webcpp::hash's HKDF runs over |
| `key_derivation::hkdf_sha512` | 0x0003 | `hash_size` 64; `hmac_type` = `hash::hmac_sha2_512` |
| `key_encapsulation::p256_hkdf_sha256` | 0x0010 | `shared_secret_size` 32 (Nsecret), `encapsulated_key_size` 65 (Nenc), `public_key_size` 65 (Npk), `secret_key_size` 32 (Nsk); `key_derivation_type` = `hkdf_sha256` |
| `key_encapsulation::x25519_hkdf_sha256` | 0x0020 | 32, 32, 32, 32; `key_derivation_type` = `hkdf_sha256` |
| `cipher::aes128_gcm` | 0x0001 | `key_size` 16 (Nk), `nonce_size` 12 (Nn), `tag_size` 16 (Nt); `aead_type<B>` = `ciphers::gcm<ciphers::aes128<B>>` |
| `cipher::aes256_gcm` | 0x0002 | 32, 12, 16; `ciphers::gcm<ciphers::aes256<B>>` |
| `cipher::chacha20_poly1305` | 0x0003 | 32, 12, 16; `ciphers::chacha20_poly1305<B>` |
| `cipher::export_only` | 0xFFFF | none; no `aead_type` |

`id` is a `std::uint16_t`, the IANA code point, which goes into the suite identifier (D4) and lets
a program map MLS's suite number to a type. A key encapsulation also names its key types for a
backend: `keypair_type<B>` (`x25519::basic_keypair<B>`, `p256::basic_keypair<B>`),
`public_key_type<B>` (`x25519::public_key`, `p256::basic_public_key<B>`), and its family
(`families::x25519`, `families::p256`), whose default backend the suite uses (D7).

The concepts, in the header of their parameter:

- `hpke::key_derivation_function<D>`: `D::id`, `D::hash_size`, `typename D::hmac_type`, a
  webcpp::hash HMAC whose result is `hash_size` bytes and over which `hash::hkdf_extract` and
  `hash::hkdf_expand` take pieces.
- `hpke::key_encapsulation_mechanism<K>`: `K::id`, the four sizes, `typename
  K::key_derivation_type` a `key_derivation_function`, `typename K::family_type`, and the
  `keypair_type` and `public_key_type` templates, the key pair an `agreement_keypair` whose
  `agree` takes the public key.
- `hpke::suite_cipher<C>`: `C::id`, and either `C::key_size`, `C::nonce_size`, `C::tag_size` and
  an `aead_type<B>` that satisfies `secret_key_encryption::aead::cipher` with those sizes, or `C`
  is `cipher::export_only`.
- `hpke::sealing_cipher<C>`: `suite_cipher<C>` and not `export_only`; it gates every `seal` and
  `open` (D6, D7).

A program may write its own tag that satisfies a concept, but only the listed tags are tested,
documented and supported (R11).

### D3. The key encapsulations (RFC 9180 section 4.1)

`detail` holds the DHKEM, one implementation for both curves over their typed key pairs, with
`kem_suite_id` = "KEM" followed by `id` in two bytes, and `extract_and_expand(dh, kem_context)` =
`LabeledExpand(LabeledExtract("", "eae_prk", dh), "shared_secret", kem_context,
shared_secret_size)` under the key encapsulation's own key derivation:

- `encapsulate(recipient_public_key[, sender_keypair])`: an ephemeral key pair by
  `keypair_type<B>::generate()` (B8), `dh` = its agreement with `recipient_public_key` (followed,
  in the authenticated form, by `sender_keypair`'s agreement with it), `encapsulated_key` = the
  ephemeral public key's serialization, `kem_context` = `encapsulated_key` || the recipient's
  serialization (|| the sender's); returns the shared secret (`secret<shared_secret_size>`) and the
  encapsulated key. The ephemeral key pair wipes itself when it goes out of scope.
- `decapsulate(encapsulated_key, recipient_keypair[, sender_public_key])`: the ephemeral public
  key read from `encapsulated_key` (D3's validation), `dh` = `recipient_keypair`'s agreement with
  it (followed by its agreement with `sender_public_key`), `kem_context` = `encapsulated_key` ||
  `recipient_keypair.public_key()`'s serialization (|| `sender_public_key`'s).

The serialization of a public key is RFC 9180 section 7.1.1's: X25519's 32 bytes
(`public_key::bytes()`), P-256's uncompressed SEC 1 point, 65 bytes (`uncompressed()`). `dh` is
X25519's 32-byte result or P-256's raw x coordinate, as `agree` gives them; `dh` and every
intermediate are `secret<N>`s, wiped when they die.

Validation (RFC 9180 section 7.1.4) is the typed keys': a P-256 public key is on the curve when
it is made (`from_bytes`), so the recipient's, the sender's and the encapsulated key are; an
X25519 agreement that is all zero is `weak_public_key`, on the sender's side as on the
recipient's. A P-256 agreement cannot be the point at infinity: the curve has prime order and
both operands are valid.

**The encapsulated key** is a type of each key encapsulation,
`key_encapsulation::x25519_hkdf_sha256::encapsulated_key` (32 bytes) and
`p256_hkdf_sha256::encapsulated_key` (65 bytes): a regular value type, public, comparable, with
`static constexpr std::size_t size`, `static from_bytes(std::span<std::uint8_t const>)` returning
`result<encapsulated_key>` (`invalid_input_size` for another size, nothing else checked) and
`bytes()`. `begin_receiving` validates it as a public key (P-256's `from_bytes`, so
`invalid_public_key` for a point not on the curve; X25519's agreement, so `weak_public_key` for a
small-order point). It is not the curve's public key type, though it holds one's bytes: it names
what it is, cannot be given where a recipient's key is expected, and is what goes on the wire
(R5). The free `crypto::from_bytes<T>` serves it.

**`derive_from_seed`** (RFC 9180 section 7.1.3, `DeriveKeyPair`):
`K::derive_from_seed<Backend = default>(seed)` returns `result<K::keypair_type<Backend>>`:

- X25519: `dkp_prk = LabeledExtract("", "dkp_prk", seed)`, the secret key `sk =
  LabeledExpand(dkp_prk, "sk", "", 32)`, the key pair `from_secret(sk)`.
- P-256: the same `dkp_prk`; for `counter` from 0 to 255, `candidate = LabeledExpand(dkp_prk,
  "candidate", counter as one byte, 32)` (the bitmask 0xFF changes nothing), the first candidate
  that is neither zero nor at least n is the scalar; none in 256 is `invalid_secret_key`
  (RFC 9180's `DeriveKeyPairError`, probability about 2^-8192).

Every candidate is a `secret<32>`, wiped. The seed is at least `secret_key_size` bytes (R6); it
has no upper bound. The suite's `derive_from_seed` forwards to its key encapsulation's on its
backend (D7). `generate()` is the key pair's own (`suite::recipient_keypair_type::generate()`):
RFC 9180 allows any generator, and the curves' draw from `random_device` as today.

### D4. The labeled key derivation, in pieces

RFC 9180 section 4:

```
LabeledExtract(salt, label, ikm)     = Extract(salt, "HPKE-v1" || suite_id || label || ikm)
LabeledExpand(prk, label, info, L)   = Expand(prk, I2OSP(L, 2) || "HPKE-v1" || suite_id || label || info, L)
```

`detail::hpke_labeled_extract<D>(salt, suite_id, label, ikm)` returns `secret<D::hash_size>`;
`detail::hpke_labeled_expand<D>(prk, suite_id, label, info, output)` fills `output` (1 to
`255 * D::hash_size` bytes, which also fits `I2OSP(L, 2)`). Both call webcpp::hash's HKDF over
pieces (hash's change `hkdf-pieces`) on `D::hmac_type` and webcpp::hash's default HKDF backend,
`backends::hash2`:

- Extract: `hash::hkdf_extract<D::hmac_type>(salt, {"HPKE-v1", suite_id, label, ikm})`, its
  result copied into the `secret<D::hash_size>` and wiped.
- Expand: `hash::hkdf_expand<D::hmac_type>(output, prk, {length, "HPKE-v1", suite_id, label,
  info})`, `length` the two bytes of `I2OSP(L, 2)` on the stack.

`info`, `ikm` and every piece are `std::span<std::uint8_t const>` of any length: nothing is
copied, so `application_info`, a pre-shared key's id and an export's purpose have no cap, and
nothing is allocated; webcpp::hash wipes its HMAC states and blocks (hkdf-pieces D2). A refusal of
webcpp::hash cannot occur for HPKE's sizes (the output is checked here first, the pseudorandom key
is `hash_size` bytes); a backend failure of hash maps to `backend_failure`. RFC 9180's hash-input
limits (2^61 - 88 bytes and more) are beyond any `std::span` a program holds.

`suite_id` is `"KEM" || I2OSP(kem_id, 2)` inside the key encapsulation and `"HPKE" ||
I2OSP(kem_id, 2) || I2OSP(kdf_id, 2) || I2OSP(aead_id, 2)` elsewhere (0xFFFF for export-only),
both `constexpr` arrays of their suite.

HKDF is webcpp::hash's alone (R1); crypto adds the labels and the suite identifier.

### D5. The key schedule (RFC 9180 section 5.1)

`detail::hpke_key_schedule<Suite>(mode, shared_secret, application_info, pre_shared_key)`:

```
psk_id_hash          = LabeledExtract("", "psk_id_hash", id)       (id empty in base and auth)
info_hash            = LabeledExtract("", "info_hash", application_info)
key_schedule_context = mode || psk_id_hash || info_hash               (1 + 2 * hash_size bytes)
secret               = LabeledExtract(shared_secret, "secret", key)  (key empty in base and auth)
key                  = LabeledExpand(secret, "key",        key_schedule_context, key_size)
base_nonce           = LabeledExpand(secret, "base_nonce", key_schedule_context, nonce_size)
exporter_secret      = LabeledExpand(secret, "exp",        key_schedule_context, hash_size)
```

`mode` is 0x00, 0x01, 0x02 or 0x03 by the public overload that was called (D7), never a public
argument. The nonce of message `seq` is `base_nonce` with the 8 bytes of `seq`, big-endian, XORed
into its last 8 (RFC 9180's `I2OSP(seq, Nn)` of a 64-bit counter).
RFC 9180's `VerifyPSKInputs` has nothing left to check: base and auth take no pre-shared key,
psk and auth_psk take one whose key and id are both non-empty (R6). For `export_only`, `key` and
`base_nonce` are not computed (RFC 9180 section 5.3 allows it). `secret`, `key`, `psk_id_hash`
and `info_hash` are local `secret<N>`s, wiped on return; the context keeps the AEAD made from
`key` (`aead_type::from_key(key)`), `base_nonce` and `exporter_secret`. An error of the AEAD's
`from_key` (`backend_failure`, OpenSSL's `memory_functions_not_installed`) is the setup's error.

### D6. The contexts

`hpke::sender_context<Suite>` and `hpke::recipient_context<Suite>` (`Suite::sender_context_type`,
`Suite::recipient_context_type`) are made only by `begin_sending` and `begin_receiving`. They hold
the AEAD (when the cipher is not export-only), `base_nonce` and `exporter_secret` as secrets, and
a `std::uint64_t` sequence number. They are **move-only**: a copy would reuse nonces. Moved from,
every member returns `invalid_state`; destruction and move wipe their secrets, as key pairs do.
Neither is thread-safe; one context serves one ordered stream, as an AEAD object does.

| Member | `sender_context` | `recipient_context` |
|---|---|---|
| `seal(associated_data, plaintext, ciphertext)` | yes, `sealing_cipher` only | no |
| `open(associated_data, ciphertext, plaintext)` | no | yes, `sealing_cipher` only |
| `export_secret<Length>(purpose)`, `export_secret(purpose, output)` | yes | yes |
| `encapsulated_key()` | yes, the value `begin_sending` produced | no |

- `seal` writes `plaintext.size() + tag_size` bytes, the ciphertext then the tag, as RFC 9180's
  `Seal` returns them (RFC 5116's form, which MLS assumes), with the nonce `base_nonce XOR
  I2OSP(seq, nonce_size)`, then increments the sequence number. It returns `result<void>`:
  `invalid_input_size` when `ciphertext` is not exactly that size, checked first and leaving it
  untouched; `message_limit_reached` when the sequence number is `2^64 - 1`, before anything is
  written; the AEAD's own errors (`message_too_long`, `backend_failure`), with `ciphertext`
  zeroed. `plaintext` may be the first bytes of `ciphertext` (sealed in place); no other overlap.
- `open` takes the ciphertext with its tag and writes `ciphertext.size() - tag_size` bytes; it
  increments the sequence number only on success (RFC 9180 section 5.2). `invalid_input_size`
  for a ciphertext shorter than the tag or a `plaintext` of the wrong size;
  `message_limit_reached`; `authentication_failed`, with `plaintext` zeroed and the sequence
  number unchanged. `plaintext` may be the first bytes of `ciphertext`; no other overlap.
- `export_secret<Length>(purpose)` returns `result<secret<Length>>`, `LabeledExpand(exporter_secret,
  "sec", purpose, Length)`; `Length` from 1 to `Suite::max_export_size` (`255 * hash_size`) is
  checked by a `static_assert`. `export_secret(purpose, output)` fills a caller's span for a
  length known at run time, `invalid_input_size` for an empty span or one longer than
  `max_export_size`. Neither changes the context (it is `const`), and neither touches the
  sequence number. `purpose` has no cap (D4). (R3 explains the two forms.)

The sequence number is never readable or settable (owner decision 6). A test reaches it through
`detail::hpke_access` (R9) to check the overflow without 2^64 seals.

### D7. The suite and the mode from the arguments

```cpp
template <key_encapsulation_mechanism KeyEncapsulation, key_derivation_function KeyDerivation,
          suite_cipher Cipher, class Backend = default_backends>
struct suite;
```

`Backend` is one of three things (B1): `hpke::default_backends`, which takes each family's
default backend (`default_backend_t<families::x25519>` or `<families::p256>` for the key pairs,
the cipher's family's for the AEAD); one backend that serves the curve and the cipher both
(BearSSL serves P-256, both AES-GCMs and ChaCha20-Poly1305); or `hpke::backends<KeyBackend,
CipherBackend>`, one for the key pairs and one for the AEAD (X25519 on libsodium with AES-128-GCM
on BearSSL, for a native program that links no OpenSSL, whose AES-GCM is the native default). A
backend that lacks its family is refused by that family's generated refusal, which names it.

`suite` is never instantiated; its members are static. It names `key_encapsulation_type`,
`key_derivation_type`, `cipher_type`, `recipient_keypair_type` and `sender_keypair_type` (the key
encapsulation's `keypair_type` on the suite's backend), `public_key_type`,
`encapsulated_key_type`, `sender_context_type`, `recipient_context_type`, and the sizes
`encapsulated_key_size`, `tag_size` (absent for export-only) and `max_export_size`.

| Mode | Sending | Receiving |
|---|---|---|
| base (0x00) | `begin_sending(recipient_public_key, application_info)` | `begin_receiving(encapsulated_key, recipient_keypair, application_info)` |
| psk (0x01) | `begin_sending(recipient_public_key, application_info, pre_shared_key)` | `begin_receiving(encapsulated_key, recipient_keypair, application_info, pre_shared_key)` |
| auth (0x02) | `begin_sending(recipient_public_key, application_info, sender_keypair)` | `begin_receiving(encapsulated_key, recipient_keypair, application_info, sender_public_key)` |
| auth_psk (0x03) | `begin_sending(recipient_public_key, application_info, pre_shared_key, sender_keypair)` | `begin_receiving(encapsulated_key, recipient_keypair, application_info, pre_shared_key, sender_public_key)` |

The arguments keep RFC 9180's order (`SetupAuthPSKS(pkR, info, psk, psk_id, skS)`); no other
order compiles. `recipient_public_key` and `sender_public_key` are `public_key_type`,
`recipient_keypair` and `sender_keypair` are `recipient_keypair_type const&`,
`encapsulated_key` is `encapsulated_key_type`, `application_info` is
`std::span<std::uint8_t const>`, `pre_shared_key` is `hpke::pre_shared_key`. `begin_sending`
returns `result<sender_context_type>`, `begin_receiving` `result<recipient_context_type>`.

The single-shot calls (RFC 9180 section 6), for a `sealing_cipher` only:

- `suite::seal(recipient_public_key, application_info, associated_data, plaintext, ciphertext
  [, pre_shared_key][, sender_keypair])` returns `result<encapsulated_key_type>`, `ciphertext`
  sized as the context's `seal` requires: `begin_sending` then one `seal`.
- `suite::open(encapsulated_key, recipient_keypair, application_info, associated_data,
  ciphertext, plaintext[, pre_shared_key][, sender_public_key])` returns `result<void>`:
  `begin_receiving` then one `open`.

`hpke::pre_shared_key` is an aggregate of two views, `std::span<std::uint8_t const> key` and
`std::span<std::uint8_t const> id`, written `hpke::pre_shared_key{key, id}` at the call; it owns
nothing, and the caller keeps and erases the key. A single span does not convert to it.

**Misuse does not compile.** An argument list that is none of the table's (a `sender_keypair`
passed to `begin_receiving`, a `sender_public_key` passed to `begin_sending`, the pre-shared key
after the sender's key, a key of another curve or backend, a bare span where a key is expected)
finds no overload; a constrained catch-all of each name stops the build with one message listing
the four forms (B2). `seal` and `open` of an export-only suite, single-shot or on a context, are
excluded by `requires sealing_cipher<Cipher>` with a message saying an export-only suite only
exports. `open` does not exist on a sender context nor `seal` on a recipient context.

### D8. The four forms

Every operation that calls a backend has the four forms; the others are synchronous only, member
and free (uniform-types' R4).

| Operation | Member | Free | Asynchronous |
|---|---|---|---|
| set up | `Suite::begin_sending(...)`, `Suite::begin_receiving(...)` | `hpke::begin_sending<Suite>(...)`, `hpke::begin_receiving<Suite>(...)` | `Suite::async_begin_sending(executor, ..., token)`, free `hpke::async_begin_sending<Suite>(executor, ..., token)`; the same for receiving |
| single-shot | `Suite::seal(...)`, `Suite::open(...)` | `hpke::seal<Suite>(...)`, `hpke::open<Suite>(...)` | `async_seal`, `async_open`, member and free |
| on a context | `sender.seal(...)`, `recipient.open(...)` | `hpke::seal(sender, ...)`, `hpke::open(recipient, ...)` | `sender.async_seal(executor, ..., token)`, `hpke::async_seal(executor, sender, ..., token)`; the same for `open` |
| derive a key pair | `Suite::derive_from_seed(seed)`, `K::derive_from_seed<B>(seed)` | `hpke::derive_from_seed<Suite>(seed)` | `async_derive_from_seed`, member and free |
| export | `context.export_secret<L>(purpose)`, `export_secret(purpose, output)` | `hpke::export_secret<L>(context, purpose)`, `hpke::export_secret(context, purpose, output)` | none: it calls no backend (HMAC only) |

The free forms live in `hpke`, the namespace of the construction, not in `crypto` (R2). The
asynchronous members are declared in their classes and defined in `async.hpp`, with the
synchronous arguments between the executor and the token, as every other's; on a synchronous
backend they run the synchronous member and complete through `asio::post`, never inline. Their
completion signatures: `void(error_code, sender_context_type)`,
`void(error_code, recipient_context_type)`, `void(error_code, encapsulated_key_type)` for the
single-shot seal, `void(error_code)` for an open or a context's seal, `void(error_code,
recipient_keypair_type)` for `derive_from_seed`; on an error the value is empty (a context or key
pair that refuses with `invalid_state`, a zero encapsulated key). Every argument the caller
passes by reference or as a view (keys, spans, the pre-shared key's views, the context) is the
caller's until the completion, as in every other asynchronous call of crypto. On a backend whose
`detail::asynchronous_backend_v` is true they stop the build (R8).

### D9. Errors

| RFC 9180 (section 8.2) | crypto |
|---|---|
| `ValidationError`, `DeserializeError` of a public key or an encapsulated key | `invalid_public_key` (P-256: not on the curve; any: another size, at `from_bytes`) |
| `EncapError`, `DecapError` (an all-zero X25519 agreement) | `weak_public_key` |
| `OpenError` | `authentication_failed` |
| `MessageLimitReachedError` | `message_limit_reached`, **new value 21** |
| `DeriveKeyPairError` | `invalid_secret_key` |
| the PSK checks of `VerifyPSKInputs` | none left (D5); a short key or an empty id is refused (R6) |
| an export longer than `255 * Nh` | `invalid_input_size` (the span form); a `static_assert` (the template form) |

`error::message_limit_reached = 21`, message "the context has sealed or opened as many messages
as its nonce allows", joins the category's fixed values, never reused, with `error.hpp`'s comment,
`error_test` and the guide's error table. Every other error is one crypto already has. A wrong
`sender_public_key` in auth mode is found only at `open`, as `authentication_failed`
(RFC 9180 section 8.2's implicit error).

### D10. Secrets, timing and memory

- Every public function that computes on a secret (every member and free function above,
  `export_secret` included) holds `detail::timing_guard` as its first statement, sets arm64's
  DIT for the call, and joins the timing coverage tests of the backends its suites call (B6).
- Secrets live in `secret<N>` or in the context and are wiped on destruction and move; an output
  span that a failed open or seal leaves is zeroed, as the AEADs' are. A caller's own buffers
  (the plaintext, a pre-shared key) are the caller's to erase with `erase_secret`.
- No secret comparison is HPKE's: the AEAD checks its tag in constant time and X25519 its
  all-zero result; `constant_time_equal` is what the guide tells a program to compare an
  exported secret with, and what the tests use.
- `derive_from_seed` for P-256 branches on whether a candidate is a valid scalar, which reveals
  only that an event of probability 2^-32 happened, as P-256's `generate` loop does today; the
  verdict is marked public for the constant-time lane (`WEBCPP_CRYPTO_DETAIL_DECLASSIFY`).
  Everything else is straight-line.
- Nothing allocates on the C++ heap: contexts hold fixed arrays and the AEAD's own state, and the
  labeled HKDF reads its inputs in place. A counting `operator new` test proves it for every
  suite on the default backends (OpenSSL's own AEAD allocations, where a program names OpenSSL,
  are its page's, as today).

### D11. Tests

- **RFC 9180's vectors**: the CFRG file (cfrg/draft-irtf-cfrg-hpke @ 5f503c5,
  `test-vectors.json`, B3), its 64 entries with `kem_id` 0x0010 or 0x0020, `kdf_id` 0x0001 or
  0x0003 and any `aead_id` (two key encapsulations by two key derivations by four ciphers by four
  modes), each entry checked through every public path: `derive_from_seed(ikmR)` (and `ikmS`)
  gives `pkRm` and `skRm` (R7 for X25519); the sender set up with `ikmE` through the test seam
  (R9) gives `enc`; `detail::hpke_access` reads `shared_secret`, `key_schedule_context`,
  `secret`, `key`, `base_nonce` and `exporter_secret`; the 257 `encryptions` are sealed in order
  on one sender context and give each `ct`, and opened in order on one recipient context made by
  the public `begin_receiving`; the three `exports` give `exported_value` from both contexts. The
  export-only entries (no encryptions) are checked for the key schedule and the exports. Read at
  run time with Boost.JSON, as Wycheproof's are, on every target.
- **The four modes through the public API**: for every suite of the 64, base, psk, auth and
  auth_psk round trips through `begin_*` and through the single-shot calls, and the refusals: a
  wrong `sender_public_key`, a wrong pre-shared key or id, a changed associated data, a changed
  ciphertext and a changed encapsulated key each fail with `authentication_failed`, the output
  zeroed and the sequence unchanged; a small-order X25519 encapsulated key fails with
  `weak_public_key`; a P-256 point off the curve with `invalid_public_key`.
- **Sequence**: through the seam, a context at `2^64 - 2` seals once, then refuses with
  `message_limit_reached`; a failed open does not advance it.
- **Long inputs**: an `application_info` of 4 KiB, 64 KiB and 1 MiB, an associated data and a
  pre-shared key id of 64 KiB, and an export purpose of 64 KiB round-trip with no allocation; for
  each, the key schedule's values match a second computation in the test that concatenates the
  labeled input on the heap and calls webcpp::hash's single-buffer `hkdf_extract` and
  `hkdf_expand` (within `hkdf_max_application_info_size` for Expand's info, and beyond it its
  pieces forms on one concatenated piece), so the labels and their order are pinned.
- **OpenSSL's HPKE as a cross-check** (`OSSL_HPKE_*`, OpenSSL 3.5.9, wherever the superproject
  builds OpenSSL), within its limits: `application_info` at most 1024 bytes, a pre-shared key, its
  id and an export purpose of 32 to 66 bytes, the id with no zero byte. For each of the 64 suites
  and each mode, on random inputs: crypto seals and OpenSSL opens, OpenSSL seals and crypto opens,
  both export the same secrets, and with the same ephemeral seed (`OSSL_HPKE_CTX_set1_ikme` and
  the seam) the same encapsulated key and ciphertexts; `derive_from_seed` agrees with
  `OSSL_HPKE_keygen` given the same seed.
- **Marmot's recovery key** (marmot-protocol/marmot @ 36757fe, `features/account-sync.md`): its
  vector (all-zero entropy, HKDF-SHA256 with its salt and info, then `DeriveKeyPair`) through
  `hash::hkdf` and `x25519_hkdf_sha256::derive_from_seed`, its public key as the document prints
  it (B4).
- **Message tests** (`webcpp.compile-diagnostic`): `seal` on an export-only suite and on its
  sender context; `open` on a sender context; `begin_receiving` given a sender key pair;
  `begin_sending` given a sender public key; the pre-shared key after the sender key; a P-256 key
  given to an X25519 suite; a context copied; a single span given as a pre-shared key;
  `export_secret<0>` and one longer than `max_export_size`; an asynchronous call on the stand-in
  browser backend.
- **Lanes**: every target (native, Emscripten, wasip2, wasip3), MSVC (the MSVC cases list gains
  the vector and round-trip tests), gcc, the constant-time lane (D10's paths, B6), the counting
  test, the Linux lint.

### D12. The names, RFC 9180 to crypto

| RFC 9180 | crypto |
|---|---|
| KEM, KDF, AEAD | key encapsulation (`key_encapsulation::`), key derivation (`key_derivation::`), cipher (`cipher::`) |
| `DHKEM(X25519, HKDF-SHA256)`, `DHKEM(P-256, HKDF-SHA256)` | `key_encapsulation::x25519_hkdf_sha256`, `p256_hkdf_sha256` |
| `HKDF-SHA256`, `HKDF-SHA512` | `key_derivation::hkdf_sha256`, `hkdf_sha512` |
| `AES-128-GCM`, `AES-256-GCM`, `ChaCha20Poly1305`, `Export-only` | `cipher::aes128_gcm`, `aes256_gcm`, `chacha20_poly1305`, `export_only` |
| `kem_id`, `kdf_id`, `aead_id` | `key_encapsulation_type::id`, `key_derivation_type::id`, `cipher_type::id` |
| `Nsecret`, `Nenc`, `Npk`, `Nsk` | `shared_secret_size`, `encapsulated_key_size`, `public_key_size`, `secret_key_size` |
| `Nh` | `hash_size` |
| `Nk`, `Nn`, `Nt` | `key_size`, `nonce_size`, `tag_size` |
| `mode_base`, `mode_psk`, `mode_auth`, `mode_auth_psk` | implied by the arguments (D7) |
| `pkR`, `skR` | `recipient_public_key`, `recipient_keypair` |
| `pkS`, `skS` | `sender_public_key`, `sender_keypair` |
| `pkE`, `skE` | the ephemeral key pair, internal |
| `enc` | `encapsulated_key` (`Suite::encapsulated_key_type`, `sender.encapsulated_key()`) |
| `info` | `application_info` |
| `aad` | `associated_data` |
| `pt`, `ct` | `plaintext`, `ciphertext` |
| `psk`, `psk_id` | `pre_shared_key{key, id}`, `pre_shared_key_id` in prose |
| `exporter_context`, `L` | `purpose`, `Length` or the output's size |
| `GenerateKeyPair()` | `Suite::recipient_keypair_type::generate()` |
| `DeriveKeyPair(ikm)` | `Suite::derive_from_seed(seed)`, `K::derive_from_seed<B>(seed)` |
| `SerializePublicKey`, `DeserializePublicKey` | `public_key.bytes()` (X25519), `uncompressed()` (P-256); `from_bytes` |
| `SerializePrivateKey`, `DeserializePrivateKey` | `keypair.secret()`, `from_secret` (R7) |
| `Encap`, `Decap`, `AuthEncap`, `AuthDecap` | internal (`detail`), reached through `begin_*` |
| `SetupBaseS`, `SetupPSKS`, `SetupAuthS`, `SetupAuthPSKS` | `Suite::begin_sending(...)` |
| `SetupBaseR`, `SetupPSKR`, `SetupAuthR`, `SetupAuthPSKR` | `Suite::begin_receiving(...)` |
| `Context<S>`, `Context<R>` | `hpke::sender_context<Suite>`, `hpke::recipient_context<Suite>` |
| `ContextS.Seal(aad, pt)` | `sender.seal(associated_data, plaintext, ciphertext)` |
| `ContextR.Open(aad, ct)` | `recipient.open(associated_data, ciphertext, plaintext)` |
| `Context.Export(exporter_context, L)` | `context.export_secret<L>(purpose)`, `export_secret(purpose, output)` |
| `Seal<MODE>`, `Open<MODE>` | `Suite::seal(...)`, `Suite::open(...)` |
| `SendExport<MODE>`, `ReceiveExport<MODE>` | not offered: `begin_*` then `export_secret` (R10) |
| `seq`, `ComputeNonce`, `IncrementSeq` | internal |
| `suite_id`, `LabeledExtract`, `LabeledExpand`, `ExtractAndExpand` | internal (`detail`) |
| `shared_secret`, `key_schedule_context`, `secret`, `key`, `base_nonce`, `exporter_secret` | internal; the tests read them through `detail::hpke_access` |
| `ValidationError`, `DeserializeError`, `EncapError`, `DecapError`, `OpenError`, `MessageLimitReachedError`, `DeriveKeyPairError` | D9's table |

## Rulings

- **R1: the labeled HKDF is webcpp::hash's HKDF over pieces** (owner decision 10): HPKE calls
  `hash::hkdf_extract` and `hash::hkdf_expand` with `"HPKE-v1"`, the suite identifier, the label
  and the input as pieces, so nothing is concatenated, nothing capped and nothing allocated, and
  HKDF is computed in one library. This change depends on hash's `hkdf-pieces`, which lands
  first.
- **R2: the free forms live in `hpke`**: `hpke::begin_sending<Suite>(...)`, `hpke::seal<Suite>(...)`,
  `hpke::seal(sender, ...)`. The AEADs' free `seal` and `open` live in
  `crypto::secret_key_encryption::aead`, the boxes' in `public_key_encryption`, each constrained
  by its concept; an HPKE context is not an AEAD (no nonce argument, a counter inside), and
  `begin_sending` means nothing outside HPKE. Confirmed by the owner (owner decision 11).
- **R3: `export_secret` has a template length and a span form.** Owner decision 4 names it
  `export_secret(purpose, length)`. With no heap, a run-time length needs the caller's buffer or a
  result as large as `255 * hash_size` (16,320 bytes for HKDF-SHA512) on the stack; so the length
  is a template argument where it is known at compile time, as every use in MLS and Marmot is
  (`export_secret<32>(purpose)`, returning a `secret<32>`), and the output span's size where it is
  not (`export_secret(purpose, output)`). Confirmed by the owner (owner decision 12).
- **R4: `begin_sending` returns the context, which holds the encapsulated key**
  (`sender.encapsulated_key()`), rather than a pair: one value to keep, and the key to send is
  where the context that needs it to be sent is.
- **R5: the encapsulated key is a type of its own per key encapsulation**, not the curve's public
  key type, though its bytes are one: RFC 9180 treats `enc` as opaque bytes on the wire, and a
  distinct type keeps it from being given as a recipient's key. `from_bytes` checks its size only;
  `begin_receiving` validates the point (D3).
- **R6: the lower bounds RFC 9180 sets are checked; no upper bound exists.** A pre-shared key
  shorter than 32 bytes is `invalid_key_size` (RFC 9180 section 5.1.2: it MUST have at least 32
  bytes of entropy; OpenSSL refuses below 32 too), an empty id is `invalid_input_size`
  (`VerifyPSKInputs`: a key without an id is inconsistent), a seed shorter than `secret_key_size`
  is `invalid_input_size` (section 7.1.3: it SHOULD have at least `Nsk` bytes of entropy; MLS and
  Marmot pass 32 or 64). These are minimums, not the caps owner decision 6 excludes; the owner
  confirmed refusing both (owner decision 13).
- **R7: an X25519 key pair from `derive_from_seed` keeps the unclamped secret.** `secret()`
  returns the 32 bytes `LabeledExpand` gave, which are the CFRG vectors' `skRm`; RFC 9180's
  `SerializePrivateKey` would clamp them, but every conforming `DeserializePrivateKey` clamps its
  input, and X25519 clamps on use, so both forms are the same key. The vector test compares
  `secret()` with `skRm` and the clamped forms of both. `from_secret(secret())` gives the same key
  pair. No HPKE-specific private key serialization is added.
- **R8: no asynchronous HPKE on the browser backend in this change**: the asynchronous forms
  exist on every native backend and stop the build on a backend whose
  `detail::asynchronous_backend_v` is true, with "webcpp::crypto: WebCrypto has no HPKE; the
  asynchronous HPKE calls run on a native backend". Part B decides whether to compose WebCrypto's
  X25519, P-256, HKDF and AES-GCM into one.
- **R9: the deterministic ephemeral key is a test seam in `detail`**, `detail::hpke_access::
  begin_sending_with_ephemeral_seed<Suite>(ephemeral_seed, ...)`, as `detail::p_curve_access`
  and `async_access` are seams; it is not documented, not in the guide, and a program that uses
  it reuses an ephemeral key at its own peril. The same type reads the key schedule's values and
  sets a context's sequence number for the tests.
- **R10: no single-shot export**: RFC 9180 section 6.2's `SendExport` and `ReceiveExport` are
  `begin_sending` (or `begin_receiving`) followed by `export_secret`; MLS's external join uses
  exactly that. They can join later as two more names with no interface change.
- **R11: the suite parameters are closed in practice**: the concepts accept any tag that meets
  them, but the guide documents, and the tests cover, only D2's tags; another tag is the
  program's responsibility.
- **R12: the order**: after crypto/uniform-types (its typed X25519 keys, the
  `secret_key_encryption::aead` concepts and the factory names) and after hash's `hkdf-pieces`
  (R1); independent of crypto/formats and crypto/backend-concepts (HPKE adds no engine
  and uses no format), rebasing on whichever merges first.

## Builder's calls

Settled while reading the change as a builder would; each may be changed by the plan without
returning to the owner.

- **B1: the suite's backend.** `hpke::default_backends` and `hpke::backends<KeyBackend,
  CipherBackend>` are empty tags in `hpke.hpp`; `suite` resolves the key pair types and the AEAD
  type through a `detail` trait that maps each of the three forms of `Backend` to a key backend
  and a cipher backend. A single named backend applies to both; a family it lacks is refused by
  that family's existing refusal. The split form exists because no single shipped backend has
  X25519 and AES-128-GCM both: MLS suite 0x0001 on a native program without OpenSSL is
  `suite<x25519_hkdf_sha256, hkdf_sha256, aes128_gcm, backends<backends::sodium,
  backends::bearssl>>`. `suite::backend_type` is the `Backend` argument as given.
- **B2: the catch-all diagnostics.** Each of `begin_sending`, `begin_receiving`, `seal` and
  `open` has a last overload `template <class... Arguments> requires (no other overload matches)`
  whose body is a `static_assert` with a fixed message listing the four argument lists of D7's
  table; the message tests pin it.
- **B3: the vectors' source.** The superproject gains a shallow test-data submodule
  `third_party/libs/hpke` (cfrg/draft-irtf-cfrg-hpke at 5f503c5), a `third_party/Jamfile` entry
  that exposes `test-vectors.json` to tests through a define as `WEBCPP_TEST_WYCHEPROOF` does
  (`WEBCPP_TEST_HPKE`), wasmtime given the directory, and a row in CODING-GUIDELINES.md's
  third-party table. The builder checks the repository's licence before pinning; if it does not
  allow redistribution as test data, the file is fetched by the lane at that commit and its
  SHA-256 checked, and the plan says so.
- **B4: the Marmot vector** is copied into the test as constants with its source and commit in a
  comment (a few hex strings, facts); if the document at 36757fe prints no public key, the test
  checks the derived key pair against OpenSSL's `OSSL_HPKE_keygen` with the same seed instead.
- **B5: wiping.** The HMAC states and blocks are webcpp::hash's to wipe (hkdf-pieces D2); the
  labeled Extract's result, a `hash::hmac_*::result_type`, is copied into a `secret<hash_size>`
  and wiped with `erase_secret` at once, and the stack copy of `I2OSP(L, 2)` is public.
- **B6: timing coverage and the constant-time lane.** The coverage tests of libsodium and
  BearSSL gain the HPKE functions of the suites on them; the constant-time lane's paths gain one
  sealing and one opening path per key encapsulation (X25519 with ChaCha20-Poly1305 on libsodium,
  P-256 with AES-128-GCM on BearSSL), base and auth_psk, under the lane's existing suppressions.
- **B7: inputs are byte spans only**: `application_info`, `associated_data`, `purpose`, seeds
  and pre-shared keys are `std::span<std::uint8_t const>`, as every input in crypto; no
  `std::string_view` overloads.
- **B8: the ephemeral key** is drawn by the key pair's `generate()`, not by `derive_from_seed` of
  random bytes: RFC 9180 allows either, and `generate` already draws from `random_device` with its
  error (`entropy_unavailable`), which `begin_sending` and the single-shot `seal` pass on.
- **B9: the guide and the tables.** `doc/public_key_encryption.adoc` gains an HPKE section (what
  it is for, the suites, the four modes as four calls, D12's table, MLS's and Marmot's uses, the
  limits of OpenSSL's for comparison); `crypto.json`'s namespace and use-case rows gain HPKE, with
  no family entry (it has no backend), and the generated files are rerun, never edited; an example
  `example/hpke_base.cpp` seals to an X25519 key in base mode and exports a secret.
- **B10: empty inputs** are valid wherever RFC 9180 allows them: an empty `application_info`,
  `associated_data`, plaintext (the ciphertext is the tag alone) and export purpose.
- **B11: the contexts' storage** is the AEAD object, `std::array<std::uint8_t, nonce_size>` for
  the base nonce and `secret<hash_size>` for the exporter secret, plus the sequence number and,
  on the sender, the encapsulated key; nothing else, and no padding for export-only beyond the
  exporter secret.
- **B12: `noexcept`** on every function, as every crypto function that returns a `result`.
- **B13: two free `seal`s in `hpke`**: `hpke::seal<Suite>(recipient_public_key, ...)` (single
  shot, the suite named) and `hpke::seal(sender, ...)` (a context, deduced) are told apart by
  their constraints (the second requires a `sender_context`); the same for `open`.
- **B14: `encapsulated_key()`** returns `encapsulated_key_type const&`; moved from, the sender
  context's other members refuse and this one returns the zero value (it is public data).
- **B15: no benchmark and no size measurement** in this change: HPKE adds a few HMACs to an
  agreement and an AEAD, both already measured; a later measurement is a release build's, never a
  debug build's.

## Rulings made while building (2026-12-04)

Settled by the builder where the design left a choice open or met a fact it did not foresee; each
keeps the owner's decisions and the design's rulings.

- **R13: the asynchronous forms take one pack**, `Suite::async_begin_sending(executor,
  arguments_then_token...)` and the same for `async_begin_receiving`, the single-shot `async_seal`
  and `async_open`, member and free: the synchronous arguments then the completion token, the
  arguments kept until the call runs as the synchronous call takes them (a span as a span, writable
  where the argument is; a key, an encapsulated key and a pre-shared key by value; a key pair,
  which cannot be copied, by reference) and handed to the synchronous overloads. Why: the four
  argument lists stay the synchronous overloads' alone, with one catch-all diagnostic; sixteen more
  declarations, each repeating them, would add nothing a reader needs. `async_derive_from_seed`
  and the contexts' `async_seal` and `async_open` keep their fixed signatures.
- **R14: the encapsulated key is default-constructible, to its zero value**, public: a regular
  value type, as R5 calls it, which a moved-from sender holds (B14) and an error completion gives.
  No recipient accepts it: X25519's agreement refuses it as `weak_public_key`, P-256's
  `from_bytes` as `invalid_public_key`; the tests check both.
- **R15: `default_backends` and `backends<KeyBackend, CipherBackend>` are declared in
  `hpke/context.hpp`**, which `hpke.hpp` includes, rather than in `hpke.hpp` (B1): the contexts'
  AEAD type is resolved from them. `detail::hpke_access` is in `hpke.hpp`, beside the setups it
  calls. What a program writes is unchanged.
- **R16: the catch-alls test the four argument lists through declared-only functions**
  (`detail::hpke_forms<Suite>`, the four forms' parameter types, never defined), so that a call
  that converts (a vector to a span) still reaches its real overload and any other list reaches
  the catch-all and its one message (B2). A braced `{}` argument, which no template deduces,
  reaches no catch-all: the compiler's own "no matching function" names the candidates.
- **R17: `export_secret<Length>` declares `result<secure::secret<Length>>` for every valid
  length and a one-byte secret outside the bounds**, so that its `static_assert` with the bounds is
  the build's only error (`secure::secret<0>` would add webcpp::secure's own); the message test
  pins it.
- **R18: the counting test runs on the backends that allocate nothing**, libsodium and BearSSL
  (X25519 beside BearSSL's AEADs, P-256 wholly on BearSSL), every suite: OpenSSL's AES-GCM,
  AES-GCM's native default, allocates its context on the C heap, which the counting test counts
  with operator new's, and is its page's (D10).
- **R19: OpenSSL's limits include a plaintext of at least one byte**: `OSSL_HPKE_seal` refuses an
  empty one, which RFC 9180 allows; the cross-check seals 1, 17 and 300 bytes, and the empty
  message is checked by `hpke_test` (B10).
- **R20: two vector programs**: on the defaults, every target (natively AES-GCM on OpenSSL), and
  with BearSSL's AEADs (P-256 wholly on BearSSL, X25519 on `backends<sodium, bearssl>`, MLS's suite
  natively without OpenSSL, the spec's first scenario), so that every vector runs on both AES-GCM
  backends natively. The key encapsulation's and the key schedule's values are read through the
  `detail` functions the setups call (`hpke_dhkem`, `hpke_key_schedule`), not stored in the
  contexts (B11); `detail::hpke_access` keeps the seam and the sequence number (R9).
- **R21: the vectors' superproject change lands first, on its own branch**: a library's CI checks
  out webcpp's `main`, so `third_party/libs/hpke` and `/third_party//hpke` must be on `main` before
  crypto's tests run there. The superproject's pull request `third_party/hpke-vectors` (the
  submodule, `third_party/Jamfile`, the pin and refusal tests of `tools/test/third_party_test.py`,
  the guidelines' table, the release notes) merges before crypto's; the gitlink of crypto follows
  in its own pull request. The repository's licence (B3): an IETF Contribution under the IETF
  Trust's Legal Provisions, code components under the Simplified BSD License; the submodule
  redistributes nothing.
- **R22: the constant-time paths derive the ephemeral key from a secret seed through the test
  seam**: the generator's draws are not marked secret by the checkers, so a path with `generate()`
  would trace nothing of the sender's agreement. dudect gains HPKE's key schedule against its
  shared secret (`hpke_key_schedule`, P-256, HKDF-SHA256 and AES-128-GCM on BearSSL, auth_psk) with
  its A/A control (`hpke_key_schedule_aa`): the composition HPKE adds, the curves and AEADs keeping
  their own cases. The lane's path list in `crypto.json` names HPKE's.
- **R23: twelve message tests**, D11's list (the two export lengths in one test), with the
  specification's `ciphers::aes128_gcm` given as a suite's cipher; each has its MSVC twin in
  `test/msvc`.
- **R24: crypto's changelog keeps ten lines**: its unreleased section was at the limit, so its two
  PEM lines became one and HPKE's line took the other place.

- **R25: webcpp::hash writes `max` and `min` in parentheses**: HPKE's headers include
  webcpp::hash's HKDF, whose `detail/limits.hpp` wrote `std::numeric_limits<std::size_t>::max()`,
  which a bare `<windows.h>` before it turns into MSVC's C2589; crypto's `windows_h_before` test
  found it on MSVC 14.3. webcpporg/hash's branch `hash/windows-h-macros` parenthesizes every `max`
  and `min` of its headers and adds the test `windows_h`; the superproject's gitlink of hash moves
  with the vectors (R21), before crypto's pull request.
- **R26: no fuzz target**: crypto's fuzz lane fuzzes its formats' decoders; HPKE decodes nothing:
  its untrusted inputs are an encapsulated key of a fixed size, which the curves' fuzzed
  `from_bytes` validates, and AEAD ciphertexts, which the tag rejects.

## Risks / Trade-offs

- **A dependency on a hash change** (R1): HPKE cannot start before `hkdf-pieces` merges; that
  change is small and lands first.
- **The mode by overload** puts eight `begin_*` overloads and eight single-shot ones on each
  suite; the catch-all (B2) keeps a wrong call's diagnostic to one message.
- **A 64-bit sequence number** where RFC 9180 allows 96 bits: 2^64 messages per context are
  beyond any use, and both major libraries do the same.
- **OpenSSL's limits** confine the cross-check to short inputs; the long-input path rests on the
  RFC vectors (64-byte inputs), webcpp::hash's own tests of its pieces forms, and the agreement
  with `hash::hkdf_*` on long ones.

## Migration Plan

Nothing migrates: HPKE is new. After crypto/uniform-types and hash's `hkdf-pieces` merge:
branches `crypto/hpke` of webcpporg/crypto, webcpporg/proposals and the superproject (the vectors
submodule); local verification on every lane; merged by the controller; one CI at the end.

## As built

Built on 2026-12-04: crypto's branch `crypto/hpke` (one commit), the superproject's
`third_party/hpke-vectors` (webcpporg/webcpp#66, the vectors, R21) and hash's
`hash/windows-h-macros` (webcpporg/hash#20, R25). Local verification, crypto's tests and examples:
clang and gcc-15 natively, wasip2, wasip3 and Emscripten, every target clean (first run 684, 489,
634, 616 and 410 passed, then the final head's rebuilt targets); MSVC 14.3 and 14.5 x64 debug
690 passed each on the first run, whose five failures (C2589 of hash's `max` after a bare
`<windows.h>`, C4459 of the asynchronous test's globals) were fixed (R25), then 273 rebuilt targets
passed each on the final head, no new failure; the constant-time lane on Linux (memcheck,
MemorySanitizer and dudect, HPKE's paths and `hpke_key_schedule` |t| 1.45, its A/A control 1.32)
and natively; the macOS lint and the Linux lint clean. Each test was seen failing first: one label
changed (576 failed exports in the vectors), the pre-shared key's bound at 31 (16 suites).
