# Local draft

Base webcpp d35ce63, hash d60c592, crypto cbd54a5, secure 08ac734, config
e2b883a, proposals 9799ae3. No pins changed. The candidate is in the hash
checkout alongside this proposal. No owner decision, release or CI verdict.

## Progress

1. Obtained protocol specifications and checkouts. The seven supplied
   checksums match. See the source inventories for scope and exclusions.
2. Inspected the architecture and indexed dependencies across hash (37
   include files), crypto (86), config and secure. No reusable tree API
   or conflicting proposal found. The existing C++23 lanes share basic
   ranges, algorithms, optional, span and bit operations. Avoid generator,
   expected, from_range constructors, flat_map and newer view adaptors.
3. Requirements grouped by stable identifiers GEN, BTC, BT2, MLS, UTR
   and MSM. A run is evidence only for the configurations it exercises.
4. Reuse and capability tables recorded. Draft, vocabulary, concept
   requirements, associated types, interfaces, memory and error contracts
   written before test authoring.

## First tests

All 150 acceptance IDs are in specs/hash/spec.md. Commands below run from
libs/hash with GCC 14.2, -std=c++23 -Wall -Wextra -Werror, include paths
include, ../secure/include, ../config/include and Boost 1.93. The two
segment hasher smoke test passed with and without -fno-exceptions
(link ../../tools/throw_exception.cpp). The concepts test passed.

| Requirement | First test / g++ source | Initial result |
|---|---|---|
| GEN-007,019,028 | test/trees_frontier_test.cpp | undefined references to compute_root and size |
| GEN-003,015,018 | test/trees_fold_test.cpp | missing fold_hashes definition |
| GEN dense paths, proofs | test/trees_test.cpp | family umbrella absent |
| GEN-027 | test/trees_allocation_test.cpp | family umbrella absent |
| BTC, BT2 | test/trees_profiles_test.cpp, test/interop/profiles.cpp | example/trees_profiles.hpp absent |
| MLS | test/trees_mls_test.cpp | missing adapter definitions |
| UTR | test/trees_forest_test.cpp, test/interop/utreexo.cpp | missing forest definitions |

Missing header results establish missing integration only. They do not
individually demonstrate a behavioral failure of every scenario.
MSM sparse tests produced used-but-never-defined diagnostics on the
declarations and test/interop/mssmt.cpp linked unsuccessfully on unimplemented
leaf and sparse tree operations. The first implementation increment now
starts with the digest composition and ordered carry workspace.

## Implementation and review

Streaming, dense storage, external postorder fold, proof paths, shared
witnesses, range and prefix verification, forest transitions, sparse
updates, proof encoding and snapshot synchronization were implemented.
The generic regression in branches() failed before temporary-borrow
constraints, prune and invalidate_subtree were added. GCC also diagnosed
the signed narrow target comparison. The corrected test passed, including
the path with maximum supported height and an unsigned 32-bit target.
UTR-019 caught an independent retained-proof discrepancy. See utr-evidence.md.
The first two WASI runs aborted the BitTorrent example with a 65,537-byte
local array. The example now owns an explicitly allocated vector. The
library still uses caller-controlled bounded storage. An initial WASIp2
compile also observed the multiproof example during a formatting edit.
The clean reruns use the completed sources.

GCC 14.2 C++23 with Boost 1.93 checked the external profiles executable
with exceptions on and off and with ASan, UBSan and leak detection enabled.
The latter run also covered trees_test and trees_profiles_test. Leak
detection required running outside ptrace. The exact interop input counts
were 10 blocks, 2 witness commitments, 1 benchmark, 9 FileHasher cases,
11 metadata files and 196 CT log cases. The profiles executable also
checked successive duplicate subtrees described by bitcoinjs-lib. See
test/interop/README.md and profile-sources.csv for reproduction and scope.

The audited external view in verification_errors() reported two failures
before review fixes. validate_hashes performed a lookup of a missing right
child and discarded the caller's final lookup error. Both assertions now
pass. Added regression cases for empty output, inconsistent extents, partial
rows, truncated subproofs, failed parent calls, invalid snapshots and
in-place proof normalization. Direct borrows from temporary frontiers,
proofs and slot owners are rejected. Traversal for multiproof generation
and diff copies the bounded geometry. A foreign topology uses fold_hashes.
