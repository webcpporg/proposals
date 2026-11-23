## ADDED Requirements

### Requirement: HPKE: RFC 9180 composed from crypto's primitives
The library SHALL offer RFC 9180's HPKE in `webcpp::crypto::public_key_encryption::hpke`, declared by `<webcpp/crypto/public_key_encryption/hpke.hpp>` and its parts `hpke/key_encapsulation.hpp`, `hpke/key_derivation.hpp` and `hpke/context.hpp`, with no backend of its own. Every value it produces MUST be byte for byte RFC 9180's for the same inputs, and `crypto::hybrid` MUST NOT be used.

#### Scenario: MLS suite 0x0001
- **WHEN** a program seals to an X25519 public key with `hpke::suite<key_encapsulation::x25519_hkdf_sha256, key_derivation::hkdf_sha256, cipher::aes128_gcm>` in base mode
- **THEN** OpenSSL's `OSSL_HPKE_open` with the suite X25519, HKDF-SHA256, AES-128-GCM opens it, and with `hpke::backends<backends::sodium, backends::bearssl>` as the suite's backend the program seals it without linking OpenSSL

### Requirement: HPKE: the primitives it is made of
HPKE SHALL be composed from X25519's and P-256's typed key pairs, webcpp::hash's HKDF over input pieces (`hash::hkdf_extract` and `hash::hkdf_expand` taking `byte_pieces`, hash's change `hkdf-pieces`), and crypto's AEADs of `crypto::ciphers` through the concept `secret_key_encryption::aead::cipher`; it MUST NOT compute HKDF itself.

#### Scenario: The labeled HKDF is webcpp::hash's
- **WHEN** the key schedule computes `LabeledExpand(secret, "key", key_schedule_context, key_size)`
- **THEN** it calls `hash::hkdf_expand` with the pieces `I2OSP(L, 2)`, `"HPKE-v1"`, the suite identifier, the label and the context, and copies none of them

### Requirement: HPKE: suites as types
`hpke::suite<KeyEncapsulation, KeyDerivation, Cipher, Backend = hpke::default_backends>` (`Backend` also one backend for the key pairs and the cipher, or `hpke::backends<KeyBackend, CipherBackend>`) SHALL take `key_encapsulation::x25519_hkdf_sha256` (0x0020) or `p256_hkdf_sha256` (0x0010), `key_derivation::hkdf_sha256` (0x0001) or `hkdf_sha512` (0x0003), and `cipher::aes128_gcm` (0x0001), `aes256_gcm` (0x0002), `chacha20_poly1305` (0x0003) or `export_only` (0xFFFF), in any combination.

#### Scenario: A suite with a key derivation that is not the key encapsulation's
- **WHEN** the CFRG vectors of DHKEM(X25519, HKDF-SHA256) with HKDF-SHA512 and ChaCha20-Poly1305 run
- **THEN** every value matches, the key encapsulation's shared secret computed with HKDF-SHA256 and the key schedule with HKDF-SHA512

### Requirement: HPKE: the suite parameters and their concepts
Each suite parameter SHALL be constrained by its concept (`key_encapsulation_mechanism`, `key_derivation_function`, `suite_cipher`) and carry its RFC 9180 identifier as `id` and its sizes under readable names (`shared_secret_size`, `encapsulated_key_size`, `public_key_size`, `secret_key_size`, `hash_size`, `key_size`, `nonce_size`, `tag_size`). A cipher parameter MUST wrap a `ciphers::` type, not be one. The key encapsulation MUST derive with its own key derivation.

#### Scenario: A tag that is not a cipher
- **WHEN** a program names `hpke::suite<key_encapsulation::x25519_hkdf_sha256, key_derivation::hkdf_sha256, ciphers::aes128_gcm>`
- **THEN** compilation stops at the concept `suite_cipher`

### Requirement: HPKE: the mode follows from the arguments
The suite SHALL set up a sender with `begin_sending(recipient_public_key, application_info)` (base), adding `pre_shared_key` (psk), `sender_keypair` (auth) or both in that order (auth_psk), returning `result<sender_context_type>`, and a recipient with `begin_receiving(encapsulated_key, recipient_keypair, application_info[, pre_shared_key][, sender_public_key])`, returning `result<recipient_context_type>`. No mode tag MUST exist; `hpke::pre_shared_key{key, id}` MUST bundle the key and its id.

#### Scenario: The four modes agree with RFC 9180
- **WHEN** the CFRG vectors' entries of mode 0, 1, 2 and 3 run through `begin_sending` with the entry's ephemeral seed and through the public `begin_receiving`
- **THEN** each gives the entry's `enc`, its 257 ciphertexts and its three exported values

### Requirement: HPKE: the single-shot calls and the misuses
The single-shot `seal(recipient_public_key, application_info, associated_data, plaintext, ciphertext[, pre_shared_key][, sender_keypair])`, returning the encapsulated key, and `open(encapsulated_key, recipient_keypair, application_info, associated_data, ciphertext, plaintext[, pre_shared_key][, sender_public_key])` SHALL follow the same rule. An argument list that is none of the four forms MUST stop the build with one message listing them.

#### Scenario: Auth without a sender key cannot be written
- **WHEN** a program passes a `sender_public_key` to `begin_sending`, a `sender_keypair` to `begin_receiving`, or the pre-shared key after the sender's key
- **THEN** compilation stops with the message listing the four argument lists

### Requirement: HPKE: readable names
The public API SHALL use `associated_data`, `application_info`, `pre_shared_key` (with `key` and `id`), `encapsulated_key`, `recipient_public_key`, `recipient_keypair`, `sender_keypair`, `sender_public_key`, `derive_from_seed`, `export_secret` and `purpose`, `begin_sending` and `begin_receiving`, `sender_context` and `recipient_context`, and no RFC acronym (`aad`, `info`, `psk`, `enc`, `pkR`, `skR`, `Setup`) as a name; the guide MUST carry the table from every RFC 9180 name to crypto's.

#### Scenario: The guide's table
- **WHEN** a reader looks up `SetupAuthPSKR` or `exporter_context` in the guide's HPKE section
- **THEN** the table names `begin_receiving(encapsulated_key, recipient_keypair, application_info, pre_shared_key, sender_public_key)` and `purpose`

### Requirement: HPKE: contexts
`sender_context` SHALL offer `seal(associated_data, plaintext, ciphertext)`, writing the ciphertext followed by the tag, `export_secret<Length>(purpose)` returning `result<secret<Length>>`, `export_secret(purpose, output)` filling a caller's buffer, and `encapsulated_key()`; `recipient_context` SHALL offer `open(associated_data, ciphertext, plaintext)` and the same two `export_secret`. A failed open MUST zero its output and leave the sequence number unchanged.

#### Scenario: A failed open does not advance
- **WHEN** a recipient context opens a ciphertext whose last byte was changed, then the unchanged ciphertext
- **THEN** the first returns `authentication_failed` with its output zeroed, and the second opens

#### Scenario: An exported secret
- **WHEN** both contexts call `export_secret<32>(purpose)` and `export_secret(purpose, output)` with a 32-byte `output`
- **THEN** all four give the same 32 bytes

### Requirement: HPKE: the sequence number and the contexts' lifetime
The sequence number MUST be internal, 64 bits, incremented only after a successful seal or open, and its exhaustion MUST return `message_limit_reached` with nothing written; no member MUST read or set it. Contexts MUST be move-only, refuse every call with `invalid_state` when moved from, and wipe their key, base nonce and exporter secret on destruction and move.

#### Scenario: The last message
- **WHEN** a sender context whose sequence number the test seam set to `2^64 - 2` seals twice
- **THEN** the first seals and the second returns `message_limit_reached`, its output untouched

#### Scenario: A context cannot be copied
- **WHEN** a program copies a `sender_context`
- **THEN** compilation stops

### Requirement: HPKE: the export-only cipher only exports
For a suite whose cipher is `cipher::export_only`, `seal` and `open` SHALL NOT exist, single-shot or on a context, and the key schedule SHALL NOT compute its key and base nonce; `begin_sending`, `begin_receiving` and `export_secret` SHALL work, with 0xFFFF in the suite identifier.

#### Scenario: Sealing with an export-only suite
- **WHEN** a program calls `seal` on an export-only suite or on its sender context
- **THEN** compilation stops with a message saying an export-only suite only exports

### Requirement: HPKE: no caps on variable-length inputs
`application_info`, `associated_data`, the pre-shared key and its id, an export's `purpose` and a seed SHALL be accepted at any length a `std::span` holds, passed as pieces to webcpp::hash's HKDF with no copy and no allocation; an export length MUST be from 1 to `255 * hash_size`.

#### Scenario: A Welcome-sized context
- **WHEN** a program seals and opens with an `application_info` of 64 KiB and exports with a purpose of 64 KiB under a counting `operator new`
- **THEN** both succeed, nothing is allocated, and the key schedule's values equal those computed by webcpp::hash's HKDF on the concatenated labeled inputs

### Requirement: HPKE: minimum lengths
A pre-shared key shorter than 32 bytes MUST be refused with `invalid_key_size`, an empty pre-shared key id with `invalid_input_size`, and a seed shorter than the key encapsulation's `secret_key_size` (32 bytes for both key encapsulations) with `invalid_input_size`.

#### Scenario: A short seed
- **WHEN** a program calls `x25519_hkdf_sha256::derive_from_seed` with a 31-byte seed
- **THEN** it returns `invalid_input_size`

### Requirement: HPKE: derive_from_seed
Each key encapsulation SHALL offer `derive_from_seed<Backend>(seed)`, and the suite `derive_from_seed(seed)` on its backend, RFC 9180's `DeriveKeyPair`, returning `result` of the curve's typed key pair: for X25519 the secret is `LabeledExpand(dkp_prk, "sk", "", 32)`, kept unclamped; for P-256 the first of 256 candidates that is a valid scalar, `invalid_secret_key` when none is. `from_secret(key_pair.secret())` MUST give the same key pair.

#### Scenario: The vectors' unclamped X25519 keys
- **WHEN** `x25519_hkdf_sha256::derive_from_seed(ikmR)` runs on each CFRG entry of KEM 0x0020
- **THEN** its public key is `pkRm`, its `secret()` is `skRm` byte for byte, and the clamped forms of both are equal

#### Scenario: Marmot's recovery key
- **WHEN** Marmot's recovery-key vector's entropy goes through HKDF-SHA256 with its salt and info, and the result through `x25519_hkdf_sha256::derive_from_seed`
- **THEN** the key pair is the one Marmot's document derives

### Requirement: HPKE: the four forms
Every operation that calls a backend (`begin_sending`, `begin_receiving`, the single-shot and the context's `seal` and `open`, `derive_from_seed`) SHALL have four forms, the member, the free function in `hpke`, and the asynchronous member and free function defined in `async.hpp`, completing through `asio::post` on a native backend; `export_secret`, which calls no backend, SHALL be synchronous, member and free.

#### Scenario: One coroutine
- **WHEN** a coroutine awaits `hpke::async_begin_sending<Suite>(executor, recipient_public_key, application_info, use_awaitable)` and then `sender.async_seal(executor, associated_data, plaintext, ciphertext, use_awaitable)` on libsodium
- **THEN** it gets the ciphertext the synchronous calls give for the same ephemeral seed, and the completion was not called inline

### Requirement: HPKE: crypto's conventions
On a backend whose `detail::asynchronous_backend_v` is true the asynchronous forms MUST stop the build with a message saying WebCrypto has no HPKE. Every function MUST be `noexcept`, return `result`, hold the timing guard first, and allocate nothing on the C++ heap; every intermediate secret MUST be wiped.

#### Scenario: The browser stand-in
- **WHEN** a program calls `hpke::async_begin_sending` on the stand-in browser backend
- **THEN** compilation stops with the message saying WebCrypto has no HPKE

### Requirement: HPKE: interoperability tests
The tests SHALL run every CFRG RFC 9180 vector (cfrg/draft-irtf-cfrg-hpke at 5f503c5) whose key encapsulation is 0x0010 or 0x0020 and key derivation 0x0001 or 0x0003, in all four modes, every encryption and export, on every target; and SHALL cross-check with OpenSSL's `OSSL_HPKE_*` in both directions within OpenSSL's limits (application info up to 1024 bytes; pre-shared key, id and export purpose of 32 to 66 bytes, the id without a zero byte).

#### Scenario: OpenSSL seals, crypto opens
- **WHEN** OpenSSL seals to a recipient key pair made by crypto's `derive_from_seed`, in auth_psk mode, with a 1024-byte info
- **THEN** crypto's `begin_receiving` with the same pre-shared key and the sender's public key opens it, and both sides export the same secret

### Requirement: Errors: the value of HPKE
The category SHALL add the fixed value 21 `message_limit_reached` (a context has sealed or opened as many messages as its nonce allows), never reused, with its message.

#### Scenario: The value
- **WHEN** `make_error_code(error::message_limit_reached)` is inspected
- **THEN** its category name is `webcpp.crypto` and its value is 21
