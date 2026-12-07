## ADDED Requirements

### Requirement: Vocabulary: signing schemes, verification policies and formats in their namespaces
`<webcpp/crypto/signing.hpp>` SHALL declare the signature scheme tags in namespace `webcpp::crypto::signing_schemes` (`eddsa`, `eddsa_prehashed`, `ecdsa_sha256`, `ecdsa_sha256_recoverable`, `ecdsa_keccak256_recoverable`, `schnorr`, constexpr objects of the empty types `eddsa_t`, ..., `schnorr_t`, whose default constructors are explicit) with the marker `signing_schemes::prehashed<N>` and its deduction guides, and the verification policies in namespace `webcpp::crypto::verification_policies` (`low_s_only`, `any_s`, `canonical`, of the empty types `low_s_only_t`, `any_s_t`, `canonical_t`, explicit default constructors). `<webcpp/crypto/formats.hpp>` SHALL declare the format tags and point forms in namespace `webcpp::crypto::formats`. The verbs `crypto::sign`, `crypto::verify`, `crypto::encode` and `crypto::decode`, their asynchronous forms and the concepts `can_sign` and `can_verify` MUST stay in `webcpp::crypto`. The scheme tags and `prehashed` MUST NOT exist in `webcpp::crypto` itself, with no alias; `<webcpp/crypto/config.hpp>` MUST declare the three namespaces, so that a name used without its header is a missing member of the namespace.

#### Scenario: A scheme by its namespace
- **WHEN** a program signs with `key.sign(crypto::signing_schemes::ecdsa_sha256, crypto::signing_schemes::prehashed{digest})`
- **THEN** it compiles and gives the signature `sign` of the same digest gave before the move, and `key.sign(crypto::ecdsa_sha256, message)` does not compile

#### Scenario: A format named without its header
- **WHEN** a program that includes only `<webcpp/crypto/curves/p256.hpp>` names `crypto::formats::spki`
- **THEN** compilation stops at a missing member of namespace `webcpp::crypto::formats`

### Requirement: Verification: a mandatory policy, declared per scheme
Every verification SHALL take a verification policy as its second argument, after the scheme: `crypto::verify(scheme, policy, signature, input, key)`, the member `key.verify(scheme, policy, signature, input)`, `crypto::async_verify` and the asynchronous member with the same order, `curves::secp256k1::recover(scheme, policy, signature, input)`, and Ed25519ph's streaming `curves::ed25519::prehashed_signer::verify(policy, signature, key)`, the policy first. Each scheme MUST accept exactly these policies: `ecdsa_sha256` on a `secp256k1::public_key`, `ecdsa_sha256_recoverable` and `ecdsa_keccak256_recoverable`, `low_s_only`; `ecdsa_sha256` on a `p256::basic_public_key<B>`, `low_s_only` or `any_s`; `eddsa`, `eddsa_prehashed` and `schnorr`, `canonical`. A call with a policy the scheme does not accept, or with none, MUST stop the build in a `static_assert` whose message names the accepted policies. Under `low_s_only`, a signature whose S is above (n - 1) / 2 MUST be refused with `invalid_signature`, on P-256 before any backend call and on secp256k1's `recover` before recovery; under `any_s` a valid signature MUST be accepted whatever its S; `canonical` MUST be Ed25519's strict rules (S below L, canonical encodings of R and A, neither of small order) and BIP340's verification. `curves::ed25519::strict_t` and `strict` MUST NOT exist. Every verification MUST hold `secure::timing_guard` first and allocate nothing.

#### Scenario: A WebCrypto peer's high-S signature
- **WHEN** RFC 6979 section A.2.5's signature of "sample" with its high S is verified on P-256 under `any_s` and under `low_s_only`
- **THEN** `any_s` accepts it and `low_s_only` returns `invalid_signature`, and its `low_s()` verifies under both

#### Scenario: A policy secp256k1 does not take
- **WHEN** a program calls `crypto::verify(crypto::signing_schemes::ecdsa_sha256, crypto::verification_policies::any_s, signature, message, secp256k1_key)`
- **THEN** compilation stops with a message saying that `ecdsa_sha256` on a secp256k1 key takes `crypto::verification_policies::low_s_only`

#### Scenario: A verification without a policy
- **WHEN** a program calls `crypto::verify(crypto::signing_schemes::eddsa, signature, message, key)`
- **THEN** compilation stops with a message saying that verify takes a verification policy after the scheme and that `eddsa` takes `crypto::verification_policies::canonical`

#### Scenario: Wycheproof's high-S cases on secp256k1
- **WHEN** every valid case of Wycheproof's `ecdsa_secp256k1_sha256_p1363_test.json` whose S is high is verified under `low_s_only`, and every case of `ecdsa_secp256k1_sha256_bitcoin_test.json`
- **THEN** the high-S cases give `invalid_signature`, and the Bitcoin file's verdicts are its own

### Requirement: Signatures: low S as members of the ECDSA signatures
`p256::ecdsa_signature`, `secp256k1::ecdsa_signature` and `secp256k1::recoverable_signature` SHALL have `is_low_s()`, returning `bool`, true exactly when 0 < r < n and 0 < s <= (n - 1) / 2, and `low_s()`, returning `boost::system::result` of the same type: the signature unchanged when S is low, r || n - s when it is high, `invalid_signature` when r or s is 0 or not below n. On a recoverable signature `low_s()` MUST flip bit 0 of the recovery id when it replaces s, so that `recover` gives the signer's key from both. Ed25519's and BIP340's signatures MUST have neither member. The free `normalize_low_s` and `is_low_s` of both curves MUST NOT exist. P-256's members MUST call no backend; secp256k1's MUST hold `secure::timing_guard` and use libsecp256k1's static context after its self-test.

#### Scenario: The same members on both curves
- **WHEN** a high-S signature of each curve has `low_s()` called
- **THEN** the result is r || n - s for that curve's n, `is_low_s()` is false before and true after, and it verifies under `low_s_only`

#### Scenario: A recoverable signature normalized
- **WHEN** a recoverable signature made by `sign(signing_schemes::ecdsa_sha256_recoverable, message)` has its s replaced by n - s and its recovery id's bit 0 flipped, and `low_s()` is called on that
- **THEN** the result equals the original signature, and `recover` under `low_s_only` gives the signer's public key from it and `invalid_signature` from the high form

### Requirement: secp256k1: a typed x-only public key
`curves::secp256k1::xonly_public_key` SHALL be the BIP340 x-only public key: `from_bytes(bytes)`, returning `result<xonly_public_key>`, the point of even y whose x is the 32 bytes, `invalid_public_key` for another size or for bytes that are no point's x; `bytes()`, the 32 bytes; `<=>` and `==`, ordering as the bytes do (`secp256k1_xonly_pubkey_cmp`); `verify(signing_schemes::schnorr, verification_policies::canonical, signature, message)`; `tweak_add(tweak)`, returning `result<tweaked_xonly_key>`, the key P + t*G as an `xonly_public_key` and the parity of its y, `invalid_secret_key` for a tweak not below n or one that gives no key; and `verify_tweak(tweak, tweaked)`, returning `result<void>`, `invalid_public_key` unless `tweaked` is this key tweaked by `tweak` (`secp256k1_xonly_pubkey_tweak_add_check`). It MUST have no public default constructor. `secp256k1::basic_keypair` SHALL give `xonly_public_key()` and `xonly_parity()` (`invalid_state` on a moved-from key pair); `public_key::xonly()` and MuSig2's `aggregate_key::xonly_public_key()` SHALL return the typed key; `crypto::verify` of `schnorr` SHALL take a `secp256k1::public_key` or an `xonly_public_key`, and no overload over a 32-byte span MUST exist; the free `tweak_xonly` MUST NOT exist. Every function that calls libsecp256k1 MUST hold `secure::timing_guard`, read the canary, allocate nothing and be called by `test/timing_coverage_secp256k1_test.cpp`.

#### Scenario: BIP340's vectors through the typed key
- **WHEN** every row of BIP340's `test-vectors.csv` is run, its public key made by `xonly_public_key::from_bytes` and its signature verified with the key's `verify`
- **THEN** each row's verdict is the file's, and the row whose public key is not on the curve fails at `from_bytes` with `invalid_public_key`

#### Scenario: BIP341's wallet vectors through tweak_add and verify_tweak
- **WHEN** every `scriptPubKey` case of BIP341's `wallet-test-vectors.json` is run, the test computing each TapTweak with libsecp256k1's tagged hash
- **THEN** `internal_key.tweak_add(tweak)` gives each `tweakedPubkey`, and `internal_key.verify_tweak(tweak, tweaked)` succeeds for it and fails when the parity is flipped

#### Scenario: A key pair's x-only key
- **WHEN** a key pair whose public key has an odd y gives `xonly_public_key()` and `xonly_parity()`
- **THEN** the key's bytes are `public_key()->xonly().bytes()` and the parity is 1

### Requirement: Formats: tags as values and one list
`<webcpp/crypto/formats.hpp>` SHALL declare, in namespace `webcpp::crypto::formats`, the format tags `raw`, `spki`, `pkcs8` and `der`, constexpr objects of empty types whose default constructors are explicit, each a `codecs::format` with a `static constexpr` `name`; the point form modifiers `compressed`, `uncompressed` and `xonly`, taken by `raw(form)` and `spki(form)`; `pem(inner)` for an `inner` that is `spki` (with any form) or `pkcs8`, returning `codecs::over` of codecs' `formats::armor` and `inner`, the armor's label `PUBLIC KEY` for `spki` and `PRIVATE KEY` for `pkcs8`, taken from the inner format and never from the caller; and one list of formats, `detail::all_formats`, from which `detail::is_format_v`, crypto's check of every pair, the tests and the guide's table of valid pairs derive, and to which a later format (JWK) is added as one tag, one line of the list and its value codecs, with no change to any existing signature. `pem` of any other format MUST stop the build, no function of crypto MUST take a PEM label from its caller, and `formats.hpp` MUST include no curve and no backend.

#### Scenario: The label follows the inner format
- **WHEN** a P-256 public key is encoded with `crypto::formats::pem(crypto::formats::spki)` and a P-256 key pair with `crypto::formats::pem(crypto::formats::pkcs8)`
- **THEN** the texts begin with `-----BEGIN PUBLIC KEY-----` and `-----BEGIN PRIVATE KEY-----`, and each is byte for byte what OpenSSL's `PEM_write_bio_PUBKEY` and `PEM_write_bio_PrivateKey` write for the same key

#### Scenario: PEM of a format that is not DER
- **WHEN** a program writes `crypto::formats::pem(crypto::formats::der)` or `crypto::formats::pem(crypto::formats::raw)`
- **THEN** compilation stops with a message saying that PEM carries `pem(formats::spki)` or `pem(formats::pkcs8)`

#### Scenario: The room for JWK
- **WHEN** the test adds a stand-in text format to a copy of the list, with a value codec of text for one type
- **THEN** `crypto::encode`, `crypto::decode`, codecs' results and crypto's check take it with no change to any of them

### Requirement: Formats: registered into codecs, four mirrored forms, a fixed result
Each valid pair of a format and a type SHALL be a `codecs::value_codec<Format, T>` specialization in the type's curve's `curves/<curve>/formats.hpp`, stating its `output_kind`, `max_encoded_size` (the longest encoding its encoder writes), its decode bound `max_decode_input_size` (the longest encoded input its decoder accepts; equal to `max_encoded_size` for every pair of this change) when it decodes, and, for the private formats (`pkcs8`, `pem(pkcs8)` and a key pair's `raw`), `secret = true`. The library SHALL offer `crypto::encode(format, value)`, returning codecs' default result (`bytes<N>` for a binary format, `text<N>` for PEM, `secret_bytes<N>` and `secret_text<N>` for a private one, `N` the value codec's bound); `crypto::encode(format, value, token)` with any codecs token; `crypto::encode(format, value, output)` into a caller's `std::span<std::uint8_t>` or `std::span<char>`, returning `result<std::size_t>`; `crypto::decode<T>(format, input)`, returning `result<T>`, `input` a `std::span<std::uint8_t const>` for `raw`, `spki`, `pkcs8` and `der` and, for `pem(F)`, a `std::string_view` or any text codecs takes (a contiguous sized range of `char`); and the members `value.encode(format)` and `T::decode(format, input)`. `crypto::encode` and `crypto::decode` MUST check the pair against crypto's list and then call codecs' `encode` and `decode<T>` with the same arguments, so that `codecs::encode` and `codecs::decode<T>` with the same format give the same bytes and values; for a PEM of a crypto pair they MUST use the inner format's label whatever armor a hand-built `formats::pem_t` holds, and `crypto::decode` MUST decode it in place. The verbs and the members SHALL be `noexcept` exactly when codecs' verb is for the same arguments: every pair of crypto's into its default result or a span is `noexcept`, but a secp256k1 key pair's decodes, which may throw where exceptions exist. A value codec MUST report a fault of its value (a moved-from key pair's `invalid_state`, an out-of-range signature's `invalid_signature`) before `output_too_small`; the span form of the verbs, which codecs checks for size first, reports `output_too_small` first. A program using one curve's formats MUST pull no other backend. No encode and no decode of `crypto::` MUST allocate from the heap with codecs' default and fixed results, but a secp256k1 key pair's decode, whose signing context is one allocation from `std::pmr::get_default_resource()`, as `from_secret` makes it; `secp256k1::basic_keypair::decode(format, input, std::pmr::memory_resource*)` (`raw`, `pkcs8`, `pem(pkcs8)`) SHALL take it from the program's resource instead, with the value codec's one implementation; the private results MUST be move-only and wiped on destruction and on move; the span form MUST refuse an output shorter than the exact encoding with `codecs::error::output_too_small` and write nothing on any error. `crypto::formats::max_encoded_size<Format, T>` SHALL be the value codec's `max_encoded_size`, and `crypto::formats::max_decode_input_size<Format, T>` its `max_decode_input_size`; a crypto value codec that decodes and states no decode bound MUST stop the build.

#### Scenario: The same bytes from every form
- **WHEN** a secp256k1 public key is encoded with `crypto::encode(crypto::formats::spki, key)`, `codecs::encode(crypto::formats::spki, key)`, `key.encode(crypto::formats::spki)` and `crypto::encode(crypto::formats::spki, key, output)`
- **THEN** the four give the same 88 bytes, and `crypto::decode<secp256k1::public_key>(crypto::formats::spki, bytes)` and `secp256k1::public_key::decode(crypto::formats::spki, bytes)` give the key back

#### Scenario: Two bounds, equal today
- **WHEN** the test iterates every valid pair that decodes
- **THEN** each states `max_decode_input_size`, and it equals `max_encoded_size` (Ed25519's and X25519's `pkcs8` 48, P-256's 138, secp256k1's 135)

#### Scenario: No heap
- **WHEN** every valid pair of the format table is encoded and decoded through `crypto::encode` and `crypto::decode` under a counting `operator new`, a secp256k1 key pair's signing context taken from a resource lent as the default
- **THEN** the count is zero

#### Scenario: A token of codecs'
- **WHEN** a P-256 public key is encoded with `crypto::encode(crypto::formats::pem(crypto::formats::spki), key, codecs::tokens::append_to(text))` into a string that holds a line
- **THEN** the string holds the line followed by the 178 characters of the PEM

#### Scenario: One curve, one backend
- **WHEN** a program that includes only `curves/ed25519/formats.hpp` and links only libsodium encodes and decodes every Ed25519 format
- **THEN** it builds and runs, as the existing tests that build each family without the others do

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
- **THEN** tcId 2, the compressed form of tcId 1's point, decodes to that point and agrees on its shared x, the seven invalid ones give `invalid_public_key`, and OpenSSL's `EC_POINT_oct2point` decodes and refuses the same points

#### Scenario: A list in one place
- **WHEN** the test of the format table iterates `detail::all_formats` over every type
- **THEN** `codecs::encodable` is true exactly for the table's pairs, and the guide's table is generated from the same list

### Requirement: Formats: DER of the typed ECDSA signatures
`crypto::encode(crypto::formats::der, signature)`, `signature` a `p256::ecdsa_signature` or a `secp256k1::ecdsa_signature`, SHALL write strict DER of 8 to 72 bytes, its exact size known before any write, refusing r or s 0 or not below n with `invalid_signature`, and `crypto::decode<ecdsa_signature>(crypto::formats::der, bytes)` SHALL accept only the DER that encoding gives again, returning `invalid_signature` for any other bytes.

#### Scenario: A non-canonical DER signature
- **WHEN** `crypto::decode<p256::ecdsa_signature>(crypto::formats::der, bytes)` is given a Wycheproof case of `ecdsa_secp256r1_sha256_test.json` whose DER has a leading zero byte it does not need
- **THEN** it returns `invalid_signature`

#### Scenario: A short buffer
- **WHEN** `crypto::encode(crypto::formats::der, signature, output)` is given a buffer one byte shorter than the signature's DER
- **THEN** it returns `codecs::error::output_too_small` and the buffer is untouched

### Requirement: Formats: PEM is codecs' armor over a DER format
`crypto::formats::pem(F)` SHALL encode RFC 7468's armor of `F`'s DER through codecs' `formats::armor`: lines of 64 characters, each ended by a line feed, the label of `F`. Decoding SHALL accept what codecs' armor accepts (lines ended by a line feed or by a carriage return and a line feed, the last line ending optional, nothing before the BEGIN line or after the END line), refuse the armor's faults with codecs' errors (`invalid_prefix` for a boundary or a label other than `F`'s, `invalid_length` for a line, `invalid_character` and `invalid_padding` for the base64), and refuse a DER that `F`'s decoder refuses with crypto's error. `crypto::decode` of a PEM format MUST decode in place, from a `std::string_view` or a contiguous sized range of `char`, with no heap, the DER held in a buffer of `F`'s decode bound, `max_decode_input_size`, and wiped after a `pkcs8`; a payload longer than that bound MUST be `invalid_encoding`. `<webcpp/crypto/pem.hpp>`, the namespace `crypto::pem`, the family `families::pem` and the target `/webcpp/crypto//pem-default` MUST NOT exist.

#### Scenario: OpenSSL's PEM
- **WHEN** the PEM texts OpenSSL writes for an Ed25519, an X25519, a P-256 and a secp256k1 key, public and private, are decoded with `crypto::decode` and encoded again
- **THEN** each decodes, and encoding gives OpenSSL's text byte for byte

#### Scenario: CRLF lines
- **WHEN** a P-256 public key's PEM is decoded with every line feed replaced by a carriage return and a line feed
- **THEN** it decodes to the same key

#### Scenario: A certificate given as a key
- **WHEN** a text whose label is `CERTIFICATE` is decoded with `crypto::formats::pem(crypto::formats::spki)`
- **THEN** it returns `codecs::error::invalid_prefix`

### Requirement: Formats: every decoder is fuzzed
Every decoder of this change SHALL have a fuzz target from the commit that adds it, one per format and type family (`raw`, `spki`, `pkcs8`, `der`, `pem(spki)`, `pem(pkcs8)`), each asserting that nothing crashes, nothing is allocated from the heap (a secp256k1 key pair's signing context taken from a resource the target lends as the default), what is accepted encodes back to the same input (for PEM, to the input with its line endings made line feeds), and the buffers that held a secret are wiped, seeded with Wycheproof's, the RFCs' and WebCrypto's vectors, run by libFuzzer on the fuzz lane and replayed over its corpus on every lane.

#### Scenario: A fuzzed PKCS#8
- **WHEN** the `pkcs8` and `pem(pkcs8)` targets run their corpus on every lane and libFuzzer on the fuzz lane
- **THEN** they find no crash, no allocation, and no accepted input whose re-encoding differs from it

## MODIFIED Requirements

### Requirement: Signatures: one name per operation, the scheme always named
`<webcpp/crypto/signing.hpp>` SHALL declare, in namespace `webcpp::crypto::signing_schemes`, the scheme tags `eddsa` (Ed25519, RFC 8032's pure form), `eddsa_prehashed`, `ecdsa_sha256` (ECDSA with SHA-256 on P-256 and secp256k1), `ecdsa_sha256_recoverable`, `ecdsa_keccak256_recoverable` (secp256k1, the signature with its recovery id) and `schnorr` (BIP340, secp256k1), constexpr objects of empty types whose default constructors are explicit; the marker `signing_schemes::prehashed<N>`, holding `std::span<std::uint8_t const, N> digest` and made by explicit constructors only, deduced from a `std::array<std::uint8_t, N>`, a fixed-size span or a `boost::hash2::digest<N>`, and refused for `std::dynamic_extent`; and, in namespace `webcpp::crypto`, the concepts `can_sign<Keypair, Scheme, Input>` and `can_verify<Scheme, Policy, Signature, Input, PublicKey>`. Every key pair SHALL sign with `key.sign(scheme, input)`, returning `boost::system::result<T>`, `T` the signature type of the key's curve and scheme, and every signature SHALL be verified with the free `crypto::verify(scheme, policy, signature, input, public_key)`, returning `boost::system::result<void>`, the policy one the scheme accepts, the input being a message (anything that converts to `std::span<std::uint8_t const>`) or a `prehashed` digest. Every `verify`, member and free, synchronous and asynchronous, and `curves::secp256k1::recover` SHALL take the signature as its typed value, made from bytes by the type's `from_bytes`, which returns `invalid_signature` for another size. No function MUST choose between a message and a digest by a span's extent or size, and no form without a scheme or without a policy MUST exist.

#### Scenario: A 32-byte message is a message
- **WHEN** a P-256 key pair signs `std::array<std::uint8_t, 32>` with `sign(signing_schemes::ecdsa_sha256, message)`
- **THEN** the signature is that of the message's SHA-256, equal to `sign(signing_schemes::ecdsa_sha256, signing_schemes::prehashed{sha256_of_message})`, and `crypto::verify(signing_schemes::ecdsa_sha256, verification_policies::low_s_only, signature, message, public_key)` accepts it

#### Scenario: The backend named the same way on every curve
- **WHEN** a program calls `crypto::verify<B>(scheme, policy, signature, input, key)` with `B` the key's backend on P-256, `backends::sodium` on Ed25519 and `backends::secp256k1` on secp256k1
- **THEN** each compiles and verifies, and on P-256 a `B` other than the key's backend does not compile

#### Scenario: A signature received as bytes
- **WHEN** a signature arrives as a `std::vector<std::uint8_t>`, is made into its curve's signature type and given to `key.verify`, `crypto::verify`, `key.async_verify` and `crypto::async_verify`, each with the scheme's policy, and the same with 63 or 65 bytes
- **THEN** every form compiles, the asynchronous ones on Ed25519 and P-256; the 64 bytes verify and the others give `invalid_signature` from `from_bytes`, on every curve

#### Scenario: A call without a scheme
- **WHEN** a program calls `key.sign(message)` on any key pair
- **THEN** it does not compile

### Requirement: Ed25519: a named verification policy and the twelve edge cases
Ed25519's verification SHALL take the policy `verification_policies::canonical`, the only one `eddsa` and `eddsa_prehashed` accept: `S` below the group order, `A` and `R` canonical encodings, neither of small order, as libsodium's `crypto_sign_verify_detached` decides. Every Ed25519 backend MUST give libsodium's verdicts under `canonical`. The twelve cases of "Taming the many EdDSAs" (Chalkias, Garillot, Nikolaenko, 2020; `novifinancial/ed25519-speccheck` at `65519336fda78a3d016e947df6d82848aca0c9da`) MUST run against every Ed25519 backend, raw and under `canonical`, and against WebCrypto in node as an outside view; the verdicts MUST be committed in `meta/ed25519_cases.json`, asserted by the test, and published as a generated table, with the documentation explaining the interop risk with peers using ed25519-dalek's default verification. A ZIP-215 policy MUST NOT be declared until a mature C or C++ implementation of ZIP-215 passes every ZIP-215 vector with the same verdicts as `ed25519-zebra` (open question O1 of the foundation).

#### Scenario: A non-canonical R
- **WHEN** the speccheck case with a non-canonical `R` is verified with `crypto::verify<backends::sodium>(signing_schemes::eddsa, verification_policies::canonical, ...)`
- **THEN** it returns `invalid_signature`, as `meta/ed25519_cases.json` records

#### Scenario: A verdict changes with a pin move
- **WHEN** a backend's pin moves and its raw verdict on one of the twelve cases changes
- **THEN** the test fails until `meta/ed25519_cases.json` and its table are regenerated in that change

### Requirement: Key formats: SPKI, PKCS#8 and PEM, strict
Each curve SHALL offer its keys through `crypto::encode` and `crypto::decode` with the formats `raw`, `spki`, `pkcs8`, `pem(spki)` and `pem(pkcs8)` of `crypto::formats` (PEM per RFC 7468 through codecs' armor: labels `PUBLIC KEY` and `PRIVATE KEY` taken from the inner format, lines of 64 characters, LF on encoding): Ed25519 and X25519 per RFC 8410 (on libsodium, RFC 8410's fixed DER prefix and the 32 key bytes, a recorded constant), secp256k1 per RFC 5480 with its OID, P-256 per RFC 5480 and RFC 5915 (SPKI with the uncompressed point by default, 91 bytes, or the compressed point, 59 bytes, and PKCS#8 version 0 whose `ECPrivateKey` is version 1 with the `publicKey` and without `parameters`, 138 bytes, by fixed layouts on BearSSL, the curve's backend, `design.md` D36 of the foundation; a PKCS#8 without `publicKey` or with `[0] parameters` refused). The names `encode_spki`, `decode_spki`, `encode_pkcs8`, `decode_pkcs8`, `max_spki_size` and `max_pkcs8_size` of every curve, and the namespace `crypto::pem`, MUST NOT exist. Decoding of the DER formats MUST accept an encoding only when re-encoding what was decoded gives the same bytes, on every backend, and refuse anything else with `invalid_encoding`. Tests MUST run round trips, malformed-input refusals, and OpenSSL natively and WebCrypto's `importKey` and `exportKey` (`raw`, `spki`, `pkcs8`) under node as outside oracles; for secp256k1, which WebCrypto lacks, node's `crypto` module (`createPrivateKey`, `createPublicKey`, `export`) is the oracle under node.

#### Scenario: An Ed25519 key from WebCrypto
- **WHEN** node's WebCrypto exports an Ed25519 key pair as `pkcs8` and `spki` and the library decodes both on libsodium with `crypto::decode`
- **THEN** the key pair signs as WebCrypto's does, and encoding it again gives the same bytes

#### Scenario: PKCS#8 version 2 is refused
- **WHEN** `crypto::decode<ed25519::keypair>(crypto::formats::pkcs8, bytes)` is given an Ed25519 PKCS#8 that carries the public key (version 2)
- **THEN** it returns `invalid_encoding` on libsodium, Ed25519's backend

#### Scenario: A P-256 key from WebCrypto
- **WHEN** node's WebCrypto exports a P-256 key pair imported from `crypto::encode(crypto::formats::pkcs8, key)`'s bytes as `pkcs8` and its public key as `spki`, and the library decodes both on BearSSL
- **THEN** the exports are exactly the 138 and 91 bytes `crypto::encode` writes, and a PKCS#8 of the same key carrying `[0] parameters` (150 bytes) or without `publicKey` (67 bytes) is refused with `invalid_encoding`

#### Scenario: An X25519 key from WebCrypto
- **WHEN** node's WebCrypto exports an X25519 key pair as `pkcs8` and `spki`, and the library decodes each into `x25519::keypair` or `x25519::public_key`
- **THEN** each agrees with WebCrypto's `deriveBits` against the same peer, and encoding again gives the same bytes

#### Scenario: A libp2p PeerId's key
- **WHEN** a P-256 public key's SPKI DER from OpenSSL is decoded by `crypto::decode<p256::basic_public_key<backends::bearssl>>(crypto::formats::spki, bytes)` and re-encoded
- **THEN** the bytes are identical, as a libp2p PeerId of an ECDSA key requires

### Requirement: P-curves: DER signatures and public key forms
P-256 SHALL offer its typed ECDSA signature, `p256::ecdsa_signature`, encoded and decoded with `crypto::formats::der` (encoding into codecs' fixed result of at most 72 bytes, or the caller's span; decoding returning the typed `r || s`; a refusal writing nothing), decoding strict DER only (BearSSL's `br_ecdsa_asn1_to_raw`, then re-encoded by `br_ecdsa_raw_to_asn1` and required to give the same bytes); and the public key type `curves::p256::basic_public_key`, made by `from_bytes` from the uncompressed point (`0x04 || x || y`, 65 bytes) or the compressed point (33 bytes), or by `from_coordinates` from raw 32-byte `x` and `y`, refusing a point off the curve or the identity with `invalid_public_key`, and serialised by `uncompressed()`, `compressed()`, `crypto::formats::raw` and `crypto::formats::raw(crypto::formats::compressed)`, on BearSSL, the curve's backend, OpenSSL being the tests' oracle; a compressed point SHALL be decompressed on BearSSL's internal i31 integers, whose prototypes, declared by crypto, a C test MUST check against BearSSL's `inner.h`. The names `to_der`, `from_der` and `max_der_size` MUST NOT exist. The documentation MUST say these serve WebAuthn's ES256 verification and that COSE parsing and WebAuthn's protocol stay outside crypto. Tests MUST run Wycheproof's `ecdsa_secp256r1_sha256_test.json` (DER) and `ecdsa_secp256r1_sha256_p1363_test.json` (raw), and NIST's ECDSA signature and public-key validation vectors for P-256 (ACVP's JSON, from the `acvp` submodule, or CAVP's archives once gate O3 pins them).

#### Scenario: A non-canonical DER signature
- **WHEN** `crypto::decode<p256::ecdsa_signature>(crypto::formats::der, bytes)` is given a Wycheproof case whose DER has a leading zero byte it does not need
- **THEN** it returns `invalid_signature`

#### Scenario: A COSE key's coordinates
- **WHEN** `public_key` is made by `from_coordinates` from the raw `x` and `y` of a passkey's COSE key and verifies an assertion's signature under `any_s` after `crypto::decode<p256::ecdsa_signature>(crypto::formats::der, ...)`
- **THEN** the verification succeeds, and the same `x` with `y` changed by one is refused as `invalid_public_key`

### Requirement: Signatures: the format helpers have one set of names
`p256::ecdsa_signature`, `secp256k1::ecdsa_signature` and `secp256k1::recoverable_signature` SHALL each offer the members `low_s()` (r || n - s when s is above (n - 1) / 2, the signature unchanged otherwise, the recovery id's bit 0 flipped on a recoverable signature whose s it replaces; `invalid_signature` when r or s is 0 or not below n) and `is_low_s()` (`bool`: true exactly when 0 < r < n and 0 < s <= (n - 1) / 2); DER is the format `crypto::formats::der`. The names `normalize_ecdsa`, `check_low_s`, `normalize_low_s`, the free `is_low_s`, `to_der` and `from_der` MUST NOT exist. The 64-byte r || s (IEEE P1363, WebCrypto's form) is the signature's `raw` form on both curves.

#### Scenario: The same helper on both curves
- **WHEN** a high-S signature of each curve has its `low_s()` called
- **THEN** the result is r || n - s for that curve's n, `is_low_s()` is false before and true after, and `crypto::encode(crypto::formats::der, ...)` then `crypto::decode` gives the result back

### Requirement: secp256k1: its encodings and the x-only tweak
The interface of `curves::secp256k1` SHALL offer its keys and signatures through `crypto::encode` and `crypto::decode` (the public key's `raw` uncompressed by default, `raw(formats::compressed)` and, to encode, `raw(formats::xonly)`; `spki` uncompressed by default and `spki(formats::compressed)`, decoding either form; the x-only key's `raw`; the ECDSA signature's `der`, strict DER, BIP66, at most 72 bytes), the signature members `low_s()` and `is_low_s()` (the low-S form `crypto::verify` requires under `low_s_only`), `xonly_public_key::tweak_add` (an x-only key tweaked by any 32-byte tweak: the tweaked x-only key and its parity, `secp256k1_xonly_pubkey_tweak_add`), `xonly_public_key::verify_tweak` (`secp256k1_xonly_pubkey_tweak_add_check`) and `basic_keypair::tweak_xonly` (the key pair tweaked in place by any 32-byte tweak, `secp256k1_keypair_xonly_tweak_add`), each a wrapper over libsecp256k1's own function or arithmetic on public bytes, reading the canary and allocating nothing; a key pair whose tweak gives no valid key is wiped. The caller computes a tweak; crypto MUST NOT compute a protocol's tweak, decode lax DER, serialize transactions, compute sighashes or derive keys.

#### Scenario: BIP341's wallet vectors through the generic tweak
- **WHEN** every `scriptPubKey` and `keyPathSpending` case of BIP341's `wallet-test-vectors.json` is run, the test computing each TapTweak with libsecp256k1's tagged hash and passing it
- **THEN** `xonly_public_key::tweak_add` gives each `tweakedPubkey` (7 cases), and a key pair tweaked by `keypair::tweak_xonly` signs each sighash, passed as the message to `sign(signing_schemes::schnorr, ...)`, into the vector's witness (7 inputs)

#### Scenario: A tweak not below the group order
- **WHEN** an x-only key or a key pair is tweaked by 32 bytes of 0xff
- **THEN** both give `invalid_secret_key`, and the key pair is wiped and empty, as moved from

#### Scenario: A high-S signature
- **WHEN** a valid signature's s is replaced by n - s
- **THEN** `crypto::verify(signing_schemes::ecdsa_sha256, verification_policies::low_s_only, ...)` refuses it, `is_low_s()` is false, and `low_s()` returns the original, which verifies

#### Scenario: A Nostr key in 32 bytes
- **WHEN** a BIP340 x-only public key is decoded with `crypto::decode<secp256k1::xonly_public_key>(crypto::formats::raw(crypto::formats::xonly), bytes)`
- **THEN** the key is the one of even y, and `crypto::encode(crypto::formats::raw, key)` gives the 32 bytes back

### Requirement: P-256: a key pair from a raw scalar, raw ECDH and low S
Increment 3 SHALL add, on BearSSL on all four targets and first of the P-curves (the foundation's `design.md` D36), `curves::p256::basic_keypair<Backend>::from_secret` from a raw 32-byte big-endian secret scalar d, refusing another size with `invalid_key_size` and d = 0 or d >= n with `invalid_secret_key` by a constant-time comparison before any backend call, and computing the public key; `generate()`, drawing from `random_device` until the scalar is valid; `secret()`, the scalar as `secret<32>`; `sign(signing_schemes::ecdsa_sha256, input)` over the message's SHA-256 or a 32-byte `prehashed` digest, with RFC 6979's nonce, returning a `p256::ecdsa_signature`, `r || s` (IEEE P1363, 64 bytes) with low S: RFC 6979's signature, its s replaced by n - s when above (n - 1) / 2; `agree` with a validated peer key, returning the shared point's x coordinate as `secret<32>` (WebCrypto's `deriveBits` of 256 bits); `crypto::verify(signing_schemes::ecdsa_sha256, policy, signature, input, public_key)`, the policy `low_s_only` or `any_s`, accepting under `any_s` a valid signature whatever its S and under `low_s_only` only a low one, refusing with `invalid_signature` a signature whose r or s is 0 or not below n (checked by webcpp before any backend call) and one that does not verify, and refusing a signature over a digest whose value modulo n is 0 (32 zero bytes, or n itself) as `invalid_signature` even when `sign` made it, BearSSL's verification refusing a zero multiplier, a limit its documentation states (no SHA-256 of a message gives that digest in practice); and the signature's members `low_s()` and `is_low_s()`, which call no backend. Every public function of the family that calls a backend MUST hold `secure::timing_guard` and be called by `test/timing_coverage_bearssl_test.cpp`; those that call none MUST be checked to enter none. Tests MUST run RFC 6979 section A.2.5's P-256 and SHA-256 cases, OpenSSL natively with deterministic nonces as a byte-for-byte oracle, and node's WebCrypto on Emscripten both ways.

#### Scenario: A Trystero peer's stored scalar
- **WHEN** `basic_keypair::from_secret` is given the 32-byte scalar of RFC 6979 section A.2.5's P-256 key
- **THEN** `public_key().uncompressed()` is `0x04` followed by that section's Ux and Uy, `secret()` gives the 32 bytes back, and `sign(signing_schemes::ecdsa_sha256, "sample")` is the section's r and n - s, the section's s being high

#### Scenario: A scalar out of range
- **WHEN** `from_secret` is given n, n + 1 or 32 zero bytes
- **THEN** it returns `invalid_secret_key` without calling BearSSL, and 31 or 33 bytes give `invalid_key_size`

#### Scenario: ECDH with WebCrypto
- **WHEN** node's WebCrypto imports the same scalar (`pkcs8` from `crypto::encode(crypto::formats::pkcs8, key)`) and a peer's raw public key and derives 256 bits
- **THEN** the bits equal `agree` of the key pair with the peer's `basic_public_key`

#### Scenario: A high-S signature from a peer
- **WHEN** `crypto::verify` is given RFC 6979's signature of "sample" as the section prints it, whose S is high, as WebCrypto may sign, under `any_s` and under `low_s_only`
- **THEN** `any_s` accepts it and `low_s_only` refuses it, `is_low_s()` is false, and `low_s()` returns `r || n - s`, which is what `sign` gives, `is_low_s()` accepts, and WebCrypto verifies

#### Scenario: A digest that is 0 modulo n
- **WHEN** `sign(signing_schemes::ecdsa_sha256, signing_schemes::prehashed{digest})` signs 32 zero bytes, or the 32 bytes of n, and `crypto::verify` is given that signature, `any_s`, the same marker and the key pair's public key, on BearSSL
- **THEN** `sign` succeeds and `crypto::verify` returns `invalid_signature`
