## Why

Bitcoin's addresses, WIF private keys and BIP-32 extended keys are Base58Check: the base58 of a
payload followed by the first 4 bytes of the payload's double SHA-256. webcpp::codecs gives base58
as `codecs::formats::basic_base58<MaximumBytes, Alphabet, Checksum>` and knows no hash: by its
owner's decisions 7, 25 and 26 (2026-11-24 and 2026-11-26) the checksum is a policy type a library
outside codecs registers, codecs depends on config and secure alone, and the double SHA-256
checksum and `base58_with_checksum` belong to webcpp::hash. crypto's `formats` change runs this
change first in its stream (crypto's design D14 and R31).

## What Changes

- **`hash::checksums::double_sha256`**, in `<webcpp/hash/checksums.hpp>` on hash's base target: a
  checksum of codecs' concept `base58_checksum` (`static constexpr std::size_t size = 4` and
  `static void compute(std::span<std::uint8_t const> payload, std::span<std::uint8_t, 4> out)
  noexcept`), the first 4 bytes of SHA-256(SHA-256(payload)), over Boost.Hash2's `sha2_256`,
  constant time, the guard held and its digests wiped.
- **`hash::formats::base58_with_checksum`**, in `<webcpp/hash/base58_with_checksum.hpp>`:
  `codecs::formats::basic_base58<100, codecs::formats::bitcoin_alphabet, checksums::double_sha256>`,
  what Bitcoin calls Base58Check, with its type `base58_with_checksum_t`; every codecs operation,
  token and `over` work with it, public and secret.
- **A target `/webcpp/hash//base58_with_checksum`**, hash's base and codecs, the only part of hash
  that depends on codecs.
- **Tests** on Bitcoin Core's `key_io_valid.json` (addresses and WIF keys), the Bitcoin wiki's
  address example, a changed character as `checksum_mismatch`; the secret path's constant time
  on crypto's constant-time lane and a fuzz target in crypto's fuzz lane (hash has neither lane);
  **the page** in the guide's cryptocurrencies use case and the digests chapter.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `hash`: Base58Check registered into webcpp::codecs, over a double SHA-256 checksum.

## Impact

- **Kind:** a wrapper (`"port-of": null`), as hash's genesis.
- **Breaking:** no; additive.
- **Implementation:** webcpporg/hash (`include/webcpp/hash/checksums.hpp`,
  `include/webcpp/hash/base58_with_checksum.hpp`, `build.jam`, `meta/`, tests, the
  page), the superproject (`third_party/Jamfile`'s test-data target `bitcoin_base58_vectors` gains
  `key_io_valid.json` as a dependency, the guidelines' table row, the gitlink). The tasks are crypto's `formats` plan's Tasks H1 and H2
  (`reference/plan.md` here holds them).
- **Status:** decided by the owner through codecs' decisions 7, 25 and 26 (2026-11-24 and
  2026-11-26); accepted with `reference/plan.md`.
