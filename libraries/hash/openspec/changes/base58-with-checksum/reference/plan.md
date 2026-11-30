# hash base58-with-checksum Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** webcpp::hash's double SHA-256 checksum and Base58Check registered into webcpp::codecs
as `hash::formats::base58_with_checksum`.

**Architecture:** two tasks, the first of crypto's `formats` stream (crypto's plan,
`libraries/crypto/openspec/changes/formats/reference/plan.md`, names them H1 and H2 and owns the
preflight, the paths, the commands, the lint step, the lanes rule and the delivery). H1 writes the
checksum on hash's base target and the format on its own target; H2 writes the page and the
superproject's registration.

**Tech Stack:** as crypto's plan; Boost.Hash2's `sha2_256`; codecs' `basic_base58` (merged).

**Spec:** this change, `libraries/hash/openspec/changes/base58-with-checksum/` (`design.md` D1 to
D4, `specs/hash/spec.md`), and codecs' design, owner decisions 25 and 26.

## Global Constraints

Crypto's plan's Global Constraints, with `hash:` commit subjects; and:
- Names, verbatim: `webcpp::hash::checksums::double_sha256` in `<webcpp/hash/checksums.hpp>`;
  `webcpp::hash::formats::base58_with_checksum_t` and `base58_with_checksum` in
  `<webcpp/hash/base58_with_checksum.hpp>`; target `/webcpp/hash//base58_with_checksum`.
- Only `base58_with_checksum.hpp` includes a codecs header (an include boundary).
- Every test runs with exceptions on and off (`hash-run`).

## Review Focus

1. **A WIF key decoded publicly.** `codecs::decode(hash::formats::base58_with_checksum, wif)`
   with no secret token gives a public `std::vector`: expected, as codecs documents; the page says
   to decode a WIF key with `codecs::tokens::secret`. H2's page example and H1's test show both.
2. **A text past the bound.** A base58 text whose payload would exceed 100 bytes: expected
   `codecs::error::input_too_long` before any checksum is computed. H1 pins it.
3. **Leading zero bytes.** A payload of 0x00 0x00 then 19 bytes (an address of version 0 whose
   hash starts with 0): expected `11...`, two leading `1`s, and the round trip. H1 pins it.
4. **The checksum on the secret path.** The secret decode of a mismatching text: expected
   `checksum_mismatch` and the scratch wiped. H1 pins it with secure's wipe record; crypto's
   Task 5 adds its constant-time path.
5. **Empty payload.** Encode of no bytes: expected the base58 of the 4 checksum bytes `5df6e0e2`
   (`3QJmnh`), and its decode the empty payload. H1 pins it.

---

### Task H1: The checksum and the format

Model tier: standard. Covers tasks.md 1.1 and 1.2; D1, D2, D3, D4's tests.

**Files:**
- Create (libs/hash): `include/webcpp/hash/checksums.hpp`,
  `include/webcpp/hash/base58_with_checksum.hpp`, `test/checksums_test.cpp`,
  `test/base58_with_checksum_test.cpp`. (The constant-time path and the fuzz target are in crypto's
  lanes, crypto's Task 5; hash has neither lane: hash's design D4.)
- Modify: `build.jam`, `meta/include-boundaries.json`, `meta/libraries.json` (codecs among the
  dependencies of the new target), `test/Jamfile`, `AGENTS.md`.
- Modify (superproject): `third_party/Jamfile`'s `bitcoin_base58_vectors` gains
  `<dependency>libs/bitcoin/src/test/data/key_io_valid.json` and its comment names hash's use.

**Interfaces:**
- Produces (design D1, D2 and D3, verbatim):

```cpp
// <webcpp/hash/checksums.hpp>: <webcpp/hash/config.hpp>, <boost/hash2/sha2.hpp>,
// <webcpp/secure/erase_secret.hpp>, <webcpp/secure/timing_guard.hpp>; no codecs header.
namespace webcpp::hash::checksums {
struct double_sha256 {
    static constexpr std::size_t size = 4;
    static void compute(std::span<std::uint8_t const> payload, std::span<std::uint8_t, size> out) noexcept;
};
}
// <webcpp/hash/base58_with_checksum.hpp>: <webcpp/codecs.hpp>, <webcpp/codecs/base58.hpp>, checksums.hpp.
namespace webcpp::hash::formats {
using base58_with_checksum_t =
    codecs::formats::basic_base58<100, codecs::formats::bitcoin_alphabet, checksums::double_sha256>;
inline constexpr base58_with_checksum_t base58_with_checksum{};
}
```

```jam
# build.jam, after the hash alias
alias base58_with_checksum : : : : <library>hash <library>/webcpp/codecs//codecs ;
```

- [ ] **Step 1: Write the failing tests.**
  - `checksums_test.cpp`: `compute({})` writes `5d f6 e0 e2`;
    `compute(00f54a5851e9372b87810a8e60cdd2e7cfd80b6e31)` writes `c7 f1 8f e8`;
    `compute("hello")` writes `95 95 c9 df`; `static_assert(codecs::formats::base58_checksum<hash::checksums::double_sha256>)`
    in a second translation unit that includes codecs (the first includes only `checksums.hpp`,
    proving it needs no codecs); the counting `operator new` sees none; secure's seam sees the
    guard entered; secure's wipe record sees the two digests erased.
  - `base58_with_checksum_test.cpp` (requirement `<library>/webcpp/third_party//bitcoin_base58_vectors`,
    reading `WEBCPP_TEST_BITCOIN_BASE58_VECTORS "/key_io_valid.json"` with Boost.JSON): for every
    entry whose string does not start with `bc1`, `tb1` or `bcrt1`, the payload built as design D4
    says (P2PKH `76a914<h>88ac`: 0x00 on `main`, 0x6f on `test`, `signet` and `regtest`; P2SH
    `a914<h>87`: 0x05, 0xc4; a WIF key: 0x80, 0xef, the key, 0x01 when `isCompressed`) encodes to
    the entry's string and the string decodes to the payload (22 addresses, 16 keys; the test
    asserts both counts); each WIF key also through `codecs::tokens::secret`, its result a
    `codecs::secret_bytes` equal to the payload; `1PMycacnJaSqwwJqjawXBErnLsZ7RkXUAs` from
    `00f54a...6e31`; every single-character change of it `codecs::error::checksum_mismatch`, also
    on the secret path, with the scratch wiped (Review Focus 4); `111` `invalid_length`; a payload
    of 101 bytes `input_too_long` before `compute` is called (a counting checksum type of the
    test's own, in the same `basic_base58<100, ...>` shape, shows zero calls; Review Focus 2);
    `0000` then 19 bytes round trips with two leading `1`s (Review Focus 3); the empty payload
    (Review Focus 5); `0` in a text `invalid_character`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/hash/test//checksums`:
  `<webcpp/hash/checksums.hpp>` not found.
- [ ] **Step 3: Implement** the two headers (design D1, D2), the target, the boundary.
- [ ] **Step 4: Run.** The five local lanes over `libs/hash/test`;
  `python3 tools/test/third_party_test.py`; `python3 tools/test/hash_jamfiles_test.py`; MSVC 14.3 and 14.5 x64 debug over the two tests; arm64 14.5 over
  `libs/hash/test//checksums` (a new guarded function). Expected: pass.
- [ ] **Step 5: Commit, lint.** hash: `hash: the double SHA-256 checksum and base58_with_checksum, Base58Check registered into codecs`; superproject: `third_party: Bitcoin Core's key_io vectors, test data of hash's Base58Check`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 over the checksum's test.

### Task H2: The page and the registration

Model tier: fast. Covers tasks.md 2.1.

**Files:** modify (libs/hash) `doc/use-cases/cryptocurrencies.adoc` (a WIF key read into a secret
result, an address written; an example `example/base58_with_checksum.cpp` with its `.expected`,
built in every lane), `doc/digests.adoc` (the checksum), `doc/jamfile.adoc` (the target),
`doc/guide.json` or `doc/capabilities.json` if the page's tables list headers, the changelog's
source entry as hash's `AGENTS.md` names it, `example/Jamfile`. Superproject:
`CODING-GUIDELINES.md` chapter 10's table (the row `bitcoin_base58_vectors` names hash too).

- [ ] **Step 1:** write `example/base58_with_checksum.cpp` and its `.expected` (the wiki's address
  and a key_io WIF key, its decode's size); run it on native clang, expect the missing target to
  fail, then pass after `example/Jamfile`.
- [ ] **Step 2:** the pages; `B2 libs/hash/doc doc`; `python3 tools/test/hash_doc_tables_test.py`;
  the five local lanes over `libs/hash/example`. Expected: pass.
- [ ] **Step 3: Commit, lint.** hash: `hash: the page of base58_with_checksum and its example`; superproject: `guidelines: hash reads Bitcoin Core's key_io vectors`. Lint step.

**Lanes:** the five local lanes over the example, the doc build.

The delivery is crypto's plan's Task 14 (hash's pull request first).
