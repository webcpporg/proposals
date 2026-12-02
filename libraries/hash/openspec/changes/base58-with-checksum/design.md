## Context

webcpp::codecs (`libraries/codecs/openspec/changes/genesis/`) gives base58 as
`codecs::formats::basic_base58<MaximumBytes, Alphabet, Checksum>`. Its third parameter is a type
of the concept `codecs::formats::base58_checksum`: `codecs::formats::no_checksum`, or a type with
`static constexpr std::size_t size` and
`static void compute(std::span<std::uint8_t const> payload, std::span<std::uint8_t, size> out) noexcept`.
With a checksum, encode appends `compute(payload)`; decode converts, splits the last `size` bytes
off, recomputes the checksum and compares the two with `secure::constant_time_equal` (inside the
engaged guard when the operation is secret), and gives the payload alone;
`codecs::error::checksum_mismatch` on a mismatch, `codecs::error::invalid_length` when fewer
bytes than `size` decode. A secret operation runs codecs' constant-time conversion, and
`compute` then runs on the secret.

webcpp::hash has SHA-256 on every backend (`hash::digest_of<hash::digests::sha2_256>`) and
Boost.Hash2's `sha2_256` (`hash::sha2_256`), header-only and `noexcept`.

## Goals / Non-Goals

**Goals:** Base58Check as a codecs format of hash's, public and secret, with no change to codecs;
the checksum usable alone by a program that builds its own instance (another bound or alphabet).

**Non-goals:** a full double SHA-256 digest tag (`digests::`) or Bitcoin's other hashes (hash160 is
a program's composition of SHA-256 and RIPEMD-160); address or key parsing (versions, networks,
lengths): the format gives the payload, the program reads it; bech32 (codecs has it).

## Owner decisions (binding)

1. **codecs' decision 7 (2026-11-24):** base58check is webcpp::hash's, over double SHA-256, a
   follow-up of hash's; codecs never depends on hash.
2. **codecs' decision 26 (2026-11-26):** the checksum is `basic_base58`'s third parameter; the
   double SHA-256 checksum and `hash::formats::base58_with_checksum`, which is
   `basic_base58<100, bitcoin_alphabet, hash::checksums::double_sha256>` and what Bitcoin calls
   Base58Check, belong to hash's follow-up; `compute` must be constant time, since it runs on
   secrets.
3. **crypto's `formats` stream runs it first** (crypto's design, owner decision 22 and R31).

The standing rules of every library apply (crypto's `formats` design lists them): exceptions, the
spelled-out names, the MSVC essential set, scoped fix rounds, release-only measurements, the guard
on every secret operation.

## Decisions

### D1. The checksum

```cpp
// <webcpp/hash/checksums.hpp>
namespace webcpp::hash::checksums {
struct double_sha256 {
    static constexpr std::size_t size = 4;
    static void compute(std::span<std::uint8_t const> payload, std::span<std::uint8_t, size> out) noexcept;
};
}
```

`compute` hashes with `boost::hash2::sha2_256` twice (`update(payload)`, `result()`, then a second
hasher over the 32 bytes) and copies the first 4 bytes: Boost.Hash2's SHA-256 is a fixed sequence
of 32-bit operations with no branch on the data and no table indexed by it, so it is constant time
when codecs runs it on a secret, on every lane, with no backend and no failure. It holds
`secure::timing_guard` (the guard on every secret operation; nested inside codecs' own) and wipes
both digests and the hashers' states with `secure::erase_secret`. The header includes Boost.Hash2's
SHA-2 header, `<webcpp/hash/config.hpp>` and secure's guard and erase, and no codecs header: it is
on hash's base target, so that a program can build its own `basic_base58` instance with it.

*Changed 2026-12-02, as built (crypto's pre-flight F3):* `checksums.hpp` joins hash's main
`webcpp.headers-alone` list, `<webcpp/hash.hpp>` and the boundary of `meta/include-boundaries.json`
whose headers include no C library's header; `compute`'s parameters and locals take none of the
names of hash's MSVC `user_globals_test`, which reads `hash.hpp` after its globals.

### D2. The format

```cpp
// <webcpp/hash/base58_with_checksum.hpp>
namespace webcpp::hash::formats {
using base58_with_checksum_t =
    codecs::formats::basic_base58<100, codecs::formats::bitcoin_alphabet, checksums::double_sha256>;
inline constexpr base58_with_checksum_t base58_with_checksum{};
}
```

100 bytes of payload is codecs' named instances' bound: a BIP-32 extended key is 78 bytes, a WIF
key 34, an address 21. The header includes `<webcpp/codecs.hpp>`, `<webcpp/codecs/base58.hpp>` and
`checksums.hpp`. Its `name` is codecs' (`"base58"`).

*Changed 2026-12-02, as built:* the header has its own `webcpp.headers-alone` line with codecs, and
stays out of `<webcpp/hash.hpp>`, which must not include codecs (D3). A secret decode of a text of
dynamic size through `codecs::tokens::secret` gives codecs' heap secret result
(`basic_secret_byte_vector`); the in-place secret form, the one a WIF reader wants, is
`codecs::decode<codecs::secret_bytes<100>>(base58_with_checksum, text)` (pre-flight F2). The page
shows the in-place form and names `tokens::secret` as the heap one; both are tested.

### D3. The target and the boundary

`build.jam` gains `alias base58_with_checksum : : : : <library>hash <library>/webcpp/codecs//codecs ;`;
`meta/include-boundaries.json` gains a boundary: every header of `include/` but
`base58_with_checksum.hpp` must not include `webcpp/codecs` (why: "only base58_with_checksum.hpp
depends on codecs, through its own target").

*Changed 2026-12-02, as built (pre-flight F6):* `meta/libraries.json` is unchanged: no library's
holds a dependency field, so hash's dependency on codecs is recorded where the repositories record
one, `build.jam`, `AGENTS.md` and the superproject guidelines' dependency lines.

### D4. Tests and the page

- `checksums_test.cpp`: `compute` of the empty payload (`5df6e0e2`), of
  `00f54a5851e9372b87810a8e60cdd2e7cfd80b6e31` (`c7f18fe8`, the Bitcoin wiki's "Technical
  background of version 1 Bitcoin addresses" example) and of "hello" (`9595c9df`); a counting
  `operator new` sees none; the guard entered (secure's seam).
- `base58_with_checksum_test.cpp`: every base58 entry of Bitcoin Core's `key_io_valid.json` (22
  addresses, 16 WIF keys; the payload built from the entry: P2PKH `76a914<h>88ac` gives version
  0x00 on main and 0x6f on test and regtest, P2SH `a914<h>87` gives 0x05 and 0xc4, a WIF key 0x80
  and 0xef then the key and 0x01 when `isCompressed`), decoded and encoded, public and through
  `codecs::tokens::secret`; `1PMycacnJaSqwwJqjawXBErnLsZ7RkXUAs` from the wiki's payload; every
  single-character change of it `checksum_mismatch`; `111` `invalid_length`; 101 bytes
  `input_too_long`; a text with `0` `invalid_character`.
- The constant-time lane and the fuzz lane are crypto's (hash has neither): crypto's
  `test/constant_time/paths.hpp` gains the secret decode of a 34-byte WIF payload's text and the
  secret encode of a 34-byte secret through `hash::formats::base58_with_checksum`, with a dudect
  case of the decode, and crypto's fuzz lane a target `base58_with_checksum_fuzz.cpp`, in crypto's
  plan's Task 5. Ruling: building a constant-time and a fuzz lane in hash for one header would
  duplicate crypto's harnesses, and crypto already depends on hash - why: one harness per lane in
  the stream - cost if wrong: moving two files into hash when hash gains its own lanes.
- The page: the cryptocurrencies use case shows a WIF key read into a secret result and an
  address written; the digests chapter names the checksum; the Jamfile page names the target.

*Changed 2026-12-02, as built:*

- `key_io_valid.json` at its pin names its chains `main`, `testnet4`, `signet` and `regtest`
  (pre-flight F1): `main` takes 0x00, 0x05 and 0x80, and `testnet4`, `signet` and `regtest` take
  0x6f, 0xc4 and 0xef; the test fails on any other chain name. The counts (22 addresses, 16 WIF
  keys) are unchanged.
- 101 bytes is pinned on both paths codecs refuses with `input_too_long`, each with no call of the
  checksum: a text past the bound's characters (144 `2`s) and a text that converts to 101 bytes of
  payload (105 `1`s); and the encode of 101 bytes (pre-flight F4).
- Each WIF key also decodes through the in-place secret form (D2), its type and bytes asserted, and
  the secret decode of a mismatching text wipes codecs' scratch, which secure's wipe record pins.
- On wasip2, crypto's dudect measures the secret decode and prints it unjudged: under wasmtime it
  shows a timing difference located in codecs' secret base58 conversion, not in `compute` (the
  checksum alone is below the threshold); a codecs follow-up is recorded (crypto's design,
  "Risks").

## Risks / Trade-offs

- [Boost.Hash2's SHA-256 is slower than a C backend's] -> the checksum hashes at most 100 bytes,
  twice; constant time and no failure are worth more here.
- [hash gains a dependency on codecs] -> on one target and one header only, checked by the include
  boundary.

## Migration Plan

Nothing to migrate: additive. Branch `hash/base58-with-checksum` of webcpporg/hash and the
superproject's `crypto/formats` branch; merged first in crypto's `formats` stream.

## Open Questions

None.
