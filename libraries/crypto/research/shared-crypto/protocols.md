# Protocol evidence for shared cryptography

Working notes for design review. The ratings below express engineering judgments. The
specifications and the pinned implementations provide different kinds of evidence.
The immediate deliverable is infrastructure. Each protocol keeps its wire format, key
schedule, error policy and state machine.

## Reuse hypotheses

D means direct reuse, P reuse with a policy, S a useful subset, X incompatible semantics
and - no need for this mechanism in the role examined. "Ordered AEAD" assumes a single
direction and an implicit next sequence. "HKDF blocks" means consecutive full digest
blocks from one expansion, with purpose names assigned by the caller.

| Mechanism | Noise | HPKE | TLS 1.3 | QUIC v1 | MLS | Double Ratchet | BOLT 8 | WireGuard | SecretStream |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Exclusive secret storage | D | D | D | D | D | D | D | D | D |
| Ordered AEAD | P | P | P | X | X | X | P | S | X |
| Counter encoding | P | P | P | S | S | - | P | P | S |
| XOR base nonce with padded sequence | - | D | D | D | X | - | - | - | X |
| HKDF blocks | D | S | S | S | S | S | D | S | - |
| Incremental hash snapshots | - | - | S | S | - | - | - | - | - |
| Chained transcript digest | D | - | X | X | S | - | D | D | - |
| Trigger and execute key renewal | S | - | S | S | S | S | S | S | S |

The available low-level building blocks may be useful even in an X cell. For example,
QUIC can apply a pure nonce function to an explicit packet number, but a sequential
receiver would infer the wrong nonce after loss. Secret storage alone cannot prevent
reuse across independently initialized contexts, cloned keys, restored snapshots or
processes. The rows do not establish a common replay window or a universal key schedule.

## Noise and Lightning

[Noise revision 34, sections 4, 5 and 12](https://noiseprotocol.org/noise.html) starts a
keyed CipherState at zero. Use four zero bytes followed by a 64-bit counter, little-endian
for ChaChaPoly and big-endian for AESGCM. Reserve the all-ones counter for the default
REKEY construction. Rekey preserves the transport nonce. Failed authentication does
not advance it. Keep the unkeyed handshake pass-through and the 65,535-byte Noise
message limit in the protocol. MixHash computes H(h || bytes). MixKeyAndHash assigns
three HKDF outputs in order to the chaining key, a temporary hash input and key material.
Split derives two directional outputs. For 64-byte hash outputs, apply the specified
truncation to the cipher key. A hash snapshot of concatenated messages cannot replace this.

[BOLT 8 at 1914628](https://github.com/lightning/bolts/blob/191462825ae341f0a27098765c075f01ca9bc6c2/08-transport.md)
uses Noise XK with secp256k1, ChaChaPoly and SHA-256. Each direction encrypts the two-byte
big-endian length and the payload separately with empty associated data. One application
message consumes two nonces. Rotate independently after 1,000 invocations (500 complete
messages), then restart at zero under the new key. Explicit reset here differs from Noise
Rekey and requires a fresh key. Never expose a free-standing counter reset.

**Agreed fit test.** Keep early Extract in the future Lightning library. For each
direction, while the current plaintext key K and chaining key CK are available, compute
PRK = HKDF-Extract(SHA-256, salt = CK, IKM = K). Import K into the AEAD and erase redundant
raw material after its last required use. At rotation, expand that PRK with empty info
to 64 bytes. The first 32 bytes become CK' and the next 32 become K'. Prepare the next
PRK from CK' and K' before surrendering K'. Do not extract twice or restart Expand twice.
The initial CK can be needed by both directions before erasure. Keep the two PRKs separate.

[LND brontide at ffb27c4](https://github.com/lightningnetwork/lnd/blob/ffb27c471dbdfe9fb4fb251138aca3e9a6246391/brontide/noise.go#L126-L214)
retains the key and salt until rotation. Its deferred increment runs even on a decrypt
error. Treat fatal transport behavior separately from a reusable AEAD's commit rules.
Early Extract changes when material exists and permits a non-exportable AEAD handle
after key import. The PRK discloses the next key and its entire deterministic future
if compromised. Protect it as a traffic secret. This rotation cannot recover from full
state compromise. Prepare replacements privately and publish the new key, PRK and
sequence together. The failure and cancellation contract at that boundary still needs tests.

Compare BOLT 8 outputs 0, 1, 500, 501, 1000 and 1001 byte for byte. Add local checkpoints
499 and 999, a rejected length tag, a rejected payload tag and independent direction changes.
Other implementation evidence includes [Snow](https://github.com/mcginty/snow/blob/043f45f2c68194f9ff03b7bf940e60c3b7df44c1/src/cipherstate.rs#L52-L89),
[Noise-C](https://github.com/rweather/noise-c/blob/cfe25410979a87391bb9ac8d4d4bef64e9f268c6/src/protocol/cipherstate.c#L500-L535)
and [Flynn Noise](https://github.com/flynn/noise/blob/7d0d7a558d1ec55b00900334cf10b83a8f509585/state.go#L60-L129).
Use Noise and Cacophony vectors for supported suites. Derive isolated fixtures only
when the parent vector and the extraction procedure can be identified.

## HPKE, TLS and QUIC

- [RFC 9180 sections 5.1 to 5.3](https://www.rfc-editor.org/rfc/rfc9180#section-5.2)
  separates roles, derives a base nonce, key and exporter secret, and XORs the nonce
  with I2OSP(seq, Nn). Refuse operations that would overflow. An unsuccessful Open
  does not advance the sequence. [WebCPP at 4ba903f](https://github.com/webcpporg/crypto/blob/4ba903fbfdcd51090859796eb1b34aa46ea6d452/include/webcpp/crypto/public_key_encryption/hpke/context.hpp#L600-L780)
  stops at UINT64_MAX even with a 12-byte nonce. Test carry across byte 8 in a wider
  generic representation. Changing the HPKE ceiling needs its own compatibility decision.
  Preserve labeled KDF encoding, export-only mode and all existing RFC 9180 Appendix A tests.
- [RFC 8446 sections 4.4.1, 4.6.3, 5.3, 5.5 and 7](https://www.rfc-editor.org/rfc/rfc8446#section-5.5)
  uses independent 64-bit record sequences XORed big-endian into the IV, reset on key
  changes. AES-GCM guidance is about 2^24.5 full-size records per key for the RFC's
  bound. ChaCha20-Poly1305 reaches sequence exhaustion first under those assumptions.
  Retain the TLS label encoding, transcript serialization, HelloRetryRequest transcript
  rewrite and KeyUpdate ordering in TLS. Use [RFC 8448](https://www.rfc-editor.org/rfc/rfc8448)
  for intermediate transcript and traffic-secret fixtures.
- [RFC 9000 section 12.3](https://www.rfc-editor.org/rfc/rfc9000#section-12.3) and
  [RFC 9001 sections 5 and 6](https://www.rfc-editor.org/rfc/rfc9001#section-6.6)
  use the full reconstructed packet number, up to 62 bits, even with a truncated header.
  Packet numbers continue over key updates. Separate header protection, key phases,
  decryption with old keys and duplicate handling. Section 6.6 gives AES-GCM defaults of
  2^23 encrypted packets per key and 2^52 failed authentications across the connection.
  ChaCha20-Poly1305 has a 2^36 failure limit there. Appendix B gives size-dependent
  qualifications. Use Appendix A vectors and separate reordering and key-update fixtures.

Count application messages, records, AEAD invocations, processed blocks or bytes and
failed authentications separately. The size of the nonce space gives no general safety
budget. A per-key counter alone loses the connection-wide QUIC failure total.

## Unordered transports and ratchets

- [WireGuard](https://www.wireguard.com/protocol/) uses Noise IKpsk2 and an explicit
  little-endian 64-bit transport counter. Handshake derivation, timer and message
  thresholds, replay acceptance after authentication and overlapping sessions stay local.
- [RFC 9420 sections 6.3, 8 and 9](https://www.rfc-editor.org/rfc/rfc9420#section-9)
  distinguishes epochs, sender leaves, handshake and application ratchets, and uint32
  generations. XOR a fresh four-byte reuse guard into the first four nonce bytes.
  Confirmed and interim transcript rules differ. Compare [OpenMLS sender ratchets](https://github.com/openmls/openmls/blob/10d7942e0a03f3e014274f0bba79b047b152941f/openmls/src/tree/sender_ratchet.rs)
  and its secret-tree vectors. Exercise erasure and bounded out-of-order consumption.
- [Double Ratchet revision 4](https://signal.org/docs/specifications/doubleratchet/)
  separates root, sending and receiving chains. A skipped message key has bounded
  storage and a single use. Test bad authentication before committing candidate state.
  Fresh secret input and compromise assumptions matter for recovery. Compare the
  [libsignal key derivations](https://github.com/signalapp/libsignal/blob/ed4fb2a9f2d5b531db2bc16ecf047533aad185f1/rust/protocol/src/ratchet/keys.rs).

## SecretStream and transport framing

The preferred namespace is `webcpp::crypto::stream_encryption::secretstream`. Build on
WebCPP primitives if differential acceptance succeeds. Compare against the direct C
[libsodium implementation pinned by WebCPP](https://github.com/jedisct1/libsodium/blob/77e1ce5d6dee871c49ef211222ba18ef0c486bda/src/libsodium/crypto_secretstream/xchacha20poly1305/secretstream_xchacha20poly1305.c).
The 24-byte header feeds HChaCha20 and the internal nonce. A 32-bit counter starts at
one. A MAC-dependent nonce suffix, an encrypted tag block and rekey on flag or counter
wrap distinguish this construction from repeated XChaCha20-Poly1305 calls. Preserve the
reference padding arithmetic. Overhead is 17 bytes per message. Check the smaller of
SIZE_MAX - 17 and 64 * (2^32 - 2) before adding overhead.

Use the same header for differential cases. Test both push/pull directions with every
tag, explicit and automatic rekey, lengths around 16 and 64, incorrect AAD, corruption,
duplicates and reordering. Whole-record truncation requires the enclosing reader to
require FINAL before accepting EOF. Define post-FINAL wrapper behavior explicitly.
[Holepunch at 107a681](https://github.com/holepunchto/hyperswarm-secret-stream/blob/107a681fd56f8dcc1d05c20cff83a066bb5a8f63/index.js)
also uses a handshake, a role-bound stream identifier and uint24 little-endian framing.
Passing libsodium vectors establishes only the cryptographic layer of that transport.
