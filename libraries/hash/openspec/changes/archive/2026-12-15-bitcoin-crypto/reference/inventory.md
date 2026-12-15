# Boundary of the Bitcoin Core crypto target

The [31.1 source manifest](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/CMakeLists.txt)
matches the WebCpp Bitcoin gitlink at `9be056a8a72b624dae9623b2f7bded92c2a21c91`.
The [32.1 manifest](https://github.com/bitcoin/bitcoin/blob/v32.1/src/crypto/CMakeLists.txt)
was checked separately. Membership in the archive alone does not determine a public namespace.

## Covered by this proposal

| Upstream class | WebCpp interface | Contract |
| --- | --- | --- |
| CSHA1 | `digests::sha1` | 20 bytes, for interoperability with existing formats |
| CSHA256 | `digests::sha2_256` | 32 bytes, selected compression implementation |
| CSHA512 | `digests::sha2_512` | 64 bytes |
| SHA3_256 | `digests::sha3_256` | 32 bytes with SHA-3 domain separation, distinct from Keccak-256 |
| CRIPEMD160 | `digests::ripemd_160` | 20 bytes |
| CHMAC_SHA256, CHMAC_SHA512 | `macs::hmac<digests::sha2_256>`, `macs::hmac<digests::sha2_512>` | Leftmost 10 through 32 or 64 bytes |
| CSipHasher | `macs::siphash_2_4` | 16-byte key, two little-endian words, 8-byte little-endian tag |
| Incremental HMAC classes | `hkdf_extract`, `hkdf_expand`, `hkdf` | WebCpp composition using `hmac_sha2_256` or `hmac_sha2_512` |
| MuHash3072 | [accumulators::muhash3072](source/include/webcpp/hash/accumulators/muhash3072.hpp) | One byte string per insertion. Independent snapshots and partition arithmetic. |

## Companion Crypto reference

The companion Crypto draft exercises the following primitives. The Hash target alone registers
no Crypto capability.

| Component | Possible destination | Conditions before adoption |
| --- | --- | --- |
| AES and ctaes | Existing `ciphers::aes128`, `aes192`, `aes256` | WebCpp already builds ctaes from the same checkout. Keep one owner of the AES symbols. Core's C++ classes cover AES-256. The underlying ctaes code also handles 128 and 192 bits. |
| AES-256-CBC | `unauthenticated_encryption::aes256_cbc_no_padding` | Whole blocks, fresh IV, separate authentication and disjoint output. |
| ChaCha20 and its aligned implementation | `ciphers::chacha20` | The WebCpp facade bounds the IETF counter. No XChaCha support. |
| AEADChaCha20Poly1305 | `ciphers::combined_chacha20_poly1305` | Reserve 16 trailing bytes for the tag. The detached capability remains disabled. |
| Poly1305 | `authenticators::poly1305` | Use the one-time authenticator contract. The Hash MAC family excludes this key-use model. |

For review see [AES](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/aes.h),
[ChaCha20](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/chacha20.h),
[AEAD](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/chacha20poly1305.h)
and [Poly1305](https://github.com/bitcoin/bitcoin/blob/v31.1/src/crypto/poly1305.h).

## Other responsibilities

| Component | Disposition |
| --- | --- |
| SHA256D64 | Private optimization for double SHA-256 of independent 64-byte inputs, particularly Bitcoin Merkle parents. It cannot consume arbitrary messages. |
| CHKDF_HMAC_SHA256_L32 | Fixed 32-byte output and an assertion on info beyond 128 bytes. Excluded from the generic engines. |
| PresaltedSipHasher and specialized SipHash variants | Internal lookup helpers. The 32.1 unpadded 1-3 variant and SipHash-2-4 with a 128-bit tag are different algorithms. |
| KeccakF | Internal permutation. Its presence alone supplies no additional sponge or XOF contract. |
| FSChaCha20 and FSChaCha20Poly1305 | Rekeying and packet sequencing for Bitcoin's [BIP 324 transport](https://bips.dev/324/). The companion packet reference uses already derived keys. |
| Hex helpers | Existing Codecs responsibility. |
| Memory cleansing and locked pools | Compare with Secure before considering integration. The 32.1 archive includes the locked pool on supported systems. |
| secp256k1 | A separate dependency. No change to the existing WebCpp provider. |

A Bitcoin HASH160, a transaction identifier and the four-byte Base58Check checksum are distinct
compositions. They retain their existing owners and byte order rules.
