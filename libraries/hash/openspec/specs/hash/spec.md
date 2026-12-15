# hash Specification

## Purpose

Hash provides an optional Bitcoin Core backend for digests, MACs and HKDF. Its MuHash3072
accumulator lets applications combine multiset hashes across independent partitions.

## Requirements

### Requirement: Explicit bitcoin_crypto provider

Hash SHALL expose `webcpp::hash::backends::bitcoin_crypto` through
`<webcpp/hash/backends/bitcoin_crypto.hpp>` on supported builds. Choosing this backend MUST
preserve the existing algorithm aliases, default selections, public result types and errors.
The capability table and `backend_has_v` MUST agree for the supported operations. The base
Hash target MUST remain independent of the Bitcoin checkout.

#### Scenario: Existing application

- **WHEN** a program calls `digest_of<digests::sha2_256>` without selecting the new target
- **THEN** the existing default provider computes the digest without a Bitcoin dependency

#### Scenario: Explicit request without a target

- **WHEN** an application includes the optional backend header without its B2 dependency
- **THEN** compilation fails with a diagnostic naming `/webcpp/hash//bitcoin_crypto`

#### Scenario: Unsupported cells

- **WHEN** a program inspects capabilities for SHA-384, Keccak-256, extended SipHash or PBKDF2 on this backend
- **THEN** every query is false and no request silently selects another provider

### Requirement: Single and incremental digests

The provider SHALL support `digests::sha1`, `sha2_256`, `sha2_512`, `sha3_256` and
`ripemd_160` through both `digest_of` and `hasher`. The exact output sizes MUST be 20, 32, 64,
32 and 20 bytes respectively. Digest bytes MUST be in the standard order with no Bitcoin
display conversion, truncation or implicit rehash. Input may be empty or unaligned. A successful
finish MUST consume the state. A move MUST transfer the partial hash and invalidate the source.
The adapter MUST check cumulative lengths before an upstream length counter would wrap.

#### Scenario: Fragmented digest

- **WHEN** a caller feeds an unaligned message across a compression boundary with an empty update in between
- **THEN** the resulting digest equals the one-shot answer and Boost.Hash2 for the same bytes

#### Scenario: Invalid output and retry

- **WHEN** a caller tries to finish into a buffer one byte too short and then retries at the exact size
- **THEN** the first call preserves the buffer and state with `invalid_output_size`, the retry succeeds and another finish returns `invalid_state`

#### Scenario: Move and length boundary

- **WHEN** a caller moves a SHA-256 hasher and updates the moved-from object
- **THEN** the source returns `invalid_state` and the destination retains the prior bytes and length accounting

#### Scenario: Length overflow

- **WHEN** a SHA-2 engine at the provider's maximum supported byte count receives one further byte
- **THEN** the update returns `input_too_long` before passing the input to the compression implementation

### Requirement: HMAC and SipHash

The provider SHALL implement `macs::hmac<digests::sha2_256>`,
`macs::hmac<digests::sha2_512>` and `macs::siphash_2_4` through `mac`. HMAC MUST accept empty
keys, messages and keys longer than one compression block. A requested HMAC prefix MUST
contain between 10 bytes and the full digest length, inclusive. SipHash MUST accept exactly
16 key bytes, load two little-endian words and produce exactly 8 little-endian result bytes.

#### Scenario: HMAC tag lengths

- **WHEN** the caller asks for 10 bytes of an RFC 4231 test case and then for 9 bytes
- **THEN** the first tag is the leftmost 10 bytes of the full result and the second call refuses the size without writing

#### Scenario: SipHash byte order

- **WHEN** the key is the byte sequence 00 through 0f and the message is empty
- **THEN** the tag is `310e0edd47db6f72` in byte order

#### Scenario: Invalid SipHash key

- **WHEN** the caller requests an eight-byte tag with a fifteen-byte key
- **THEN** the call reports `invalid_key_size` without changing the output

### Requirement: HKDF over both HMACs

The backend SHALL provide `hkdf_extract`, `hkdf_expand` and `hkdf` over `hmac_sha2_256` and
`hmac_sha2_512` for both single spans and `byte_pieces`. The engines MUST implement RFC 5869
with successive HMAC updates, without concatenating input pieces or imposing the upstream
fixed-output helper's restrictions. A PRK for expansion MUST have exactly the digest length.
The output MUST contain at least one byte and at most 255 times the digest size in bytes.
A partial final block is allowed. The existing 32,768-byte info limit applies only to single-buffer calls.

#### Scenario: Fragment boundaries

- **WHEN** RFC 5869 case A.1 is supplied as pieces containing empty spans
- **THEN** separate Extract and Expand and a combined call all yield the specified 42 bytes

#### Scenario: Large application info

- **WHEN** 32,769 bytes of info are supplied first as one span and then as pieces
- **THEN** the single span is refused with `input_too_long` and the pieces give the Hash2 result

#### Scenario: Counter limit

- **WHEN** an application requests 8,160 bytes for SHA-256 or 16,320 for SHA-512 and then one more byte
- **THEN** the first call agrees with Hash2 and the second reports `invalid_output_size` without writing

### Requirement: State lifetime and sensitive intermediates

The provider MUST respect the public guard ordering and failure semantics. Each keyed public
entry MUST execute its Hash timing guard, including on a rejected request. Unkeyed hashes MUST
keep their current guard policy. The adapter MUST use `secure::erase_secret` to erase owned
hash and HMAC states, temporary full tags, internal PRKs and expansion blocks when finished or
abandoned. Caller-owned returned values MUST remain intact. Documentation SHALL distinguish
these guarantees from the treatment of upstream temporaries.

#### Scenario: Wipes on a truncated MAC

- **WHEN** a valid short HMAC is returned under wipe instrumentation
- **THEN** the state and full temporary tag are zero at the wipe hook and the caller retains the prefix

#### Scenario: Failure after work begins

- **WHEN** provider initialization fails during a one-shot operation after the public guards passed
- **THEN** the operation reports a backend error, wipes adapter-owned state and clears the caller's output

### Requirement: One dependency and one SHA dispatch owner

The superproject SHALL provide `/webcpp/third_party//bitcoin_crypto` from its existing
`third_party/libs/bitcoin` pin and expose the optional Hash target. Static linkage MUST be the
default. The application MUST select one source of the Core crypto objects and one initializer
of their CPU dispatch. A combined build MUST use the matching kernel's initialization path.
A shared native configuration, if offered, MUST resolve both consumers through one provider.
The project MUST diagnose incompatible pins, profiles or missing dependencies. Enabling a hash
MUST NOT cause an unrelated AES implementation to be linked.

#### Scenario: Hash alone

- **WHEN** the application selects only Bitcoin SHA-256 through Hash
- **THEN** it runs with no kernel archive, exports no kernel dependency and retains no other unused digest engines in the static link

#### Scenario: Hash with the kernel

- **WHEN** a program creates a kernel context and calls the provider from multiple threads
- **THEN** its link map contains one copy of each selected primitive, the adapter uses the kernel's dispatch guard and all digests agree

#### Scenario: Optional shared deployment

- **WHEN** an application consumes the combined shared provider
- **THEN** the client links no second crypto archive and the provider hides the upstream C++ symbols

### Requirement: Composable multiset accumulator

Hash SHALL offer `accumulators::muhash3072` separately from streaming digests. Each insert or
remove operation MUST consume exactly one item, including an empty byte string. Addition SHALL
combine partitions, subtraction SHALL remove their contributions and a const snapshot SHALL
return the 32 raw output bytes while preserving the state. The object MUST use the provider's
single SHA-256 initializer and report initialization failure through a result.

#### Scenario: Parallel partitions

- **WHEN** a program combines independent partial accumulators with `std::reduce` and the identity
- **THEN** the resulting digest agrees with inserting the same items in a single accumulator

#### Scenario: Multiplicity and cancellation

- **WHEN** an item is removed before it is first inserted and then inserted once
- **THEN** the two contributions cancel without a membership test
- **AND** repeated snapshots leave the accumulator usable
