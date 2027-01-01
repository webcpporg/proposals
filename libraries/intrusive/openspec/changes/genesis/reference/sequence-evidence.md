# Ordered reductions and proof evidence

This candidate is a local reference implementation. The matrix
`sequence-coverage.csv` maps 20 BTC and 20 BT2 scenarios plus seven
cross-family checks to named tests. Each row describes an assertion in a
unit executable or the offline interoperability driver. Rows, inputs,
executables and build configurations are distinct counts.

## Reproducing the fixtures

Use one checkout per project from `sequence-sources.csv`, at the indicated
revision, directly under the fixture root with the directory name in
`project`. For example, the Bitcoin checkout needs
`bitcoin/src/test/data/blockfilters.json`. The script checks SHA-256 before
executing the independent FileHasher script or decoding external files.
The four CT directory checksums cover the concatenated original bytes of
all matching JSON files sorted by path, including nested directories.
The source comparison used the corresponding pinned Bitcoin Core Merkle
implementation, BEP 52 hash request and hashes sections, libtorrent Merkle
tests, transparency-dev proof verifier and RFC 9162 section 2.1.

Use Python 3 and an OpenSSL command-line installation supporting ChaCha20
for fixture preparation. The normal test and example targets never download
or execute external code. No third-party generator or raw dataset is bundled.
The historical Bitcoin benchmark uses consecutive deterministic 32-byte
slices with the reference's zero key and IV. The C++ client only receives
precomputed txids in this benchmark and compares against the 9,001-leaf
anchor, reversed once from Core display order.

From this reference's `source` directory with `WEB_CPP`, `BOOST_INCLUDE`,
`FIXTURES` and a temporary `OUT` directory set, run

```sh
g++ -std=c++23 -O1 -Wall -Wextra -Werror -fno-exceptions \
  -Iinclude -isystem "$BOOST_INCLUDE" -I"$WEB_CPP/libs/hash/include" \
  -I"$WEB_CPP/libs/config/include" -I"$WEB_CPP/libs/secure/include" \
  test/interop/sequence.cpp "$WEB_CPP/tools/throw_exception.cpp" -o "$OUT/sequence"
python3 -B test/interop/sequence.py "$FIXTURES" "$OUT/sequence"
```

The C++ driver has to return a success marker for every record in order.
Python rejects a nonzero exit, a missing marker and extra output.

| Source | C++ records | What the checks cover |
|---|---:|---|
| Bitcoin Core testnet | 10 | Python separates stripped and wire encodings, hashes them and checks each block header. C++ hashes both inputs independently, then compares the root against raw header bytes and checks the two coinbase commitments at heights 926485 and 1263442. |
| Bitcoin Core benchmark | 1 | 9,001 deterministic txids and full double SHA-256 root. |
| bitcoinjs-lib | 13 | Six upstream scenarios expanded into 13 ordered reductions, including mutations at three levels, real adjacent siblings and repeated expansions of one list. Python computes the independent anchors. |
| BEP 52 FileHasher | 36 | Nine file lengths times four piece sizes. C++ generates the deterministic bytes, writes the last short block and checks every published byte as well as each root. |
| libtorrent and anacrolix | 11 | Eight plus three torrent files. Missing piece layers remain incomplete, malformed metadata is rejected, full layers are recombined against their pieces roots. |
| transparency-dev prefix | 98 | 6 positive and 92 negative. Equal nonempty sizes compare opaque anchors and require an empty path. The profile rejects a zero prefix even though the generic empty-prefix convention is vacuous. |
| transparency-dev inclusion | 98 | 6 positive and 92 negative. A single log leaf is an aligned interval of length one. |
| transparency-dev subtree inclusion | 204 | 12 positive and 192 negative. Validate the enclosing interval, then rebase the singleton to its origin. |
| transparency-dev subtree consistency | 285 | 19 positive and 266 negative. Verify offset and size constraints, authenticated empty subtrees and both nonempty anchors. |
| **Total** | **756** | All records in these groups ran. The witness checks are part of the ten block records. |

The adapter rejects malformed encodings and profile-level violations before
a generic call when needed. In particular, an empty subtree does not determine
the parent root. The empty-subtree verifier checks only its prescribed empty
digest, bounds and absence of siblings. These are fixture-level checks, not
claims of protocol-wide conformance.

## RED, fixes and regression

The GCC 14.2 native probe resolved successive `boost::intrusive::size_type`
options to the final unsigned type and bound a span over 16 optional txids
with exceptions off. This characterized the existing option pack.
Each invocation of `g++ -std=c++23 -fsyntax-only test/NAME.cpp` with the include
paths above failed first on the absent public header for `frontier`,
`sequence`, `sequence_bitcoin`, `sequence_bittorrent`, `consistency`
and `multiproof`. That covers the missing interface only.

* The original CT host driver rejected row 138. It treated an opaque
  equal-size anchor as a malformed SHA-256 digest. The adapter now handles
  opaque equality, with a permanent check in `consistency.cpp`.
* The offset extension initially lacked `log_interval`. After adding
  the interface, `subtrees` and the existing `prefixes` failed 8,226
  checks. The split loop had compared a shrinking local size to the
  original length. Comparing both absolute endpoints fixed it. An
  overlapping WASIp2 build compiled the failing revision. Fresh focused
  B2 debug and release runs each passed `consistency` and
  `consistency_no_exceptions` via the project's WASIp2 launcher and
  official XML report. These are focused runs only.
* `multiproof.cpp::conflicting_statements` exposed an invalid union of
  two individually accepted proofs with contradictory cross-partition
  statements under a non-injective arithmetic test operation. Its
  `combined.error() == error::conflict` assertion failed before the fix.
  The merge rechecks each previous sibling against the expanded union
  and verifies the resulting root. The regression passed with exceptions off.

Native GCC tests include 8,646 ordered prefix pairs with sizes through 130,
all aligned and misaligned subintervals through size 33, 255 nonempty
subsets of eight txids, guard records, injected errors, ordered projection,
heterogeneous input sentinels and counters through 255. The frontier
property seed is 0x192f217d. The three examples were run and compared to
their expected files. Sanitizer runs used GCC with `-O1 -fno-omit-frame-pointer
-fsanitize=address,undefined -fno-sanitize-recover=all` and
`ASAN_OPTIONS=detect_leaks=1`. Results are in `sequence-tests.log`.

## Bounds review

The counter checks the full-width limit before increment. The maximum
leaf count for fewer slots is computed by shifting only below the bit width.
Odd-width reduction uses the quotient plus remainder. A range's height
must fit in a word before constructing the power of two. Its length never
exceeds half the unsigned range and there are fewer than one word's bit
count of extra siblings. The computation checks the start against width
minus length. Prefix splits preserve the original right endpoint or
decrease it. Alignment checks use zero counts and bit widths without
rounding a near-limit value up to an unrepresentable power of two.

Multiproof traversal descends at most one word's bit width and validates
positions before folding. A valid disjoint cover never has more records
than leaves. Replacements and retained positions are looked up only in a
validated union that includes those positions. All proof destinations and
mutable scratch must be disjoint from input and each other. This is a
caller precondition, not a dynamic overlap check. Frontier slots require
exclusive access. No external slot inspection validator is exposed.

## Native comparison

Compile `bench/sequence.cpp` in release mode with `-O3 -DNDEBUG` and the
same include paths. Run without arguments for correctness or with
`--measure` for CSV. Both paths generate a little-endian 64-bit ordinal
starting at one, padded to 32 bytes, within the timed region. Both use the
same BEP 52 SHA-256 pair and recursively derived padding. The level-wise
oracle allocates its row before the timer. The frontier borrows 21 slots.
Each size is checked before warmup and on every iteration. The CSV includes
raw samples, minimum, median, nearest-rank p95, maximum and throughput of
precommitted input bytes. With five samples above 10,000 leaves, p95 is
the maximum. Workspace covers the row payload or the slot array and
frontier handle. Exclude allocator overhead, backend state and runtime
memory from these figures.

## Independent compiler run

The local WASI SDK Clang had no native x86 target. The unwrapped Clang
24.0.0git from the Emscripten SDK supports native x86-64. Replacing g++
with that compiler and `--target=x86_64-linux-gnu --sysroot=/
--gcc-toolchain=/usr`, removing `-fno-exceptions` and the throw shim,
and retaining `-O1` produced the same 756 successful interoperability
records. This native Clang run does not represent a WebAssembly result.
