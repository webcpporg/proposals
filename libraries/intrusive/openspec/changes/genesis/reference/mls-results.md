# Public MLS fixture checks

The [coverage map](core-coverage.csv) separates 20 MLS scenarios from the number of input records.
The [Python reader](source/test/interop/mls.py) pins six fixture files by revision and SHA-256.
The [C++ driver](source/test/interop/mls.cpp) uses the example profile and intrusive geometry and
fold. The reader checks eight malformed inputs before passing valid records to the driver.

## Reproduction

From the reference directory run the following commands with paths to the WebCPP checkout,
Boost include directory, local corpus root and two separate build directories.

```sh
python3 -B run_profiles.py "$WEB_CPP" "$BOOST_INCLUDE" "$FIXTURES" "$OUTPUT" --cxx g++
python3 -B run_profiles.py "$WEB_CPP" "$BOOST_INCLUDE" "$FIXTURES" "$OUTPUT_NO" --cxx g++ --no-exceptions
```

The runner includes the other three profiles. The isolated MLS rerun used its GCC command with
`-std=c++23 -O2 -Wall -Wextra -Werror` and the same include directories. The second invocation
added `-fno-exceptions` and `tools/throw_exception.cpp`. Each binary was checked with
`python3 -B source/test/interop/mls.py "$BINARY" "$FIXTURES/mls"`. The local native GCC 14.2.0
and Boost 1.93.0 runs both returned zero and printed the following summary.

```text
Verified 128 public MLS records
Verified 131 wire encodings including 13 updated trees and 14 parent hashes
Verified seven occupied parent edits and seven batched cache updates
2036 positions, 3178 hashes and resolutions, 219 blank SHA-256 leaves
```

| Check | Input and observation |
|---|---|
| MLS-001 and MLS-002 | Ten WG shapes. The adapter uses distinct leaf and node index types at its boundary. The shared geometry continues to expose numeric positions. |
| MLS-003 through MLS-014 | 98 WG validation records, 7 mls-rs root records, unit controls for lengths and blanks, and the paired path filter. The 3,178 positional hashes and 3,178 ordered resolutions are separate comparisons. |
| MLS-015 through MLS-017 | Five WG changes comprising two Add, one Update and two Remove, seven mls-rs modifications and one extra Python Update. Each change contributes two wire comparisons. |
| MLS-018 | Editing the unmerged list of occupied node 11 changes its digest and that of root 7 only. The full and cached tables match across suites 1 through 7. |
| MLS-019 | Seven independent Figure 21 reconstructions and seven reverse-orientation hashes compared with parent hashes carried in WG public nodes. |
| MLS-020 | Seven two-path edits. A separate instrumented fold hashes positions 0, 1, 3, 4, 5 and 7 once each. Shared ancestors 3 and 7 are counted directly. The normal cached client, full rebuild and counted fold agree on every position. |

## Failure controls and interpretation

The first wire assertion against the preceding binary reported `serialized 0 of 131 extensions`.
After adding serialization the next assertion reported `original sibling parent hash mismatch`.
The original assumption that the stored left child link represented the latest update was
wrong. The public WG examples carry the live link in the right child. RFC 9420 section 7.9
allows a parent hash stored on the opposite side to refer to an earlier update.

In the seven validation trees with the Figure 21 geometry, W is position 7 and Y is 11.
For the hash of W with copath child Y, C++ blanks leaf index 5 in a copy and removes that
index from every parent list. It recomputes the original sibling hash and calls the ordinary
parent hash adapter. Python independently builds the fixed right subtree from the public
bodies with `hashlib`. In the other direction C++ uses the left sibling and checks against
Y's stored field. After these checks the driver rejected the missing parent-edit control
until the explicit edit and counted batch were implemented.

For a change the C++ driver reads the original state and proposal, computes both updated
hash tables and emits the updated extension before reading the expected posterior nodes.
Python keeps the original extension bytes outside this computation. C++ reuses serialized
public node bodies, reconstructs the optional flags and node discriminants, omits trailing
blanks and writes the canonical enclosing V length. All 98 + 7 + 26 encodings agree exactly.
The seven mls-rs modification records omit independent hash anchors. For them the independent
oracle is the expected wire state, supplemented by warm versus full C++ comparisons.

These checks exercise public tree structure and commitment calculations. The fixture reader
does not implement a general MLS decoder. Complete group validation, signature verification,
key handling and a portable C++ wire parser remain outside this adapter. The batched blank
edits isolate hash-cache behavior and do not assert validity of group operations. The
full fixture runs reported here are native only.
