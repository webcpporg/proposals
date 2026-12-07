## MODIFIED Requirements

### Requirement: Vocabulary: signing schemes, verification policies and formats in their namespaces
`<webcpp/crypto/signing.hpp>` SHALL declare the signature scheme tags in namespace `webcpp::crypto::signing_schemes` (`eddsa`, `eddsa_prehashed`, `ecdsa_sha256`, `ecdsa_sha256_recoverable`, `ecdsa_keccak256_recoverable`, `schnorr`, constexpr objects of the empty types `eddsa_t`, ..., `schnorr_t`, whose default constructors are explicit) with the marker `signing_schemes::prehashed<N>` and its deduction guides, and the verification policies in namespace `webcpp::crypto::verification_policies` (`low_s_only`, `any_s`, `canonical`, of the empty types `low_s_only_t`, `any_s_t`, `canonical_t`, explicit default constructors). `<webcpp/crypto/formats.hpp>` SHALL declare the format tags and point forms in namespace `webcpp::crypto::formats`. The verbs `crypto::sign` and `crypto::verify`, their asynchronous forms and the concepts `can_sign` and `can_verify` MUST stay in `webcpp::crypto`; a value of crypto's is encoded and decoded by codecs' verbs, `codecs::encode` and `codecs::decode`, and by its members, and `crypto::encode` and `crypto::decode` MUST NOT exist, with no alias and no using-declaration (owner decision 29). The scheme tags and `prehashed` MUST NOT exist in `webcpp::crypto` itself, with no alias; `<webcpp/crypto/config.hpp>` MUST declare the three namespaces, so that a name used without its header is a missing member of the namespace.

#### Scenario: A scheme by its namespace
- **WHEN** a program signs with `key.sign(crypto::signing_schemes::ecdsa_sha256, crypto::signing_schemes::prehashed{digest})`
- **THEN** it compiles and gives the signature `sign` of the same digest gave before the move, and `key.sign(crypto::ecdsa_sha256, message)` does not compile

#### Scenario: crypto's verbs are gone
- **WHEN** a program calls `crypto::encode(crypto::formats::spki, key)` or `crypto::decode<p256::public_key>(crypto::formats::spki, bytes)`
- **THEN** compilation stops at a missing member of namespace `webcpp::crypto`, and the same calls through `codecs::encode` and `codecs::decode` build

#### Scenario: A format named without its header
- **WHEN** a program that includes only `<webcpp/crypto/curves/p256.hpp>` names `crypto::formats::spki`
- **THEN** compilation stops at a missing member of namespace `webcpp::crypto::formats`

### Requirement: Formats: tags as values and one list
`<webcpp/crypto/formats.hpp>` SHALL declare, in namespace `webcpp::crypto::formats`, the format tags `raw`, `spki`, `pkcs8` and `der`, constexpr objects of empty types whose default constructors are explicit, each a `codecs::format` with a `static constexpr` `name`; the point form modifiers `compressed`, `uncompressed` and `xonly`, taken by `raw(form)` and `spki(form)`; `pem(inner)` for an `inner` that is `spki` (with any form) or `pkcs8`, returning `formats::pem_t<Inner>`, `codecs::over<codecs::formats::basic_armor<detail::pem_label<Inner>>, Inner>`, the armor's label `PUBLIC KEY` for `spki` and `PRIVATE KEY` for `pkcs8`, fixed by the type, so that no value of it holds another label; and one list of formats, `detail::all_formats`, a `codecs::format_list`, from which `detail::is_format_v`, crypto's declaration of every type to codecs, the tests and the guide's table of valid pairs derive, and to which a later format (JWK) is added as one tag, one line of the list and its value codecs, with no change to any existing signature. `pem` of any other format MUST stop the build with `pem`'s own message, the build's only error also where that format then reaches codecs' verbs or a member on a type of crypto's, no function of crypto MUST take a PEM label from its caller, any other armor over `spki` or `pkcs8` (`codecs::formats::armor_t` with any label, or a `basic_armor` whose label's value is not the inner format's) MUST stop the build through every verb with "webcpp::crypto: a key's PEM is formats::pem(formats::spki) or formats::pem(formats::pkcs8), whose label is the inner format's", and `formats.hpp` MUST include no curve and no backend.

#### Scenario: The label follows the inner format
- **WHEN** a P-256 public key is encoded with `crypto::formats::pem(crypto::formats::spki)` and a P-256 key pair with `crypto::formats::pem(crypto::formats::pkcs8)`
- **THEN** the texts begin with `-----BEGIN PUBLIC KEY-----` and `-----BEGIN PRIVATE KEY-----`, and each is byte for byte what OpenSSL's `PEM_write_bio_PUBKEY` and `PEM_write_bio_PrivateKey` write for the same key

#### Scenario: A hand-built armor with another label
- **WHEN** a program calls `codecs::encode(codecs::over{codecs::formats::armor("CERTIFICATE"), crypto::formats::spki}, key)` or `codecs::decode<p256::public_key>(codecs::over{codecs::formats::armor("PUBLIC KEY"), crypto::formats::spki}, text)`
- **THEN** compilation stops with the sentence that a key's PEM is `formats::pem(formats::spki)` or `formats::pem(formats::pkcs8)`, whose label is the inner format's

#### Scenario: PEM of a format that is not DER
- **WHEN** a program writes `crypto::formats::pem(crypto::formats::der)` or `crypto::formats::pem(crypto::formats::raw)` and gives it to `codecs::encode` and `codecs::decode<secp256k1::public_key>` and to both members of a secp256k1 public key
- **THEN** compilation stops with a message saying that PEM carries `pem(formats::spki)` or `pem(formats::pkcs8)`, the build's only error

#### Scenario: The room for JWK
- **WHEN** the test adds a stand-in text format to a copy of the list, with a value codec of text for one type
- **THEN** `codecs::encode`, `codecs::decode`, codecs' results and crypto's declaration take it with no change to any of them

### Requirement: Formats: registered into codecs, four mirrored forms, a fixed result
Each valid pair of a format and a type SHALL be a `codecs::value_codec<Format, T>` specialization in the type's curve's `curves/<curve>/formats.hpp`, stating its `output_kind`, `max_encoded_size` (the longest encoding its encoder writes), its decode bound `max_decode_input_size` (the longest encoded input its decoder accepts; equal to `max_encoded_size` for every pair of this change) when it decodes, and, for the private formats (`pkcs8`, `pem(pkcs8)` and a key pair's `raw`), `secret = true`. A value of crypto's SHALL be encoded and decoded by codecs' verbs: `codecs::encode(format, value)`, returning codecs' default result (`bytes<N>` for a binary format, `text<N>` for PEM, `secret_bytes<N>` and `secret_text<N>` for a private one, `N` the value codec's bound, for a PEM the exact length of the pair's longest PEM); `codecs::encode(format, value, token)` with any codecs token; `codecs::encode(format, value, output)` into a caller's `std::span<std::uint8_t>` or `std::span<char>`, returning `result<std::size_t>`; `codecs::decode<T>(format, input)`, returning `result<T>`, `input` a `std::span<std::uint8_t const>` for `raw`, `spki`, `pkcs8` and `der` and, for `pem(F)`, a `std::string_view` or any text codecs takes (a contiguous sized range of `char`); and by the members `value.encode(format)` and `T::decode(format, input)`, which call codecs' verbs and give the same bytes, values and errors. The members SHALL be `noexcept` exactly when codecs' verb is for the same arguments: every pair of crypto's into its default result or a span is `noexcept`, PEM decodes included, but a secp256k1 key pair's decodes, which may throw where exceptions exist. A value codec MUST report a fault of its value (a moved-from key pair's `invalid_state`, an out-of-range signature's `invalid_signature`) before `output_too_small`; codecs' span form, which checks the size first, reports `output_too_small` first. A program using one curve's formats MUST pull no other backend. No encode and no decode of a value of crypto's MUST allocate from the heap with codecs' default and fixed results, a PEM decode from a text of a dynamic size included, but a secp256k1 key pair's decode, whose signing context is one allocation from `std::pmr::get_default_resource()`, as `from_secret` makes it; `secp256k1::basic_keypair::decode(format, input, std::pmr::memory_resource*)` (`raw`, `pkcs8`, `pem(pkcs8)` with any allocator, and no other format) SHALL take it from the program's resource instead, refusing, with exactly one error, a pair codecs' verb refuses with the diagnostics of codecs' verbs (`codecs::check_conversion`, first), any other format codecs converts (a composition) with "webcpp::crypto: a key pair decodes with a memory resource from formats::raw, formats::pkcs8 or formats::pem(formats::pkcs8)", and a PEM given bytes with "webcpp::crypto: a PEM decodes from a text: a std::string_view, or a contiguous sized range of char", and giving the errors codecs' verb gives, `input_too_long` past the bound included, for `raw` and `pkcs8` from bytes as for the PEM; the private results MUST be move-only and wiped on destruction and on move; the span form MUST refuse an output shorter than the exact encoding with `codecs::error::output_too_small` and write nothing on any error. `crypto::formats::max_encoded_size<Format, T>` SHALL be the value codec's `max_encoded_size`, and `crypto::formats::max_decode_input_size<Format, T>` its `max_decode_input_size`; a crypto value codec that decodes and states no decode bound MUST stop the build. The decode bound is the pair's acceptance contract, which codecs enforces on every path (codecs' owner decision 29): an input longer than `max_decode_input_size` MUST be `codecs::error::input_too_long`, directly and through PEM, before the value codec reads it, and every pair's largest valid input, exactly `max_decode_input_size` long, MUST decode.

#### Scenario: The same bytes from every form
- **WHEN** a secp256k1 public key is encoded with `codecs::encode(crypto::formats::spki, key)`, `key.encode(crypto::formats::spki)`, `codecs::encode(crypto::formats::spki, key, output)` and `codecs::encode(crypto::formats::spki, key, codecs::tokens::fixed<88>)`
- **THEN** the four give the same 88 bytes, and `codecs::decode<secp256k1::public_key>(crypto::formats::spki, bytes)` and `secp256k1::public_key::decode(crypto::formats::spki, bytes)` give the key back

#### Scenario: Two bounds, equal today
- **WHEN** the test iterates every valid pair that decodes
- **THEN** each states `max_decode_input_size`, and it equals `max_encoded_size` (Ed25519's and X25519's `pkcs8` 48, P-256's 138, secp256k1's 135)

#### Scenario: No heap
- **WHEN** every valid pair of the format table is encoded and decoded through `codecs::encode`, `codecs::decode` and the members under a counting `operator new`, each PEM decoded from a `std::string_view`, a secp256k1 key pair's signing context taken from a resource lent as the default
- **THEN** the count is zero

#### Scenario: The key pair decode with a memory resource
- **WHEN** `secp256k1::keypair::decode(format, input, &arena)` is given a valid `pem(pkcs8)` text, a PEM whose payload is 136 bytes, a `pkcs8` of 136 bytes and a `raw` of 33 bytes, and, in programs of their own, `formats::spki`, `codecs::over{codecs::formats::base64, crypto::formats::pkcs8}` from a `std::string_view`, and `pem(pkcs8)` from a `std::span<std::uint8_t const>`
- **THEN** the valid PEM gives the key pair with its context from the arena and nothing from the heap, the three over-long inputs are `codecs::error::input_too_long` as `codecs::decode` gives, and the three programs stop with codecs' list message, the three-format sentence and the text sentence respectively, each the build's only error

#### Scenario: A PEM's exact capacity
- **WHEN** a P-256 public key and key pair are encoded with `codecs::encode(crypto::formats::pem(crypto::formats::spki), key)` and `codecs::encode(crypto::formats::pem(crypto::formats::pkcs8), key_pair)`
- **THEN** the results are a `text<178>` and a `secret_text<241>`, each full

#### Scenario: A token of codecs'
- **WHEN** a P-256 public key is encoded with `codecs::encode(crypto::formats::pem(crypto::formats::spki), key, codecs::tokens::append_to(text))` into a string that holds a line
- **THEN** the string holds the line followed by the 178 characters of the PEM

#### Scenario: One curve, one backend
- **WHEN** a program that includes only `curves/ed25519/formats.hpp` and links only libsodium encodes and decodes every Ed25519 format
- **THEN** it builds and runs, as the existing tests that build each family without the others do

#### Scenario: The largest valid input of every pair decodes
- **WHEN** the test iterates every valid pair that decodes and decodes, directly and, for `spki` and `pkcs8`, through `pem(F)`, a valid input exactly `max_decode_input_size` long (Ed25519's and X25519's public `raw` 32 and `spki` 44, key pair `raw` 32 and `pkcs8` 48, signature `raw` 64; P-256's public `raw` 65 and `spki` 91, key pair `raw` 32 and `pkcs8` 138, signature `raw` 64 and `der` 72; secp256k1's public `raw` 65 and `spki` 88, x-only `raw` 32, key pair `raw` 32 and `pkcs8` 135, ECDSA `raw` 64 and `der` 72, recoverable `raw` 65, Schnorr `raw` 64)
- **THEN** each decodes, and the same input with one byte appended is `codecs::error::input_too_long`

### Requirement: Formats: the valid pairs, checked with the type's list
`codecs::encodable<T, Format>` and `codecs::decodable<T, Format>` SHALL be true exactly for these pairs and for their compositions under another codec (`codecs::over{codecs::formats::base64, crypto::formats::spki}`), crypto's `pem` being the only armor over a DER format; crypto SHALL declare each of its value types to codecs by one `codecs::value_formats` partial specialization (owner decision 29), so that `codecs::encode`, `codecs::encoded_size`, `codecs::decode`, the members and `secp256k1::basic_keypair::decode(format, input, memory_resource)` stop the build for every other pair of a crypto type with exactly one error: the pair's own sentence when it has one (below), else codecs' `static_assert` whose message says the type has no such format and whose failed requirement names the type's list of formats, a `codecs::format_list`, else codecs' sentence that the type lists the format and no value codec of the pair converts it:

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

A key pair's `raw` MUST be its `secret()` on encoding and its `from_secret` on decoding, with no second implementation. The default point form of `raw` and `spki` MUST be the uncompressed point on every EC curve, and `compressed` MUST be offered on every EC curve and every backend. `raw(xonly)` decoded into a `secp256k1::public_key` MUST stop the build with a message naming `xonly_public_key`. On a backend whose keys live in WebCrypto (`detail::asynchronous_backend_v`), the private formats MUST be refused at compile time with a message naming WebCrypto's `exportKey`. A type whose curve's `formats.hpp` is not included MUST be refused with the sentence naming that header, and a `forms_of` without the default form with its sentence; crypto's sentences MUST keep their texts and be reported in `<webcpp/crypto/formats.hpp>`. `crypto::detail::pair_accepted` and `crypto::detail::refuse_pair` MUST NOT exist.

#### Scenario: Ed25519 and DER
- **WHEN** a program calls `codecs::encode(crypto::formats::der, signature)` with an Ed25519 signature
- **THEN** compilation stops with a message saying that Ed25519 and BIP340 signatures have no DER form, the build's only error, and `key.encode(crypto::formats::der)` of the same signature stops with the same

#### Scenario: A format the type does not have
- **WHEN** a program calls `codecs::encode(crypto::formats::pkcs8, public_key)` with an Ed25519 public key, and `codecs::encode(codecs::formats::hex, public_key)`
- **THEN** each stops with codecs' message that the type has no such format, the failed requirement naming `webcpp::codecs::format_list` of `raw_t<default_form_t>`, `spki_t<default_form_t>` and `pem_t<spki_t<default_form_t>>`, the build's only error

#### Scenario: A key pair's raw is its secret
- **WHEN** a P-256 key pair `k` is encoded with `crypto::formats::raw`
- **THEN** the bytes equal `k.secret()->bytes()`, the result is a `secret_bytes<32>`, and `codecs::decode<p256::keypair>(crypto::formats::raw, bytes)` has `k`'s public key

#### Scenario: A compressed P-256 key on BearSSL
- **WHEN** a P-256 public key on BearSSL is encoded with `crypto::formats::raw(crypto::formats::compressed)` and decoded with `crypto::formats::raw`
- **THEN** the 33 bytes are OpenSSL's compressed form of the key, and the decoded key equals the original

#### Scenario: Wycheproof's compressed points on BearSSL
- **WHEN** every case of Wycheproof's `ecdh_secp256r1_ecpoint_test.json` whose public key is a compressed point is decoded with `codecs::decode<p256::basic_public_key<backends::bearssl>>(crypto::formats::raw, bytes)`
- **THEN** tcId 2, the compressed form of tcId 1's point, decodes to that point and agrees on its shared x, the seven invalid ones give `invalid_public_key`, and OpenSSL's `EC_POINT_oct2point` decodes and refuses the same points

#### Scenario: A list in one place
- **WHEN** the test of the format table iterates `detail::all_formats` over every type
- **THEN** `codecs::encodable` is true exactly for the table's pairs, and the guide's table is generated from the same list

### Requirement: Formats: DER of the typed ECDSA signatures
`codecs::encode(crypto::formats::der, signature)`, `signature` a `p256::ecdsa_signature` or a `secp256k1::ecdsa_signature`, SHALL write strict DER of 8 to 72 bytes, its exact size known before any write, refusing r or s 0 or not below n with `invalid_signature`, and `codecs::decode<ecdsa_signature>(crypto::formats::der, bytes)` SHALL accept only the DER that encoding gives again, returning `codecs::error::input_too_long` for more than 72 bytes, before the backend reads them, and `invalid_signature` for any other bytes.

#### Scenario: A non-canonical DER signature
- **WHEN** `codecs::decode<p256::ecdsa_signature>(crypto::formats::der, bytes)` is given a Wycheproof case of `ecdsa_secp256r1_sha256_test.json` whose DER has a leading zero byte it does not need
- **THEN** it returns `invalid_signature`

#### Scenario: A short buffer
- **WHEN** `codecs::encode(crypto::formats::der, signature, output)` is given a buffer one byte shorter than the signature's DER
- **THEN** it returns `codecs::error::output_too_small` and the buffer is untouched

#### Scenario: A DER signature longer than 72 bytes
- **WHEN** `codecs::decode<p256::ecdsa_signature>(crypto::formats::der, bytes)` and `codecs::decode<secp256k1::ecdsa_signature>(crypto::formats::der, bytes)` are given a Wycheproof case whose DER is longer than 72 bytes
- **THEN** each returns `codecs::error::input_too_long`

### Requirement: Formats: PEM is codecs' armor over a DER format
`crypto::formats::pem(F)` SHALL encode RFC 7468's armor of `F`'s DER through codecs' `formats::basic_armor` with the label of `F` in its type: lines of 64 characters, each ended by a line feed. Decoding SHALL accept what codecs' armor accepts (lines ended by a line feed or by a carriage return and a line feed, the last line ending optional, nothing before the BEGIN line or after the END line), refuse the armor's faults with codecs' errors (`invalid_prefix` for a boundary or a label other than `F`'s, `invalid_length` for a line, `invalid_character` and `invalid_padding` for the base64), and refuse a DER that `F`'s decoder refuses with crypto's error. `codecs::decode` of a PEM format, and the member, MUST decode in place, from a `std::string_view` or a contiguous sized range of `char`, with no heap and `noexcept` (but a secp256k1 key pair's), through codecs' `over`, whose intermediate holds the DER under `F`'s decode bound, `max_decode_input_size`, and is wiped after a `pkcs8`; a payload longer than that bound MUST be `codecs::error::input_too_long`, before the DER is written, the error the same DER gives when decoded directly (codecs' owner decision 29). `crypto::detail::decode_pem` MUST NOT exist. `<webcpp/crypto/pem.hpp>`, the namespace `crypto::pem`, the family `families::pem` and the target `/webcpp/crypto//pem-default` MUST NOT exist.

#### Scenario: OpenSSL's PEM
- **WHEN** the PEM texts OpenSSL writes for an Ed25519, an X25519, a P-256 and a secp256k1 key, public and private, are decoded with `codecs::decode` and encoded again
- **THEN** each decodes, and encoding gives OpenSSL's text byte for byte

#### Scenario: CRLF lines
- **WHEN** a P-256 public key's PEM is decoded with every line feed replaced by a carriage return and a line feed
- **THEN** it decodes to the same key

#### Scenario: A certificate given as a key
- **WHEN** a text whose label is `CERTIFICATE` is decoded with `crypto::formats::pem(crypto::formats::spki)`
- **THEN** it returns `codecs::error::invalid_prefix`

#### Scenario: An RSA key's PEM given as a P-256 key
- **WHEN** the PEM of an RSA public key (294 bytes of DER) under `PUBLIC KEY` is decoded with `codecs::decode<p256::public_key>(crypto::formats::pem(crypto::formats::spki), text)` and with the member `p256::public_key::decode`, `text` a `std::string_view`, under a counting `operator new`, and its DER directly with `codecs::decode<p256::public_key>(crypto::formats::spki, der)`
- **THEN** each returns `codecs::error::input_too_long`, nothing is allocated and nothing is written past 138 bytes

#### Scenario: A private key's PEM with no heap
- **WHEN** `codecs::decode<ed25519::keypair>(crypto::formats::pem(crypto::formats::pkcs8), text)` decodes OpenSSL's PEM of an Ed25519 private key from a `std::string_view` under a counting `operator new`
- **THEN** it gives the key pair, the counter is zero, and the 48-byte intermediate is wiped

### Requirement: Key formats: SPKI, PKCS#8 and PEM, strict
Each curve SHALL offer its keys through `codecs::encode` and `codecs::decode` with the formats `raw`, `spki`, `pkcs8`, `pem(spki)` and `pem(pkcs8)` of `crypto::formats` (PEM per RFC 7468 through codecs' armor: labels `PUBLIC KEY` and `PRIVATE KEY` taken from the inner format, lines of 64 characters, LF on encoding): Ed25519 and X25519 per RFC 8410 (on libsodium, RFC 8410's fixed DER prefix and the 32 key bytes, a recorded constant), secp256k1 per RFC 5480 with its OID, P-256 per RFC 5480 and RFC 5915 (SPKI with the uncompressed point by default, 91 bytes, or the compressed point, 59 bytes, and PKCS#8 version 0 whose `ECPrivateKey` is version 1 with the `publicKey` and without `parameters`, 138 bytes, by fixed layouts on BearSSL, the curve's backend, `design.md` D36 of the foundation; a PKCS#8 without `publicKey` or with `[0] parameters` refused). The names `encode_spki`, `decode_spki`, `encode_pkcs8`, `decode_pkcs8`, `max_spki_size` and `max_pkcs8_size` of every curve, and the namespace `crypto::pem`, MUST NOT exist. Decoding of the DER formats MUST accept an encoding only when re-encoding what was decoded gives the same bytes, on every backend, and refuse anything else with `invalid_encoding`, but an input longer than the pair's `max_decode_input_size`, which is `codecs::error::input_too_long`, directly and through PEM alike. Tests MUST run round trips, malformed-input refusals, and OpenSSL natively and WebCrypto's `importKey` and `exportKey` (`raw`, `spki`, `pkcs8`) under node as outside oracles; for secp256k1, which WebCrypto lacks, node's `crypto` module (`createPrivateKey`, `createPublicKey`, `export`) is the oracle under node.

#### Scenario: An Ed25519 key from WebCrypto
- **WHEN** node's WebCrypto exports an Ed25519 key pair as `pkcs8` and `spki` and the library decodes both on libsodium with `codecs::decode`
- **THEN** the key pair signs as WebCrypto's does, and encoding it again gives the same bytes

#### Scenario: PKCS#8 version 2 is refused
- **WHEN** `codecs::decode<ed25519::keypair>(crypto::formats::pkcs8, bytes)` is given an Ed25519 PKCS#8 that carries the public key (version 2, 83 bytes, longer than the pair's bound of 48), and `codecs::decode` of its PEM through `pem(pkcs8)`
- **THEN** each returns `codecs::error::input_too_long` on libsodium, Ed25519's backend, through the member too, and RFC 8410 section 10.3's version 2 with an attribute (116 bytes) likewise; only a direct call of crypto's value codec, which no verb makes, still gives `invalid_encoding`

#### Scenario: A P-256 key from WebCrypto
- **WHEN** node's WebCrypto exports a P-256 key pair imported from `codecs::encode(crypto::formats::pkcs8, key)`'s bytes as `pkcs8` and its public key as `spki`, and the library decodes both on BearSSL
- **THEN** the exports are exactly the 138 and 91 bytes `codecs::encode` writes, and a PKCS#8 of the same key carrying `[0] parameters` (150 bytes) is refused with `codecs::error::input_too_long` (longer than 138) and one without `publicKey` (67 bytes) with `invalid_encoding`

#### Scenario: An X25519 key from WebCrypto
- **WHEN** node's WebCrypto exports an X25519 key pair as `pkcs8` and `spki`, and the library decodes each into `x25519::keypair` or `x25519::public_key`
- **THEN** each agrees with WebCrypto's `deriveBits` against the same peer, and encoding again gives the same bytes

#### Scenario: A libp2p PeerId's key
- **WHEN** a P-256 public key's SPKI DER from OpenSSL is decoded by `codecs::decode<p256::basic_public_key<backends::bearssl>>(crypto::formats::spki, bytes)` and re-encoded
- **THEN** the bytes are identical, as a libp2p PeerId of an ECDSA key requires

### Requirement: P-curves: DER signatures and public key forms
P-256 SHALL offer its typed ECDSA signature, `p256::ecdsa_signature`, encoded and decoded with `crypto::formats::der` (encoding into codecs' fixed result of at most 72 bytes, or the caller's span; decoding returning the typed `r || s`; a refusal writing nothing), decoding strict DER only (BearSSL's `br_ecdsa_asn1_to_raw`, then re-encoded by `br_ecdsa_raw_to_asn1` and required to give the same bytes); and the public key type `curves::p256::basic_public_key`, made by `from_bytes` from the uncompressed point (`0x04 || x || y`, 65 bytes) or the compressed point (33 bytes), or by `from_coordinates` from raw 32-byte `x` and `y`, refusing a point off the curve or the identity with `invalid_public_key`, and serialised by `uncompressed()`, `compressed()`, `crypto::formats::raw` and `crypto::formats::raw(crypto::formats::compressed)`, on BearSSL, the curve's backend, OpenSSL being the tests' oracle; a compressed point SHALL be decompressed on BearSSL's internal i31 integers, whose prototypes, declared by crypto, a C test MUST check against BearSSL's `inner.h`. The names `to_der`, `from_der` and `max_der_size` MUST NOT exist. The documentation MUST say these serve WebAuthn's ES256 verification and that COSE parsing and WebAuthn's protocol stay outside crypto. Tests MUST run Wycheproof's `ecdsa_secp256r1_sha256_test.json` (DER) and `ecdsa_secp256r1_sha256_p1363_test.json` (raw), and NIST's ECDSA signature and public-key validation vectors for P-256 (ACVP's JSON, from the `acvp` submodule, or CAVP's archives once gate O3 pins them).

#### Scenario: A non-canonical DER signature
- **WHEN** `codecs::decode<p256::ecdsa_signature>(crypto::formats::der, bytes)` is given a Wycheproof case whose DER has a leading zero byte it does not need
- **THEN** it returns `invalid_signature`

#### Scenario: A COSE key's coordinates
- **WHEN** `public_key` is made by `from_coordinates` from the raw `x` and `y` of a passkey's COSE key and verifies an assertion's signature under `any_s` after `codecs::decode<p256::ecdsa_signature>(crypto::formats::der, ...)`
- **THEN** the verification succeeds, and the same `x` with `y` changed by one is refused as `invalid_public_key`

### Requirement: Signatures: the format helpers have one set of names
`p256::ecdsa_signature`, `secp256k1::ecdsa_signature` and `secp256k1::recoverable_signature` SHALL each offer the members `low_s()` (r || n - s when s is above (n - 1) / 2, the signature unchanged otherwise, the recovery id's bit 0 flipped on a recoverable signature whose s it replaces; `invalid_signature` when r or s is 0 or not below n) and `is_low_s()` (`bool`: true exactly when 0 < r < n and 0 < s <= (n - 1) / 2); DER is the format `crypto::formats::der`. The names `normalize_ecdsa`, `check_low_s`, `normalize_low_s`, the free `is_low_s`, `to_der` and `from_der` MUST NOT exist. The 64-byte r || s (IEEE P1363, WebCrypto's form) is the signature's `raw` form on both curves.

#### Scenario: The same helper on both curves
- **WHEN** a high-S signature of each curve has its `low_s()` called
- **THEN** the result is r || n - s for that curve's n, `is_low_s()` is false before and true after, and `codecs::encode(crypto::formats::der, ...)` then `codecs::decode` gives the result back

### Requirement: secp256k1: its encodings and the x-only tweak
The interface of `curves::secp256k1` SHALL offer its keys and signatures through `codecs::encode` and `codecs::decode` (the public key's `raw` uncompressed by default, `raw(formats::compressed)` and, to encode, `raw(formats::xonly)`; `spki` uncompressed by default and `spki(formats::compressed)`, decoding either form; the x-only key's `raw`; the ECDSA signature's `der`, strict DER, BIP66, at most 72 bytes), the signature members `low_s()` and `is_low_s()` (the low-S form `crypto::verify` requires under `low_s_only`), `xonly_public_key::tweak_add` (an x-only key tweaked by any 32-byte tweak: the tweaked x-only key and its parity, `secp256k1_xonly_pubkey_tweak_add`), `xonly_public_key::verify_tweak` (`secp256k1_xonly_pubkey_tweak_add_check`) and `basic_keypair::tweak_xonly` (the key pair tweaked in place by any 32-byte tweak, `secp256k1_keypair_xonly_tweak_add`), each a wrapper over libsecp256k1's own function or arithmetic on public bytes, reading the canary and allocating nothing; a key pair whose tweak gives no valid key is wiped. The caller computes a tweak; crypto MUST NOT compute a protocol's tweak, decode lax DER, serialize transactions, compute sighashes or derive keys.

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
- **WHEN** a BIP340 x-only public key is decoded with `codecs::decode<secp256k1::xonly_public_key>(crypto::formats::raw(crypto::formats::xonly), bytes)`
- **THEN** the key is the one of even y, and `codecs::encode(crypto::formats::raw, key)` gives the 32 bytes back

### Requirement: P-256: a key pair from a raw scalar, raw ECDH and low S
Increment 3 SHALL add, on BearSSL on all four targets and first of the P-curves (the foundation's `design.md` D36), `curves::p256::basic_keypair<Backend>::from_secret` from a raw 32-byte big-endian secret scalar d, refusing another size with `invalid_key_size` and d = 0 or d >= n with `invalid_secret_key` by a constant-time comparison before any backend call, and computing the public key; `generate()`, drawing from `random_device` until the scalar is valid; `secret()`, the scalar as `secret<32>`; `sign(signing_schemes::ecdsa_sha256, input)` over the message's SHA-256 or a 32-byte `prehashed` digest, with RFC 6979's nonce, returning a `p256::ecdsa_signature`, `r || s` (IEEE P1363, 64 bytes) with low S: RFC 6979's signature, its s replaced by n - s when above (n - 1) / 2; `agree` with a validated peer key, returning the shared point's x coordinate as `secret<32>` (WebCrypto's `deriveBits` of 256 bits); `crypto::verify(signing_schemes::ecdsa_sha256, policy, signature, input, public_key)`, the policy `low_s_only` or `any_s`, accepting under `any_s` a valid signature whatever its S and under `low_s_only` only a low one, refusing with `invalid_signature` a signature whose r or s is 0 or not below n (checked by webcpp before any backend call) and one that does not verify, and refusing a signature over a digest whose value modulo n is 0 (32 zero bytes, or n itself) as `invalid_signature` even when `sign` made it, BearSSL's verification refusing a zero multiplier, a limit its documentation states (no SHA-256 of a message gives that digest in practice); and the signature's members `low_s()` and `is_low_s()`, which call no backend. Every public function of the family that calls a backend MUST hold `secure::timing_guard` and be called by `test/timing_coverage_bearssl_test.cpp`; those that call none MUST be checked to enter none. Tests MUST run RFC 6979 section A.2.5's P-256 and SHA-256 cases, OpenSSL natively with deterministic nonces as a byte-for-byte oracle, and node's WebCrypto on Emscripten both ways.

#### Scenario: A Trystero peer's stored scalar
- **WHEN** `basic_keypair::from_secret` is given the 32-byte scalar of RFC 6979 section A.2.5's P-256 key
- **THEN** `public_key().uncompressed()` is `0x04` followed by that section's Ux and Uy, `secret()` gives the 32 bytes back, and `sign(signing_schemes::ecdsa_sha256, "sample")` is the section's r and n - s, the section's s being high

#### Scenario: A scalar out of range
- **WHEN** `from_secret` is given n, n + 1 or 32 zero bytes
- **THEN** it returns `invalid_secret_key` without calling BearSSL, and 31 or 33 bytes give `invalid_key_size`

#### Scenario: ECDH with WebCrypto
- **WHEN** node's WebCrypto imports the same scalar (`pkcs8` from `codecs::encode(crypto::formats::pkcs8, key)`) and a peer's raw public key and derives 256 bits
- **THEN** the bits equal `agree` of the key pair with the peer's `basic_public_key`

#### Scenario: A high-S signature from a peer
- **WHEN** `crypto::verify` is given RFC 6979's signature of "sample" as the section prints it, whose S is high, as WebCrypto may sign, under `any_s` and under `low_s_only`
- **THEN** `any_s` accepts it and `low_s_only` refuses it, `is_low_s()` is false, and `low_s()` returns `r || n - s`, which is what `sign` gives, `is_low_s()` accepts, and WebCrypto verifies

#### Scenario: A digest that is 0 modulo n
- **WHEN** `sign(signing_schemes::ecdsa_sha256, signing_schemes::prehashed{digest})` signs 32 zero bytes, or the 32 bytes of n, and `crypto::verify` is given that signature, `any_s`, the same marker and the key pair's public key, on BearSSL
- **THEN** `sign` succeeds and `crypto::verify` returns `invalid_signature`
