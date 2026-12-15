# crypto Specification

## Purpose

Crypto provides an optional Bitcoin Core backend for AES, ChaCha20, Poly1305 and combined
ChaCha20-Poly1305. Applications keep control of their buffers and protocol state.

## Requirements

### Requirement: Explicit provider and single symbol owner

Crypto SHALL expose `webcpp::crypto::backends::bitcoin_crypto` through
`<webcpp/crypto/backends/bitcoin_crypto.hpp>` on supported targets. Explicit selection SHALL
preserve all existing defaults. The build MUST select a single owner of ctaes and the other
Core primitives per final program, using static linkage by default. A combined application
MUST share the Hash provider's SHA-256 initialization and delegate it to the kernel when present.

#### Scenario: Standalone consumer

- **WHEN** a caller selects the new Crypto target without Hash or Bitcoin
- **THEN** its AES, ChaCha20 and Poly1305 calls link without a kernel or a node

#### Scenario: Missing dependency

- **WHEN** a program includes the optional provider header without the target
- **THEN** compilation fails with a diagnostic naming `/webcpp/crypto//bitcoin_crypto`

#### Scenario: Existing ctaes and new provider in one program

- **WHEN** a program uses existing ctaes AES, the new CBC mode, Hash and the Bitcoin kernel
- **THEN** the program has one definition of each AES routine and one owner of SHA-256 dispatch
- **AND** the build rejects incompatible archive and configuration selections

### Requirement: Existing block and stream cipher contracts

The provider SHALL implement AES-128, AES-192 and AES-256 block engines using ctaes, and
the existing IETF ChaCha20 stream engine. It MUST follow the public key, move, error, timing
guard and erasure contracts. The stream operation MUST reject a request that would cross
the 32-bit block counter boundary before modifying the data.

#### Scenario: Block cipher agreement

- **WHEN** one or more whole AES blocks are encrypted and decrypted with each supported key size
- **THEN** the result agrees with ctaes and the FIPS 197 known answers for those keys

#### Scenario: Counter limit

- **WHEN** a caller requests 65 bytes starting at block 4294967295
- **THEN** the operation returns `counter_overflow` and preserves all input bytes

### Requirement: Single-use Poly1305

The provider SHALL implement `authenticators::poly1305` with a 32-byte one-time key and a
16-byte tag. It MUST keep verification in the existing Crypto facade and expose no reusable
keyed authenticator object. The caller MUST provide a fresh one-time key for each message.

#### Scenario: Empty input or changed tag

- **WHEN** the caller authenticates an empty message and verifies a changed tag
- **THEN** tag generation handles the empty input and verification reports `authentication_failed`

### Requirement: Combined ChaCha20-Poly1305

The provider SHALL implement RFC 8439 combined encryption in caller storage, using a 32-byte
key, a 12-byte nonce and a final 16-byte tag. Callers MUST supply a unique nonce under each
key for every seal. The operation MUST reject frames shorter than the tag, payloads above
2^38 minus 64 bytes and frames overlapping the key, nonce or associated data before writing.
It MUST use the upstream AEAD directly without a message-sized temporary. It SHALL keep the
existing detached AEAD capability disabled until its entire contract is met.

#### Scenario: Successful open

- **WHEN** a valid frame is opened with the same key, nonce and associated data
- **THEN** a span borrows the plaintext prefix in its original storage, excluding the tag

#### Scenario: Invalid frame

- **WHEN** the caller supplies a 15-byte frame or overlapping associated data
- **THEN** the operation returns `invalid_input_size` and leaves the frame unchanged

#### Scenario: Failed authentication

- **WHEN** ciphertext, tag or associated data differs from an authentic message
- **THEN** opening reports `authentication_failed`, clears the payload prefix and returns no plaintext

### Requirement: Whole-block AES-256-CBC

Crypto SHALL keep `aes256_cbc_no_padding` in `unauthenticated_encryption`. Encryption MUST
require a 32-byte key and a fresh unpredictable 16-byte IV supplied by the caller. The enclosing
protocol MUST authenticate the IV and ciphertext before decryption. The implementation MUST
require equal input and output sizes divisible by 16 and output disjoint from the input, key
and IV. It MUST bound Core's signed loop arithmetic, preserve output on invalid arguments,
clear output on a backend failure and translate exceptions to `backend_failure`.

#### Scenario: A plaintext ending in padding-shaped data

- **WHEN** the last bytes look like a conventional padding sequence
- **THEN** a round trip preserves all bytes and their length

#### Scenario: Invalid or excessive range

- **WHEN** the message is a partial block, buffers overlap or the loop cannot represent its final addition
- **THEN** the operation reports a size error before calling the upstream cipher

### Requirement: Consumer integration evidence

The provider MUST be exercised with the BIP 324 length and packet ciphers, Hash's MuHash3072
accumulator and Bitcoin's in-place Merkle reduction. These integration fixtures SHALL keep
their protocol state and wire rules outside the generic cipher interfaces.

#### Scenario: BIP 324 over a key change

- **WHEN** paired directional ciphers cross a 224-packet rekey boundary with derived test keys
- **THEN** packet encoding agrees with BIP 324 and opening recovers the contents and ignore flag

#### Scenario: Terminal failure

- **WHEN** an announced length exceeds the caller's cap or packet authentication fails
- **THEN** no new plaintext is released and the receiver refuses subsequent packets

#### Scenario: Odd and repeated siblings

- **WHEN** an odd number of raw hashes is reduced in caller storage
- **THEN** the root matches scalar double SHA-256 and synthetic duplication alone leaves the mutation indicator clear
- **AND** an equal pair of real siblings at any level sets the indicator
