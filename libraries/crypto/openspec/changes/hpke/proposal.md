## Why

Hybrid Public Key Encryption (RFC 9180) is the standard way to encrypt to a public key: a key
encapsulation (an ephemeral Diffie-Hellman with the recipient's key), a key schedule over HKDF,
and an AEAD, with four modes (base, a pre-shared key, an authenticated sender, both) and a secret
exporter. webcpp::crypto has every primitive it is made of, X25519 and P-256 agreement, HKDF in
webcpp::hash, AES-GCM and ChaCha20-Poly1305, but not the construction: its only encryption to a
public key is libsodium's sealed box, which interoperates with nothing outside libsodium.

The motivating consumers need it as RFC 9180 says, byte for byte:

- **MLS (RFC 9420)** seals every UpdatePath node secret and every Welcome with HPKE in base mode,
  derives every tree key pair with HPKE's `DeriveKeyPair`, and starts an external join with
  HPKE's exporter. Its mandatory suite, 0x0001, is DHKEM(X25519, HKDF-SHA256), HKDF-SHA256 and
  AES-128-GCM; its HPKE `info` is the serialized context, kilobytes for a Welcome.
- **Marmot** (MLS over Nostr, marmot-protocol/marmot @ 36757fe) requires MLS suite 0x0001, seals
  account-sync history keys and backups to HPKE keys, and derives its recovery key pair with
  `DeriveKeyPair` from a BIP-39 entropy.

The existing C APIs do not serve them as they are: OpenSSL caps `info` at 1024 bytes and a
pre-shared key's id at 66 NUL-terminated bytes; BoringSSL has neither the pre-shared-key modes
nor HKDF-SHA512 nor the export-only AEAD; neither has a single-shot call. On 2026-11-23 the owner
decided that crypto implements all of RFC 9180 itself, composed from its own primitives, with
names a reader understands without the RFC beside them.

## What Changes

- **HPKE in `crypto::public_key_encryption::hpke`**, beside the boxes:
  `<webcpp/crypto/public_key_encryption/hpke.hpp>` and its parts
  `hpke/key_encapsulation.hpp`, `hpke/key_derivation.hpp` and `hpke/context.hpp`. No new backend:
  the key encapsulation is X25519's or P-256's agreement, the key schedule is webcpp::hash's
  HKDF over input pieces (hash's change `hkdf-pieces`), the encryption is crypto's AES-GCM or
  ChaCha20-Poly1305 (`crypto::ciphers`, through the `secret_key_encryption::aead::cipher`
  concept). `crypto::hybrid` stays reserved for post-quantum hybrids.
- **Suites as types**, `hpke::suite<KeyEncapsulation, KeyDerivation, Cipher[, Backend]>`, each
  parameter checked by a concept: `key_encapsulation::x25519_hkdf_sha256`,
  `key_encapsulation::p256_hkdf_sha256`; `key_derivation::hkdf_sha256`,
  `key_derivation::hkdf_sha512`; `cipher::aes128_gcm`, `cipher::aes256_gcm`,
  `cipher::chacha20_poly1305`, `cipher::export_only` (the first three wrapping `ciphers::`
  types). Every combination is RFC 9180's, and MLS suite 0x0001 is
  `hpke::suite<x25519_hkdf_sha256, hkdf_sha256, aes128_gcm>`.
- **Readable names**: `associated_data` (aad), `application_info` (info),
  `hpke::pre_shared_key{key, id}` (psk, psk_id), `encapsulated_key` (enc),
  `recipient_public_key` and `recipient_keypair` (pkR, skR), `sender_keypair` and
  `sender_public_key` (skS, pkS), `derive_from_seed(seed)` (DeriveKeyPair, kx's name),
  `export_secret(purpose, ...)` (Export), `begin_sending` and `begin_receiving` (SetupS, SetupR)
  returning a `sender_context` and a `recipient_context`, with `seal`, `open` and
  `export_secret`; the single-shot `suite::seal` and `suite::open`. The design's table maps every
  RFC name to crypto's.
- **The mode follows from the arguments**, with no mode tag: `begin_sending(recipient_public_key,
  application_info)` is base; adding a `pre_shared_key` is psk; adding a `sender_keypair` is auth;
  both is auth_psk; `begin_receiving` mirrors it with `sender_public_key`. A call that would be a
  misuse (a sender's key on the receiving side, a key of another suite, an export-only suite's
  `seal`) does not compile.
- **No size caps** on `application_info`, `associated_data`, the pre-shared key, its id, or an
  export's purpose: the labeled HKDF passes its inputs as pieces to webcpp::hash's HKDF, never
  copying them into a buffer, so a Welcome's kilobytes of context cost no allocation. A
  pre-shared key and a seed shorter than 32 bytes are refused. The sequence number is
  internal, never exposed; its overflow is an error result, `message_limit_reached`, a new value
  of `crypto::error`.
- **crypto's conventions**: `result<>` errors, the four mirrored forms (member and free,
  synchronous and asynchronous) for every operation that calls a backend, every secret wiped,
  typed keys from `curves::x25519` and `curves::p256`, move-only contexts, no heap.
- **Tests**: every RFC 9180 test vector of the supported suites (64 of the CFRG file's 128, the
  four modes, 257 encryptions and three exports each, with the X25519 secret keys' clamping
  caveat handled), OpenSSL's HPKE as a cross-check within its limits, a long `application_info`
  of several kilobytes, and the misuses as compile-time diagnostics.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `crypto`: encryption to a public key by RFC 9180's HPKE, on X25519 and P-256, in all four
  modes, with the exporter and the export-only cipher.

## Impact

- **Kind:** a wrapper (`"port-of": null`), as the genesis.
- **Breaking:** no; new names only, and one new error value (21). Order: after
  crypto/uniform-types, whose typed X25519 keys, AEAD names and factory names it builds on, and
  after webcpp::hash's `hkdf-pieces` (`libraries/hash/openspec/changes/hkdf-pieces/`), whose HKDF
  over pieces it calls; it does not wait for crypto's formats or backend-concepts, and rebases on
  whichever merges first.
- **Implementation:** webcpporg/crypto (`include/webcpp/crypto/public_key_encryption/hpke.hpp`,
  `hpke/*.hpp`, `async.hpp`, `error.hpp`, tests, message tests, the constant-time lane's paths,
  an example, `doc/`, `doc/tables/crypto.json` and the generated files), the superproject (the
  RFC 9180 test vectors as a test-data submodule, its `third_party/Jamfile` entry and
  CODING-GUIDELINES.md's third-party table, the pointer).
- **Status:** approved by the owner on 2026-11-23 (`decided`), the open questions answered
  (design.md, owner decisions 10 to 14); `implementing` since 2026-12-04, `reference/plan.md`
  carrying the plan's code: built on crypto's branch `crypto/hpke`, the vectors on the
  superproject's `third_party/hpke-vectors` (design R21).
