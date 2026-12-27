# MS-SMT research and provenance

The table identifies the public sources inspected for the sparse profile.
The full suite must use local pinned inputs. No third-party implementation
or JSON fixture needs to enter the hash repository. Verify these hashes
before using external data. Counts below describe inputs, never verdicts.

| ID | Repository | Revision | License | Paths |
|---|---|---|---|---|
| MSM-GO | [lightninglabs/taproot-assets](https://github.com/lightninglabs/taproot-assets/tree/3472f9e31d2b5d3c3007b8580582fa7a805c9075/mssmt) | 3472f9e31d2b5d3c3007b8580582fa7a805c9075 | MIT | mssmt/testdata, mssmt/{node,tree,proof,encoding,tree_test,branch_v1_test,branch_v1_tree_test}.go |
| MSM-DRAFT | [Roasbeef/bips](https://github.com/Roasbeef/bips/tree/bd3cdc153beaa901f26ef6504ea89e8f5e00b921/bip-tap-ms-smt) | bd3cdc153beaa901f26ef6504ea89e8f5e00b921 | BSD-2-Clause draft | bip-tap-ms-smt.mediawiki, bip-tap-ms-smt |
| MSM-RB | [azuchi/mssmtrb](https://github.com/azuchi/mssmtrb/tree/06e9b1ec2736ac1d976efed02264712bb3492de5/spec) | 06e9b1ec2736ac1d976efed02264712bb3492de5 | MIT | spec/{mssmt,fixtures}, lib/mssmt/{tree,proof}.rb |
| MSM-RS | [starkware-bitcoin/mssmt-rs](https://github.com/starkware-bitcoin/mssmt-rs/tree/d5f4baafdc660a1a521e5660012e4b4f8bc4dd7c/src/tests/taproot) | d5f4baafdc660a1a521e5660012e4b4f8bc4dd7c (0.0.7) | MIT per Cargo.toml | src/tests/taproot/{mod.rs,testdata} |
| MSM-HS | [jtobin/mssmt](https://github.com/jtobin/mssmt/tree/7c68f4b6ed17570848ab099f12e468082083c3e3) | 7c68f4b6ed17570848ab099f12e468082083c3e3 | MIT | test/Vectors.hs, etc |
| MSM-EX | [AbdelStark/mssmt_ex](https://github.com/AbdelStark/mssmt_ex/tree/528527d00de4efc69ab96abd6b73e310d98db842/lib/mssmt) | 528527d00de4efc69ab96abd6b73e310d98db842 | MIT | lib/mssmt/{leaf_node,branch_node}.ex, test/mssmt_test.exs |

Repository searches used "mssmt", "merkle sum sparse", "taproot assets
rust" and "taproot assets typescript". None of the TypeScript search hits
established a separate compatible fixture set. This search is bounded.

## Rules and interoperability

The draft's tagged status is Draft. Use its node-digest section and
the pinned implementation for ambiguities in the illustrative traversal
and proof pseudocode. A key is read one bit per depth, low bit of the
first byte first. A leaf hashes its value and big-endian uint64 sum.
The empty leaf has no value bytes and sum zero. Its digest is SHA-256
of eight zero bytes. BranchV0 hashes the ordered child hashes and the
checked total in big-endian. BranchV1 hashes each child hash followed by
its own big-endian sum. A pair of identical zero-sum empty subtrees from
the canonical table below the root retains the V0 chain. No other pair
of zero-sum children has that exception. Go's empty table starts at
root depth 0. The C++ design uses height 0 at the leaf.

The wire proof carries a big-endian uint16 count, that many 40-byte
commitments, and a 32-byte low-bit-first bitmap. A set bit reconstructs
the sibling from that height's empty value. Index 0 corresponds to the
leaf's sibling, and proof verification uses key bits 255 down to 0.
The reference comment says 255 nodes in one place. The constant, loop
and length checks require 256. Go's stream Decode consumes one proof.
Its byte-slice helper also rejects trailing bytes. The adapter should
require exact length and canonical re-encoding, including no explicit
empty siblings. Compressing must compare the entire commitment including
the sum. Go's compressor compares hashes only on trusted generated proofs.

Taproot Assets uses an inner asset commitment as a leaf of another
tree in commitment/{asset,tap}.go, uses an empty leaf for absence in
commitment/proof.go, and passes the branch version in commitment/split.go.
Universe binds proof bytes and amount and compares the trusted root
before verification in universe/interface.go. Its syncer avoids work
when both root components agree. These uses require full commitment
comparison, policy identity, checked updates and proof-only verification.

## Applicable fixtures

| Suite | File | Distinct checks | SHA-256 |
|---|---|---|---|
| MSM-GO | mssmt_tree_proofs.json | 10,000 leaves, one root, 1,000 inclusion and 10 exclusion proofs | 2590e686e2035e1ef29961711422a1a87385cf22d98d3d6fd1ca8d6d3f0732fb |
| MSM-GO | mssmt_tree_deletion.json | Three insertions and two deletions, one root | 5d10a999be1b28fa93439578ac1d3a50143d7097ca0c9ca0e910634cf287731e |
| MSM-GO | mssmt_tree_replacement.json | 100 insertions and 100 replacements, one root | 29431af34f2833a9d82e7a0ac3383a88e238907a60804c9b73d4873cf22591c1 |
| MSM-GO | mssmt_tree_error_cases.json | One non-overflowing prefix root and one failing final insertion | ae1ec3bda2a570019d1eac90c7b05e03e4043a7987c80a62a2926d6140ccd0ca |
| MSM-DRAFT | mssmt_tree_deletion.json | One alternate deletion fixture | 32d7c6d9fa14eeb7bf7f08d4803e5eecd640530975acb87a9a2fa9e176ac2bad |
| MSM-DRAFT | mssmt_tree_replacement.json | One alternate replacement fixture | 6b0b6c5eadddc12c800e1b707a21264e9348ebb96ac04abcb6da4c202a8850f0 |
| MSM-RB | ac5d459d070650fa031b61c8d1fa785352575a4234537b63953a21c4aba56bac.csv | 1,000 leaves and one root | a826b8d0385912211493ced6fbb03b7a9953fba8ee99b5a4dff57fd6e92db6a2 |
| MSM-RB | compressed.hex | One compressed proof for the first CSV record | 087806998c84aa50bdd5f24fc06b677bb189a8ebd2b5c9a93f22711833724286 |

The Haskell Aggregate and Rust corpora are byte-identical to all four
MSM-GO JSON files. The draft's proofs and error cases likewise. Count
and process those only once. Haskell Split uses variable depth, Rust's
SHA-512 suite uses another hash, and Elixir uses little-endian sums
(leaf_node.ex SHA-256 3534eddb4cb528efdf55d44802ff1d46374431ea35571d64dc4f6a9c846a6c82)
and a zero root for the empty tree. These profiles are excluded as
incompatible. External language runtimes, database behavior, asset scripts,
Go's randomized property runner and benchmark harness are outside the
deterministic interoperability corpus. See [execution evidence](msm-evidence.md).
