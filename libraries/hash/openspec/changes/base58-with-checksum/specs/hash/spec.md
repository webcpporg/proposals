## ADDED Requirements

### Requirement: Base58Check: the double SHA-256 checksum
`<webcpp/hash/checksums.hpp>` SHALL declare, in namespace `webcpp::hash::checksums`, the type `double_sha256` with `static constexpr std::size_t size = 4` and `static void compute(std::span<std::uint8_t const> payload, std::span<std::uint8_t, 4> out) noexcept`, which writes the first 4 bytes of SHA-256(SHA-256(payload)), so that it satisfies `codecs::formats::base58_checksum`. It MUST include no codecs header and no C library's header, allocate nothing, branch on no byte of the payload and index no table by one, hold `secure::timing_guard` and wipe the digests it computed with `secure::erase_secret`.

#### Scenario: The checksum of a P2PKH payload
- **WHEN** `compute` is given the 21 bytes `00f54a5851e9372b87810a8e60cdd2e7cfd80b6e31`
- **THEN** it writes `c7f18fe8`, the first 4 bytes of their double SHA-256

#### Scenario: The empty payload
- **WHEN** `compute` is given no bytes
- **THEN** it writes the first 4 bytes of SHA-256 of SHA-256 of the empty string, `5df6e0e2`

### Requirement: Base58Check: a codecs format of hash's
`<webcpp/hash/base58_with_checksum.hpp>` SHALL declare, in namespace `webcpp::hash::formats`, `base58_with_checksum_t`, the type `codecs::formats::basic_base58<100, codecs::formats::bitcoin_alphabet, checksums::double_sha256>`, and the object `base58_with_checksum`; a program names the target `/webcpp/hash//base58_with_checksum`, which is `/webcpp/hash//hash` and `/webcpp/codecs//codecs`, and no other header of hash MUST include a codecs header. Encoding MUST give the base58 of the payload followed by its checksum; decoding MUST give the payload without the checksum, `codecs::error::checksum_mismatch` when the checksum differs and `codecs::error::invalid_length` when fewer than 4 bytes decode; a secret operation (a secret input, a secret token or a secret result) MUST run codecs' constant-time conversion and compare the checksum inside the engaged guard.

#### Scenario: Bitcoin Core's valid keys and addresses
- **WHEN** every entry of Bitcoin Core's `key_io_valid.json` whose string is base58 (a P2PKH or P2SH address, or a WIF private key) is decoded with `codecs::decode(hash::formats::base58_with_checksum, text)` and its payload encoded again
- **THEN** the payload is the version byte and the entry's hash or key (with the compression byte for a compressed WIF key), and the encoding gives the entry's string; a WIF key's decode through `codecs::tokens::secret` gives the same bytes in a secret result

#### Scenario: A changed character
- **WHEN** one character of `1PMycacnJaSqwwJqjawXBErnLsZ7RkXUAs` is replaced by another of the alphabet
- **THEN** the decode returns `codecs::error::checksum_mismatch`

#### Scenario: Too short for a checksum
- **WHEN** the text `111`, three zero bytes, is decoded
- **THEN** the decode returns `codecs::error::invalid_length`
