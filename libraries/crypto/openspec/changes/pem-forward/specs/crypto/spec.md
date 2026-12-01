## MODIFIED Requirements

### Requirement: Formats: PEM is codecs' armor over a DER format
`crypto::formats::pem(F)` SHALL encode RFC 7468's armor of `F`'s DER through codecs' `formats::armor`: lines of 64 characters, each ended by a line feed, the label of `F`. Decoding SHALL accept what codecs' armor accepts (lines ended by a line feed or by a carriage return and a line feed, the last line ending optional, nothing before the BEGIN line or after the END line), refuse the armor's faults with codecs' errors (`invalid_prefix` for a boundary or a label other than `F`'s, `invalid_length` for a line, `invalid_character` and `invalid_padding` for the base64), and refuse a DER that `F`'s decoder refuses with crypto's error. `crypto::decode` of a PEM format MUST forward to `codecs::decode<T>(format, text)` after the pair's check, as for every format, and both MUST decode in place, with no heap and `noexcept`, through codecs' `over`, whose intermediate holds the DER under `F`'s decode bound, `max_decode_input_size`, and is wiped after a `pkcs8`; a payload longer than that bound MUST be `codecs::error::input_too_long` through both, before the DER is written, the error the same DER gives when decoded directly (codecs' owner decision 29). `crypto::decode` MUST stop the build when the codecs call it forwards to is not `noexcept`, and `crypto::detail::decode_pem` MUST NOT exist. `<webcpp/crypto/pem.hpp>`, the namespace `crypto::pem`, the family `families::pem` and the target `/webcpp/crypto//pem-default` MUST NOT exist.

#### Scenario: OpenSSL's PEM
- **WHEN** the PEM texts OpenSSL writes for an Ed25519, an X25519, a P-256 and a secp256k1 key, public and private, are decoded with `crypto::decode` and encoded again
- **THEN** each decodes, and encoding gives OpenSSL's text byte for byte

#### Scenario: CRLF lines
- **WHEN** a P-256 public key's PEM is decoded with every line feed replaced by a carriage return and a line feed
- **THEN** it decodes to the same key

#### Scenario: A certificate given as a key
- **WHEN** a text whose label is `CERTIFICATE` is decoded with `crypto::formats::pem(crypto::formats::spki)`
- **THEN** it returns `codecs::error::invalid_prefix`

#### Scenario: An RSA key's PEM given as a P-256 key
- **WHEN** the PEM of an RSA public key (294 bytes of DER) under `PUBLIC KEY` is decoded with `crypto::decode<p256::public_key>(crypto::formats::pem(crypto::formats::spki), text)` and with `codecs::decode` of the same format and text, `text` a `std::string_view`, under a counting `operator new`
- **THEN** both return `codecs::error::input_too_long`, nothing is allocated and nothing is written past 138 bytes

#### Scenario: codecs' decode of a PEM allocates nothing
- **WHEN** `codecs::decode<ed25519::keypair>(crypto::formats::pem(crypto::formats::pkcs8), text)` decodes OpenSSL's PEM of an Ed25519 private key from a `std::string_view` under a counting `operator new`
- **THEN** it gives the key pair crypto's verb gives, the counter is zero, and the 48-byte intermediate is wiped

### Requirement: Formats: registered into codecs, four mirrored forms, a fixed result
Each valid pair of a format and a type SHALL be a `codecs::value_codec<Format, T>` specialization in the type's curve's `curves/<curve>/formats.hpp`, stating its `output_kind`, `max_encoded_size` (the longest encoding its encoder writes), its decode bound `max_decode_input_size` (the longest encoded input its decoder accepts; equal to `max_encoded_size` for every pair of this change) when it decodes, and, for the private formats (`pkcs8`, `pem(pkcs8)` and a key pair's `raw`), `secret = true`. The library SHALL offer `crypto::encode(format, value)`, returning codecs' default result (`bytes<N>` for a binary format, `text<N>` for PEM, `secret_bytes<N>` and `secret_text<N>` for a private one, `N` the value codec's bound); `crypto::encode(format, value, token)` with any codecs token; `crypto::encode(format, value, output)` into a caller's `std::span<std::uint8_t>` or `std::span<char>`, returning `result<std::size_t>`; `crypto::decode<T>(format, input)`, returning `result<T>`, `input` a `std::span<std::uint8_t const>` for `raw`, `spki`, `pkcs8` and `der` and a `std::string_view` for `pem(F)`; and the members `value.encode(format)` and `T::decode(format, input)`. `crypto::encode` and `crypto::decode` MUST check the pair against crypto's list and then call codecs' `encode` and `decode<T>` with the same arguments, so that `codecs::encode` and `codecs::decode<T>` with the same format give the same bytes and values. A program using one curve's formats MUST pull no other backend. No encode and no decode of `crypto::` MUST allocate from the heap with codecs' default and fixed results; the private results MUST be move-only and wiped on destruction and on move; the span form MUST refuse an output shorter than the exact encoding with `codecs::error::output_too_small` and write nothing on any error. `crypto::formats::max_encoded_size<Format, T>` SHALL be the value codec's `max_encoded_size`, and `crypto::formats::max_decode_input_size<Format, T>` its `max_decode_input_size`; a crypto value codec that decodes and states no decode bound MUST stop the build. The decode bound is the pair's acceptance contract, which codecs enforces on every path (codecs' owner decision 29): an input longer than `max_decode_input_size` MUST be `codecs::error::input_too_long` through `crypto::decode` and `codecs::decode` alike, directly and through PEM, before the value codec reads it, and every pair's largest valid input, exactly `max_decode_input_size` long, MUST decode.

#### Scenario: The same bytes from every form
- **WHEN** a secp256k1 public key is encoded with `crypto::encode(crypto::formats::spki, key)`, `codecs::encode(crypto::formats::spki, key)`, `key.encode(crypto::formats::spki)` and `crypto::encode(crypto::formats::spki, key, output)`
- **THEN** the four give the same 88 bytes, and `crypto::decode<secp256k1::public_key>(crypto::formats::spki, bytes)` and `secp256k1::public_key::decode(crypto::formats::spki, bytes)` give the key back

#### Scenario: Two bounds, equal today
- **WHEN** the test iterates every valid pair that decodes
- **THEN** each states `max_decode_input_size`, and it equals `max_encoded_size` (Ed25519's and X25519's `pkcs8` 48, P-256's 138, secp256k1's 135)

#### Scenario: No heap
- **WHEN** every valid pair of the format table is encoded and decoded through `crypto::encode` and `crypto::decode` under a counting `operator new`
- **THEN** the count is zero

#### Scenario: A token of codecs'
- **WHEN** a P-256 public key is encoded with `crypto::encode(crypto::formats::pem(crypto::formats::spki), key, codecs::tokens::append_to(text))` into a string that holds a line
- **THEN** the string holds the line followed by the 178 characters of the PEM

#### Scenario: One curve, one backend
- **WHEN** a program that includes only `curves/ed25519/formats.hpp` and links only libsodium encodes and decodes every Ed25519 format
- **THEN** it builds and runs, as the existing tests that build each family without the others do

#### Scenario: The largest valid input of every pair decodes
- **WHEN** the test iterates every valid pair that decodes and decodes, directly and, for `spki` and `pkcs8`, through `pem(F)`, a valid input exactly `max_decode_input_size` long (Ed25519's and X25519's public `raw` 32 and `spki` 44, key pair `raw` 32 and `pkcs8` 48, signature `raw` 64; P-256's public `raw` 65 and `spki` 91, key pair `raw` 32 and `pkcs8` 138, signature `raw` 64 and `der` 72; secp256k1's public `raw` 65 and `spki` 88, x-only `raw` 32, key pair `raw` 32 and `pkcs8` 135, ECDSA `raw` 64 and `der` 72, recoverable `raw` 65, Schnorr `raw` 64)
- **THEN** each decodes, and the same input with one byte appended is `codecs::error::input_too_long`

### Requirement: Formats: the valid pairs, checked with the type's list
`codecs::encodable<T, Format>` and `codecs::decodable<T, Format>` SHALL be true exactly for these pairs, and `crypto::encode` and `crypto::decode` MUST stop the build for every other pair of a crypto type and a crypto format in a `static_assert` whose message says the type has no such format and whose failed requirement names the type's list of formats:

| Type | Formats | Exact sizes |
|---|---|---|
| `ed25519::public_key`, `x25519::public_key` | `raw`, `spki`, `pem(spki)` | 32, 44, 113 |
| `p256::basic_public_key<B>` | `raw` (also `compressed`), `spki` (also `compressed`), `pem(spki)` | 65 (33), 91 (59), 178 (134) |
| `secp256k1::public_key` | `raw` (also `compressed`; `xonly` to encode only), `spki` (also `compressed`), `pem(spki)` | 65 (33, 32), 88 (56), 174 (130) |
| `secp256k1::xonly_public_key` | `raw` (also `xonly`) | 32 |
| `ed25519::basic_keypair<B>`, `x25519::basic_keypair<B>` | `raw` (its `secret()`), `pkcs8`, `pem(pkcs8)` | 32, 48, 119 |
| `p256::basic_keypair<B>` | `raw` (its `secret()`), `pkcs8`, `pem(pkcs8)` | 32, 138, 241 |
| `secp256k1::basic_keypair<B>` | `raw` (its `secret()`), `pkcs8`, `pem(pkcs8)` | 32, 135, 237 |
| `p256::ecdsa_signature`, `secp256k1::ecdsa_signature` | `raw`, `der` | 64, 8 to 72 |
| `secp256k1::recoverable_signature` | `raw` | 65 |
| `secp256k1::schnorr_signature`, `ed25519::signature` | `raw` | 64 |

A key pair's `raw` MUST be its `secret()` on encoding and its `from_secret` on decoding, with no second implementation. The default point form of `raw` and `spki` MUST be the uncompressed point on every EC curve, and `compressed` MUST be offered on every EC curve and every backend. `raw(xonly)` decoded into a `secp256k1::public_key` MUST stop the build with a message naming `xonly_public_key`. On a backend whose keys live in WebCrypto (`detail::asynchronous_backend_v`), the private formats MUST be refused at compile time with a message naming WebCrypto's `exportKey`.

#### Scenario: Ed25519 and DER
- **WHEN** a program calls `crypto::encode(crypto::formats::der, signature)` with an Ed25519 signature
- **THEN** compilation stops with a message saying that Ed25519 and BIP340 signatures have no DER form, and the failed requirement names the signature's list, which holds `raw` alone

#### Scenario: A key pair's raw is its secret
- **WHEN** a P-256 key pair `k` is encoded with `crypto::formats::raw`
- **THEN** the bytes equal `k.secret()->bytes()`, the result is a `secret_bytes<32>`, and `crypto::decode<p256::keypair>(crypto::formats::raw, bytes)` has `k`'s public key

#### Scenario: A compressed P-256 key on BearSSL
- **WHEN** a P-256 public key on BearSSL is encoded with `crypto::formats::raw(crypto::formats::compressed)` and decoded with `crypto::formats::raw`
- **THEN** the 33 bytes are OpenSSL's compressed form of the key, and the decoded key equals the original

#### Scenario: Wycheproof's compressed points on BearSSL
- **WHEN** every case of Wycheproof's `ecdh_secp256r1_ecpoint_test.json` whose public key is a compressed point is decoded with `crypto::decode<p256::basic_public_key<backends::bearssl>>(crypto::formats::raw, bytes)`
- **THEN** the valid cases decode to the point the uncompressed cases of the same file hold, and the invalid ones give `invalid_public_key`, or `codecs::error::input_too_long` for one longer than 65 bytes

#### Scenario: A list in one place
- **WHEN** the test of the format table iterates `detail::all_formats` over every type
- **THEN** `codecs::encodable` is true exactly for the table's pairs, and the guide's table is generated from the same list

### Requirement: Formats: DER of the typed ECDSA signatures
`crypto::encode(crypto::formats::der, signature)`, `signature` a `p256::ecdsa_signature` or a `secp256k1::ecdsa_signature`, SHALL write strict DER of 8 to 72 bytes, its exact size known before any write, refusing r or s 0 or not below n with `invalid_signature`, and `crypto::decode<ecdsa_signature>(crypto::formats::der, bytes)` SHALL accept only the DER that encoding gives again, returning `codecs::error::input_too_long` for more than 72 bytes, before the backend reads them, and `invalid_signature` for any other bytes.

#### Scenario: A non-canonical DER signature
- **WHEN** `crypto::decode<p256::ecdsa_signature>(crypto::formats::der, bytes)` is given a Wycheproof case of `ecdsa_secp256r1_sha256_test.json` whose DER has a leading zero byte it does not need
- **THEN** it returns `invalid_signature`

#### Scenario: A short buffer
- **WHEN** `crypto::encode(crypto::formats::der, signature, output)` is given a buffer one byte shorter than the signature's DER
- **THEN** it returns `codecs::error::output_too_small` and the buffer is untouched

#### Scenario: A DER signature longer than 72 bytes
- **WHEN** `crypto::decode<p256::ecdsa_signature>(crypto::formats::der, bytes)` and `crypto::decode<secp256k1::ecdsa_signature>(crypto::formats::der, bytes)` are given a Wycheproof case whose DER is longer than 72 bytes
- **THEN** each returns `codecs::error::input_too_long`

### Requirement: Key formats: SPKI, PKCS#8 and PEM, strict
Each curve SHALL offer its keys through `crypto::encode` and `crypto::decode` with the formats `raw`, `spki`, `pkcs8`, `pem(spki)` and `pem(pkcs8)` of `crypto::formats` (PEM per RFC 7468 through codecs' armor: labels `PUBLIC KEY` and `PRIVATE KEY` taken from the inner format, lines of 64 characters, LF on encoding): Ed25519 and X25519 per RFC 8410 (on libsodium, RFC 8410's fixed DER prefix and the 32 key bytes, a recorded constant), secp256k1 per RFC 5480 with its OID, P-256 per RFC 5480 and RFC 5915 (SPKI with the uncompressed point by default, 91 bytes, or the compressed point, 59 bytes, and PKCS#8 version 0 whose `ECPrivateKey` is version 1 with the `publicKey` and without `parameters`, 138 bytes, by fixed layouts on every backend of the curve, BearSSL included, `design.md` D36 of the foundation; a PKCS#8 without `publicKey` or with `[0] parameters` refused). The names `encode_spki`, `decode_spki`, `encode_pkcs8`, `decode_pkcs8`, `max_spki_size` and `max_pkcs8_size` of every curve, and the namespace `crypto::pem`, MUST NOT exist. Decoding of the DER formats MUST accept an encoding only when re-encoding what was decoded gives the same bytes, on every backend, and refuse anything else with `invalid_encoding`, but an input longer than the pair's `max_decode_input_size`, which is `codecs::error::input_too_long`, directly and through PEM alike. Tests MUST run round trips, malformed-input refusals, and OpenSSL natively and WebCrypto's `importKey` and `exportKey` (`raw`, `spki`, `pkcs8`) under node as outside oracles; for secp256k1, which WebCrypto lacks, node's `crypto` module (`createPrivateKey`, `createPublicKey`, `export`) is the oracle under node.

#### Scenario: An Ed25519 key from WebCrypto
- **WHEN** node's WebCrypto exports an Ed25519 key pair as `pkcs8` and `spki` and the library decodes both on libsodium with `crypto::decode`
- **THEN** the key pair signs as WebCrypto's does, and encoding it again gives the same bytes

#### Scenario: PKCS#8 version 2 is refused
- **WHEN** `crypto::decode<ed25519::keypair>(crypto::formats::pkcs8, bytes)` is given an Ed25519 PKCS#8 that carries the public key (version 2, 83 bytes, longer than the pair's bound of 48), and `crypto::decode` of its PEM through `pem(pkcs8)`
- **THEN** each returns `codecs::error::input_too_long`, on libsodium and on OpenSSL alike

#### Scenario: A P-256 key from WebCrypto
- **WHEN** node's WebCrypto exports a P-256 key pair imported from `crypto::encode(crypto::formats::pkcs8, key)`'s bytes as `pkcs8` and its public key as `spki`, and the library decodes both on BearSSL
- **THEN** the exports are exactly the 138 and 91 bytes `crypto::encode` writes, and a PKCS#8 of the same key carrying `[0] parameters` (150 bytes) is refused with `codecs::error::input_too_long` (longer than 138) and one without `publicKey` (67 bytes) with `invalid_encoding`

#### Scenario: An X25519 key from WebCrypto
- **WHEN** node's WebCrypto exports an X25519 key pair as `pkcs8` and `spki`, and the library decodes each into `x25519::keypair` or `x25519::public_key`
- **THEN** each agrees with WebCrypto's `deriveBits` against the same peer, and encoding again gives the same bytes

#### Scenario: A libp2p PeerId's key
- **WHEN** a P-256 public key's SPKI DER from OpenSSL is decoded by `crypto::decode<p256::basic_public_key<backends::openssl>>(crypto::formats::spki, bytes)` and re-encoded
- **THEN** the bytes are identical, as a libp2p PeerId of an ECDSA key requires
