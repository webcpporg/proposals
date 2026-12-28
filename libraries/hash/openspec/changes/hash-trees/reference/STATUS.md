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

## Recovery checkpoint

GitHub confirmed the hash-trees branches at webcpporg/hash
ff6edd4dc0f6edc45a14921a2f21b99455c0b04a and webcpporg/proposals
1c061dc66868f8dba48ae60d1f9610544bf1fe1c. No submodule pins changed.

The first four B2 reports referred to hash ff6edd4. Each had
12 header compiles, 22 test executions and 19 checked example outputs.
The combined official reporter passed native GCC, WASIp2, WASIp3 and
Emscripten under Node. These 212 results cover the tree family. GEN-049
remains blocked on the wider library and upstream C runs in own-lanes.md.
The separate Clang run is in clang.md. The four native interop drivers
were built and run again from the saved hash commit in both exception
modes. Counts agreed with the profile, MLS, forest and sparse reports.

Hash b4a1fd8f78779ace16388425caac7b06e58d06bf strengthens projection, copy, move, output
progress, selective failure, proof and padding assertions. The initial
GEN-050 negative control found that verify.py accepted a missing symbol.
The revised check compares the per-header inventory with symbols.csv.
Run python3 verify_test.py PATH_TO_HASH from this directory. The test
rejects missing and duplicate scenario, header, target and symbol rows,
a failing result and an empty report. Fixture and test associations still
require source review. Green executables alone cannot prove each assertion.

After the checkpoint, the strengthened trees, trees_profiles,
trees_allocation, trees_forest and trees_concepts tests passed in both
exception modes in each of the four B2 lanes. The combined report
confirmed 40 successful reruns of these ten targets. The updated
umbrella consumer also passed in both GCC modes with a legacy SHA-256
known answer. These checks do not add any new acceptance IDs.

For the five strengthened test programs, use the following supplementary
reports alongside runs.csv. Each digest covers the official hash.html
for the ten rerun targets in one lane.

| Lane | SHA-256 |
| --- | --- |
| native | 04121148e7087a70f048a325cd78f432e10fd979dd9961b2d8a9528383718586 |
| wasip2 | 73cb6e4c94d3e48afdb76936d0542c3c79b3a0c7cd0fdab951ecbf8f9c315bc3 |
| wasip3 | 9e9103cb771893ea3b156e8ed55b5e36a1b254052be00e4256e17df8dd844538 |
| emscripten | 1fc410944d20f9633b2b13c895285ed9fff849513bde96ec095af77bec628ec7 |

## External store failure and coverage review

Hash candidate ff1d1e5663763f17687e3aa97545b435fd14824e.

GEN-018 and GEN-048. The storage_failures test in trees_test.cpp uses
an external reader that fails the first lookup. GCC 14.2, C++23, Boost
1.93.0, -Wall -Wextra -Werror, test target trees. The first run returned
1 and reported two reads where one was expected. After checking the
parent result before requesting the left child, the test passed. A
failed read now returns its error immediately. No additional read is
issued against a failed store.

The review also exercises a failed replacement, a failed frontier root
query followed by a retry, empty and extended consistency proofs,
range combination failures, missing proof nodes and updates to retained
forest proofs. The native trees and trees_forest tests passed with
AddressSanitizer, UndefinedBehaviorSanitizer and leak detection enabled.
The [updated surface and coverage audit](headers.md) includes external
profiles, the full native offline set and a breakdown of remaining gaps.

Fresh B2 builds with -a reran trees and trees_forest with exceptions
enabled and disabled. All four tests passed in each configuration.
The combined official report showed 16 passes. The remaining tests at
that time were from the earlier checkpoint, as recorded above.

| Lane | SHA-256 of the focused hash.html |
| --- | --- |
| native | 3f8b9966573b9dcbaab756f614041ad0fb8d790ffa0be760e2af5bcb00212810 |
| wasip2 | 720d941af0ddbed82c21e844e49d8b1003f1034da17fba4456bdb7b7460945c1 |
| wasip3 | f5003ea31d957e3240d9463a3bf8fa15a319954bb8f0046cedc2d71aff5e073c |
| emscripten | d0b1e04caeb0ac7eb70d2a7fea6b4b82297e4461ff18aa900d4be284cf88b491 |

WASIp2 and WASIp3 each passed all 105 C suite targets in local release
builds. See [own lanes](own-lanes.md). GEN-049 remains open for native
and Emscripten C suites and the full library regression. The library
documentation target rebuilt the API reference and guide, checked the
rendered output and verified the generated tables. The rendered guide
includes the first-read failure rule. This run did not build the aggregate
site.

## Advertised roots in external views

GEN-018 and GEN-048. The external_roots regression in trees_test.cpp
checks an index separate from the slots for one and four leaves. Before
the fix, the trees target accepted both stale roots, skipped a missing
singleton slot and failed two positional read counts. The executable
returned 5 with GCC 14.2 and the first-test flags above. After the fix,
a stale index gives false, an unavailable slot gives its read error and
each successful traversal reads the root coordinate once in addition
to the independent index. The test passed with exceptions enabled and
disabled. AddressSanitizer and UndefinedBehaviorSanitizer passed with
leak detection enabled outside the ptrace sandbox. Project lint rules,
clang-format and the complete guide source check passed.

Hash candidate 39c0616a1729aca440de4a0afe6eabf4fa9b0f5c. Fresh B2 builds
with -a passed trees and trees_no_exceptions in all four local lanes.
The official combined report accepted all eight runs. The guide and
API reference rebuilt successfully, including the rendered page check
and generated table comparison. The updated [coverage audit](headers.md)
includes eleven fresh native programs, the MLS corpus and the Bitcoin,
BitTorrent, log, forest and sparse drivers. The public declaration check
confirmed 121 callable overloads across 205 declarations. The branch
coverage goal remains open.

| Lane | SHA-256 of the two-target hash.html |
| --- | --- |
| native | 79e8889f589dc81c70147c497c4e2eb5f23aaf58321de8eb6e7687da287506a7 |
| wasip2 | 803cfbb72495351d87e72f349e4cbf65635019db0602cc315d7cd9f4557447c0 |
| wasip3 | 612d3393cffb5bf208f2242225e2ee317786db3e7847ef238d1382316118a0f5 |
| emscripten | 71819b946d2070969207b504fc3431895f8eecc3dc589e48d72e2a3d366f140f |

## Completed upstream C runs

The native and Emscripten release builds now have complete reports.
The [four C lanes](own-lanes.md) ran all 422 expected targets. Emscripten
passed 106, WASIp2 and WASIp3 passed 105 each, and native GCC passed
105 of 106. The official report caught the native sodium_misuse failure
despite a zero B2 exit status. A focused debug run repeated this failure.
GEN-049 stays blocked on that result and the broader library regression.
These counts are independent of the C++ tree family.

## Library regression and cache lifetime

The full native regression at 39c0616 passed all 401 expected targets.
See [own lanes](own-lanes.md) for the exact command, report digest and
documentation build limits. The native C test failure is independent.

GEN-010, GEN-021, GEN-026, GEN-030 and GEN-034. The next candidate was
checked separately while the regression ran against unchanged sources.
The cache_borrows and read_only_carry cases in trees_test.cpp returned
ten failed assertions before the fix. GCC 14.2 used the C++23 flags
under First tests. The test accepted temporary owners, observed the
wrong address with an overloaded address-of operator, miscounted entries
after a throwing move and lost a peak when an overloaded parent failed.
The two temporary checks now use static assertions. A move failure leaves
the failed slot free. Other slots remain readable. A failed carry leaves
the original peak available for retry. All checks passed in GCC with
exceptions, and applicable checks passed without exceptions and RTTI.
The same executable passed address, undefined behavior and leak checks.

GEN-018 and GEN-048 now exercise a failed read at every lookup during
four-leaf validation. GEN-043 and GEN-044 check incorrect anchors for
prefixes up to nine leaves. Prefix proof verification and multiproof
verification now share a witness reader. Tests of the initial behavior
passed before the refactoring. All eleven offline programs and the full
native interop drivers passed with coverage instrumentation. See
[headers](headers.md) for coverage, isolated compilation, ODR checks and
the four deliberately altered test builds. The branch goal remains open.

The aggregate trees.hpp check with clang-tidy 23.1.0 and the repository
configuration first reported five diagnostics, including a cognitive
complexity of 40 in verify_consistency. The aggregate check subsequently
passed. This is narrower than running every individual test translation
unit. Separate diagnostic runs on trees_test and trees_profiles_test
reported additional findings, including bounded recursion, optional
access and test style. Full clang-tidy compliance remains unverified.

Hash candidate d11ab102d661bcd26b6da8b98bad7f96055d58c2. The refreshed
[runs table](runs.csv) covers this commit. Four fresh builds used -a
with the twelve isolated headers, eleven tests in both exception modes
and nineteen examples. Every lane passed 53 of 53. Both the combined
WebCPP report and the per-lane target check passed. The guide and API
reference for hash rebuilt successfully. The full native library result
above belongs to the preceding commit. GEN-049 remains open due to the
native upstream C failure and outstanding full library configurations.

The checks in runs.csv have the same names and verdicts as before.
The HTML summary is deterministic. The following SHA-256 digests
identify the new local B2 XML inputs, which include build details.

| Scope | XML digest |
| --- | --- |
| native trees | 303abb4775159d69bd71353b083ea32bdf28b42d15bd578b4e02cc11271b044b |
| wasip2 trees | ce259fb5e5769c618a69e8aea49ea6a857ff93a01cd03381ec3987809f2d270f |
| wasip3 trees | 088203ee35c62a797c420b4b73d913f6315b21c10b18530b7ad52b1072d8e25e |
| emscripten trees | a166aa35dd9cbe6be43806b69d7c628e22dd0285b35b90e7f839061de7b7aa97 |
| Native library at 39c0616 | c395e7e027e95410264bbdb768be8392ef4456de6ddb9be810619e9d9f5bc552 |

## Full WebAssembly results at d11ab10

The [full library checks](own-lanes.md#full-webassembly-regression)
passed all 385 planned WASIp2, 386 WASIp3 and 344 Emscripten targets.
The combined WebCPP report passed. The independent plan check matched
each output path and confirmed the execution actions. The Emscripten
results cover Node.js. The separate native C suite still blocks GEN-049.

For GEN-049 and GEN-050, verify_lane_test.py first exposed two gaps
in the initial path and verdict check. test_no_runtime_evidence accepted
a missing execution and test_negative accepted a failure at the wrong
step. Both failed with ValueError not raised. The verifier now checks
the actions in each XML build. All seven verifier tests and the three
full XML audits passed. See the reproduction commands in own-lanes.md.

## Consumer integration at d11ab10

The [complete consumer run](own-lanes.md#complete-consumer-run-at-d11ab10)
passed all 122 cases across the four toolsets. This includes 29 checked
program executions and 93 expected build failures. The native upstream
C test failure under GEN-049 remains a separate issue.

## Four full configurations at d11ab10

The [full native rerun and combined report](own-lanes.md#four-full-configurations-at-d11ab10)
passed all 1,516 planned targets at the same hash revision. Native
contributed 401, WASIp2 385, WASIp3 386 and Emscripten with Node 344.
The separate native sodium_misuse failure still blocks GEN-049.
The acceptance inventory contains 149 passing scenarios and one blocked
scenario. The 1,516 checks measure build and execution coverage separately.

## GEN-046 and MLS-007 at 1593487

UBSan stopped the native trees_mls test at a zero-length copy from
a null pointer when hashing a blank leaf. An empty span followed an
already buffered header. Hash commit
1593487538738b23c9e8fa1416be825a8e9af143 reuses hash's nonnull helper
for each piece. A tuple digest still receives one update per element.
No Boost source or backend changed.

Before the fix, build test/trees_frontier_test.cpp with the flags from
First tests and run it. The new empty_pieces case failed two assertions.
The checking engine rejected the null source and recorded zero of five
updates. Adding -g1 -O0 -fno-sanitize-recover=all -fsanitize=undefined
also reproduced the null argument at boost/hash2/detail/memcpy.hpp:32.
After the fix both tests passed. A separate native XKCP TupleHash128
check distinguished zero, one and two empty pieces and confirmed that
a zero-length span with storage and a default empty span agree.

[Clang](clang.md#empty-segment-regression) passed all 22 executions.
The [GCC sanitizer runs](headers.md#empty-segments-under-sanitizers)
also passed. Each mode checked the ten MLS math trees, all 98 validation
trees with 3,178 hashes and 3,178 resolutions, 219 SHA-256 blank leaves,
five operations, seven mls-rs roots and seven modifications, plus one
mls_stuff update. The profile, Utreexo and MS-SMT drivers passed in
the separate GCC coverage build. All 121 callable overloads ran.
The hash guide and reference build passed, including the rendered
output and table checks. The four full configurations and runs.csv
above describe the previous revision.

## Regression after the empty segment correction

At hash 1593487538738b23c9e8fa1416be825a8e9af143, the four fresh focused
B2 runs passed all 212 targets. Each configuration passed 12 isolated
headers, 11 programs in each of two exception modes and 19 example
output comparisons. Each verify_lane.py check matched the dry run
and confirmed the test executions. The official combined report passed.
Its 53 HTML rows hold four result cells each. An initial scratch count
used grep -c and counted rows. Counting the 212 individual cells by
lane and checking their target names in verify.py confirmed the result.
The [runs table](runs.csv) did not change when regenerated.

| Configuration | SHA-256 of the local B2 XML |
| --- | --- |
| Native GCC | 58f8cf703f4fb44ff31ae759c57ea7ae112fefae37a9d48be2d6ebb811b13f6b |
| WASIp2 | ccd1fbe965134fcb3b6986ff757195f88b9a091a356beb844fddc17a93637683 |
| WASIp3 | 9f74c9bf9db078db3ad7eb8b10579d83af7432f1db2ae901a64cd375249c80b8 |
| Emscripten on Node | 20f9d82d5def438efcafd375ef640725a4e2f5bed836475009180bf0228a4feb |

The combined hash.html had SHA-256
b449623b7491c3d4a2afc4e049e24cf788f4e9ec2ff1499c659fa794abbe68c4.
The [supplemental Chromium check](own-lanes.md#chromium-at-1593487)
passed all 41 programs. The WebCPP hash lint rules and formatting
checks passed. The clang-tidy diagnostics described in headers.md
and the independent native C failure remain open.

## Snapshot reads at 42532bf

Hash 42532bfc7fff5c2214059cb1240d3135670170bb is a recovery checkpoint.
For GEN-035 and GEN-048 the new snapshot_reads test first reported five
failed assertions with GCC 14.2. Copying two changed leaves from a tree
of two required five source reads instead of three. The old walk read a
leaf twice and failed at a different point during error injection. The
test passed after passing the compared value directly to the writer.
The original stays intact when a replacement or lookup fails. See
[coverage](headers.md) and the [Clang measurement](clang.md).
The hash guide and rendered checks passed. The header isolation and
link checks passed in both exception modes. All four deliberately
altered test builds were detected.

The [C runs](own-lanes.md#native-ubuntu-recheck) now have a passing
Ubuntu native result. The focused WASIp2 and Emscripten runs each
passed 51 of 53 targets. Both trees_forest programs trapped on an
out-of-bounds memory access in each runtime. The paired runner stopped
before native and WASIp3. The preceding runs.csv describes 1593487.
GEN-049 remains open until this regression is resolved.

| Configuration | SHA-256 of the local B2 XML |
| --- | --- |
| WASIp2 | 07005bb6e64c1b62a989f08323d565491d840d165641a8bf25686b4d0c0a833d |
| Emscripten on Node | d64fadb48b50ab3eb130be580aaca478c7a68e92a448385af52905afdb57e25e |

## Forest regression at dc8b301

Hash dc8b301a79f617aecca642d7e42512aa7a270507 corrected the test fixture
for UTR-018 and UTR-019. Each transition owns 63 peak slots. Copies of
three damaged transitions and the range initializer crowded the default
WebAssembly debug stack. Both builds trapped inside a hash operation
called from rejection. Using a single scratch transition and restoring
it between cases kept the decreasing count, stale history, stray peak
and incomplete trace checks. No compiler flags, stack limits, provider
code or production headers changed.

In all four objects (WASIp2 and Emscripten, exceptions on and off)
llvm-objdump -C -d on trees_forest_test.o showed the stack adjustment at
the start of rejection falling from 37,008 to 22,064 bytes. This is one
function's frame in a debug build. The four targeted reruns passed.
GCC and Clang repeated the external vectors and reproduced the preceding
coverage totals. The fourteen isolated profiles agreed with the combined
LLVM counts. GCC's declaration audit again found 206 public declarations
and all 121 callable overloads exercised. All 22 native test executions
passed under UBSan and 20 also used ASan and leak detection, with the
same allocator exceptions described in [headers.md](headers.md).

The supplemental Chromium 156.0.8078.79 run passed all 22 test variants
and 19 example comparisons using the fresh Emscripten objects.
The linked.json SHA-256 was
9d2c076dc7f7971843d5bb24813086f0bf0bcb1b48431f491726adde9476ff33.
The chromium.json SHA-256 was
8453531bd031886bdc9a978a1641664f650a4fe870a5fbca2b741ae6c93a282e.

All 212 focused targets passed on this revision. Each lane passed
12 header compilations, 22 runs and 19 example comparisons. Every
scheduled execution and output matched its plan in verify_lane.py.
The combined hash.html SHA-256 was
b449623b7491c3d4a2afc4e049e24cf788f4e9ec2ff1499c659fa794abbe68c4.

| Configuration | SHA-256 of the local B2 XML |
| --- | --- |
| Native GCC | c49083bc48a1c95e489c9a86c5cf9717f212a246a5e6947461a9b7eaabedfe6b |
| WASIp2 | 0b407d128ece567107a785f4ce9e3d7b944846da4d95e0f43b0502463fc54af5 |
| WASIp3 | 15a901a439e3958dace8de5d1255b09ab10cfe21751be8ccb4de5e5f09a084f7 |
| Emscripten on Node | c83907fc6a9964879836aa9aa498026e1036fc7eaea17e03357ab8eb58a36b3c |

GEN-049 now has local evidence for all four configurations, including
the empty-plan negative control and the [422 C cases](own-lanes.md#native-ubuntu-recheck).
The [full library run](own-lanes.md#four-full-configurations-at-d11ab10)
of 1,516 targets remains at d11ab10. The reproducible Debian libc failure
is outside the planned Ubuntu native C configuration. The 150 scenario
rows report the individual exercises in the matrix, not full support on
every platform. Lint and aggregate documentation still need work.
A separate maximum-depth probe with a 512-byte synthetic commitment
also exposed excessive stack use in make_multiproof on WASIp2. It lies
outside these 212 targets and needs its own regression.

## Bounded walks at 5ef052b

The hash-trees branches contain hash 5ef052bf3788aaf60bedf67975255aa5ba1ae665
and proposals 0475fda177f9ea6614a0c7470d006133496b8d3a. No pin moved.
The new GEN-022 probe at dc8b301 used the largest power of two that
fits in size_t, one changed final leaf and a synthetic 512-byte value.
The WASIp2 debug build trapped while make_multiproof recursively read
the virtual snapshot. A 256-byte control had passed. The permanent
trees_test.cpp case deep_tree::maximum_depth now exercises a bounded
walk and a reduction with one optional value per bit. It passes on all
four configurations below, with the default stack sizes.

Each planned lane had twelve isolated header compiles, eleven tests
in each exception mode and nineteen example output comparisons. The
official report and independent plan audit agreed on all 212 passes.
There were no absent or duplicate targets. These are focused counts.
The last complete library and C dependency runs are recorded separately
in [own-lanes.md](own-lanes.md).

| Local artifact | SHA-256 |
| --- | --- |
| Native XML | dcb028bd86080615daffa9eaf2575c1301c6571980931ea2a2b88e455eb8f7f2 |
| WASIp2 XML | a06fea6635e461e2efdd2fd4a6ed91183dfbd20530af7c34386efb091b7c79fe |
| WASIp3 XML | 698410198624fb4492d132d393c6d87a10271dcbf9a78cdc61832c1550e21925 |
| Emscripten XML | 4385564c4c948c37b7090dc570294be66af11f8a4dca79e8c91575af741ea42c |
| Combined hash.html | b449623b7491c3d4a2afc4e049e24cf788f4e9ec2ff1499c659fa794abbe68c4 |
| Chromium linked.json | 1b25df0f39fb36eb26b6534162d1d68b44cd895304cc3b1e5f39c4ff2c9bb455 |
| Chromium chromium.json | 0c7c930f0dad95d64f00c5bf9ffae4c103d0c741d5347f9f364de0d21ca690cd |

Chromium 156.0.8078.79 passed 22 test variants and 19 examples.
All 22 sanitizer executions passed, 20 with address and leak checks
in addition to UBSan. The allocation counter requires its own allocator.
The separate header programs linked and ran in both modes. All four
mutation controls failed where expected. The hash guide, API reference
and rendered check passed, with 166 targets updated. Direct clang-tidy
reported one call in the incremental example and two in the benchmark.

Both native GCC and Clang ran the external profiles. This included 10
testnet blocks, two witness commitments, the 9,001-leaf benchmark, nine
FileHasher sizes, eleven metadata cases and 196 log cases. The MLS
drivers checked 2,036 positions, 3,178 hashes and resolutions in 98
trees, 219 blank SHA-256 leaves, five operations and the independent
implementation cases. The forest driver checked 47 Rust and 29 Python
cases with overlap and 512 independent rebuilds. The sum tree run
included 1,001 inclusions and ten exclusions across eight cases.
The declaration audit found 206 declarations, including all 121
callable overloads with execution evidence. GCC recorded 1,375/1,392
lines and 3,630/6,066 arcs. See [clang.md](clang.md) for source coverage.

## Dispatch and input regressions

The next tests use the same GCC 14.2 C++23 flags listed under First
tests, first with -fsyntax-only. Reproduce the compiler regressions by
compiling the new tests against 5ef052b's public headers. The sparse
ordinal case also fails independently with the pair correction alone.

| Requirement | Test or input | Initial result |
| --- | --- | --- |
| GEN-004, GEN-026, GEN-036, GEN-038 | trees_test.cpp borrowed_children | Deleted overload selected for mutable children or a temporary position. An lvalue-only unpaired operation could not bind. |
| GEN-004, UTR-003 | trees_forest_test.cpp construction | Forest addition selected a deleted writable pair overload. |
| GEN-004, GEN-041, MSM-003 | trees_sparse_test.cpp policy | Three calls passed the integer literal zero to a policy expecting a size_t lvalue. |
| GEN-007, GEN-020 | trees_test.cpp external_workspace | Characterization. Range and iterator input already supported caller-owned scratch and recovered after a capacity error. |
| GEN-043, GEN-048 | test/interop/profiles.cpp unknown_tag | An unrecognized tag consumed a negative inclusion case, so a malformed corpus could pass. The unit control reported four errors. |
| GEN-050 | verify_test.py with a missing utr-sources.csv | Audit returned zero. It previously scanned only the inventories that remained. |
| GEN-038 | Benchmark verify_multi workspace | After moving the reduction to a bounded array the old buffer accounting still returned zero. The check expected 1,056 bytes on wasm32. |

The policy tests deliberately allow unpaired to write its temporary
position. In the sparse tests the bit selector and empty lookup consume
their own ordinals. Neither can move the algorithm's cursor. The same
contracts apply to verified witnesses and stored children. The external
workspace holds two values in a caller's span. A third leaf reports
invalid_output_size without calling root. Both overloads then succeed
using the same storage. The input driver now rejects unknown tags before
consuming the record. Its entire original corpus still passes.

The audit checks inventory sizes for these revisions, unique suite IDs,
counts, exclusions, adapter names, digests, test names, test targets and
the one-to-one mapping from requirement to scenario. Its controls operate
on copies. A recorded digest alone is insufficient to demonstrate a run.
Use the accompanying plans, target reports, and native corpus commands.
The 11 offline sources contain 812 BOOST_TEST or BOOST_TEST_EQ sites,
60 static assertions and one BOOST_ERROR site. The three native C++
drivers add 66 test sites and one BOOST_ERROR. The counts exclude comments,
dependencies and support headers. Repeated loop iterations do not add sites.

## Policy dispatch at 0205413

Hash 020541374a5d4e434c80e26a64277cc207949837 passed the regressions
above. The official per-lane report and the dry-plan audit each counted
53 planned results for every configuration. These were 12 header
compiles, 22 runs and 19 checked examples on native GCC 14.2, Clang
23 WASIp2, Clang 23 WASIp3 and Emscripten 6.0.11 on Node. All 212
passed. The combined HTML is byte-identical to the earlier pass with
the same target set. The separate XML digests identify the actual runs.
The Chromium 156.0.8078.79 check passed all 22 programs and 19 examples
built from the latest Emscripten objects. Native Clang 24 passed the
eleven test programs with and without exception handling.

| Local artifact | SHA-256 |
| --- | --- |
| Native XML | 48033e23a0bb9c7ebc6558a97747eb1eec2b6607838782a44334ac8c7184ed58 |
| WASIp2 XML | dfbfd22b397288a4d197d67050ef5780061f5c48b56583f8e347f79bbb5918e7 |
| WASIp3 XML | a273a02650ae592023678d3af5cfccd94927da9b25e4a3dea9538d73860e909b |
| Emscripten XML | 8aaf9df53b7e81863d7155e4730157b73f5e54ec3ece911a85d6b286958ce2f8 |
| family-report/hash.html | b449623b7491c3d4a2afc4e049e24cf788f4e9ec2ff1499c659fa794abbe68c4 |
| browser/linked.json | 8088ec847f88299440f99e6ae1c6256d14749db77d38bd9acf14ed1303b15d9c |
| browser/chromium.json | 0182b7884ceef73a8a60480affc213c1d52b8ddea32c636d3e357a8a456cb25e |
| guide.html | 38fd5de72053e2c07e89b76989077b7bac1b13820edaccdbc4563a00bf234da4 |

The latest fourteen-program GCC and LLVM measurements reran all
external drivers and confirmed the counts under Bounded walks. The
coverage and declaration tables reflect this revision. The native
sanitizer run again passed 22/22, with 20 ASan and leak checks. Both
modes passed the header isolation and two-unit link checks. All four
mutation controls were rejected. See [headers.md](headers.md) for
limits on GCC arc coverage and [clang.md](clang.md) for the independent
LLVM comparison. The same eleven tests supply the native GCC surface
audit, which found all 121 public callables exercised.

The repository source checks and Clang 23 formatting passed. The
aggregate tree include passed native-target clang-tidy with and
without exceptions. Direct analysis with the checked-in configurations
passed all 34 C++ translation units, comprising eleven tests, nineteen
examples, three external drivers and the benchmark. The benchmark
also passed analysis without exceptions. These are focused lint runs.
The hash guide and API reference build updated 166 targets and passed
the rendered checks. The supplemental guide check found 2,510 unique
anchors and resolved all 6,517 local fragment references. It matched 20
tree sections and 206 declarations plus 14 overload groups. Removing
one compute_root anchor from a temporary copy, including all references
to it, made the check fail with exactly one missing declaration.

## Local review at 0205413

The [aggregate guide](own-lanes.md#aggregate-guide-with-the-project-generator)
processed the hash page and updated 107 targets in an incremental build.
The output matches the standalone page. The strict audit matched all 150
scenarios to the four focused reports and the recorded external evidence.
The 771 source records have 230 passes and 541 justified exclusions.
The [design](../design.md) lists the scope of each family. Counts describe
the current inventory, which includes overlapping cases.

The [release measurements](benchmark.md) replace the earlier timing data.
Four sequential runs produced 524 rows and 8,764 raw timing samples.
The checks covered output correctness, counts, dimensions, all medians,
reported percentiles and the iterative multiproof workspace. At one
million input commitments the native frontier took 484.08 ms at the
median and reserved 704 bytes. The reference took 488.36 ms and reserved
32,000,000 bytes. The three wasm32 frontiers reserved 700 bytes each.
Allocation counters read zero in all 262 native and Emscripten rows.
The two WASI builds exercise allocation checks in separate tests.

This closes the local coverage, portability and documentation review.
LLVM source coverage exceeded 95% of lines and 90% of branch directions.
GCC raw arc coverage was 58.99%. Windows, macOS and native ARM64 were
unavailable. The 1,516-target full regression and 422 C suite results
retain their original revisions and toolchains. The Debian 13 native
C test discrepancy described in own-lanes.md remains reproducible.
None of these checks substitutes for maintainer review or hosted CI.
