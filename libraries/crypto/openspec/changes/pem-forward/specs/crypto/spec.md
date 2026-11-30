## MODIFIED Requirements

### Requirement: Formats: PEM is codecs' armor over a DER format
`crypto::formats::pem(F)` SHALL encode RFC 7468's armor of `F`'s DER through codecs' `formats::armor`: lines of 64 characters, each ended by a line feed, the label of `F`. Decoding SHALL accept what codecs' armor accepts (lines ended by a line feed or by a carriage return and a line feed, the last line ending optional, nothing before the BEGIN line or after the END line), refuse the armor's faults with codecs' errors (`invalid_prefix` for a boundary or a label other than `F`'s, `invalid_length` for a line, `invalid_character` and `invalid_padding` for the base64), and refuse a DER that `F`'s decoder refuses with crypto's error. `crypto::decode` of a PEM format MUST forward to `codecs::decode<T>(format, text)` after the pair's check, as for every format, and both MUST decode in place, with no heap and `noexcept`, through codecs' `over`, whose intermediate holds the DER under `F`'s decode bound, `max_decode_input_size`, and is wiped after a `pkcs8`; a payload longer than that bound MUST be `codecs::error::input_too_long` through both, before the DER is written. `crypto::decode` MUST stop the build when the codecs call it forwards to is not `noexcept`, and `crypto::detail::decode_pem` MUST NOT exist. `<webcpp/crypto/pem.hpp>`, the namespace `crypto::pem`, the family `families::pem` and the target `/webcpp/crypto//pem-default` MUST NOT exist.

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
