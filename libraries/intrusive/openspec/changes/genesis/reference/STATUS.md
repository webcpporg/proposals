# WebCPP.Intrusive 0.1.0 candidate

Genesis draft for review. The reference provides caller-managed structures
and generic algorithms. No maintainer decision, integration or release
is recorded.

## Conversion contracts and full static analysis (ANA-001 through ANA-006, 2027-01-02)

The [current analyzer](analyzer.md) uses the WebCPP clang-tidy selection,
LLVM 24 revision `f11cb31a3155f587beacc7903020b8e565d7b01f`. The Linux
x86-64 replay passed [192 analyses](evidence/analyzer/matrix.csv) covering
95 sources and one aggregate of all 63 headers, with and without exceptions.
The [focused replay](evidence/quality/tidy.csv) also passed on all 22 clients.
The [two-client comparison](evidence/analyzer/three.log) retains the four
earlier diagnostics with both 23.1.0 and 23.1.9. The [control tests](evidence/analyzer/checks.log)
now check tool selection, executable identity and the generated license notice.
These scans leave native Apple Clang and MSVC testing to the platform review.

The [conversion tests](evidence/analyzer/conversions.log) rejected each
one-operator mutation independently in five configurations. Both operators
and the static dictionary are unchanged. Level readers now operate on
private coordinates. The client exception boundaries convert unexpected
throws into visible failures.

The two staged installations agreed on all 124 outputs. At the unoptimized
setting, 80 of the 124 binaries matched. Using the pinned Hash error header
in an isolated copy of the local staging tree reproduced [all 44 remaining binaries](evidence/analyzer/contrast.csv).
The optimized conversion probe matched byte for byte within each compiler.
Earlier binary comparisons below refer to their own source snapshots.

## Iterator interfaces and diagnostics (QLT-001 through QLT-007, 2027-01-01)

The [current review](quality.md) checks the project rule in chapter 4 of
the coding guidelines. All ten custom iterators use Boost. Eight use
Boost.Iterator, two use Boost.STLInterfaces. Existing standard iterators
remain in use where their element and traversal contracts suffice.
The [guide](source/doc/member-guide.adoc) distinguishes public exception
specifications from inlining. The rule applies even when a public
operation loses its non-throwing exception specification.

The updated OpenSpec [scenarios](evidence/quality/cases.csv) and
[tests of the controls](controls/quality_test.py) cover iterator bases,
consumer behavior and reporting. The previous 396 diagnostics have
[recorded decisions](evidence/quality/diagnostics.csv). The four
[LLVM 23 findings](evidence/quality/llvm23/open.csv) remained after removing
inline exemptions. The [current diagnostic review](evidence/quality/quality-review.log)
uses the project LLVM 24 selection and preserves all checks.

The [earlier build replay](evidence/quality/final.log) included the original
failing LLVM 23 check. Its functional results cover six 200-target
builds, 137 Chromium executions and 433 input fingerprints. The two
native coverage runs each exercised 98 programs. GCC reached 4,522 of
4,525 lines and Clang reached 2,412 of 2,438 source outcomes. The
[member inventory](evidence/quality/members.csv) covers 552 written
declarations. The [guide review](evidence/quality/guide-review.log)
checked 9,339 local links with no missing targets or duplicate IDs.
The twelve measured clients retained identical disassembly before and
after the Boost migration under both compilers and exception modes.
See [the replay commands](quality.md#reproduction) for the separate
diagnostic check.

## Previous review of elements and iteration (ELM-001 through ELM-008, 2027-01-01)

See the [earlier review](elements.md), [member ledger](evidence/elements/members.csv),
[scenario index](evidence/elements/cases.csv) and [residual source outcomes](evidence/elements/gaps.csv).
The review separates iterated positions from stored values, exercises atomic
append on both layouts and checks saved graph descriptors through advancement.
Each compiler ran 98 native programs. GCC reached 4,517 of 4,519 lines and
Clang reached 2,369 of 2,392 source outcomes. The 591 member declarations
include deleted operations and constant or trivial construction.
The [earlier static analysis report](evidence/elements/tidy.csv) recorded 396 positions.
It lists 48 diagnostics on edited lines, including 47 in tests and one
intentional subscript projection. The [C comparison](tree-comparison.md)
verified the same provider calls and output bytes under both compilers.
The [guide](source/doc/trees.adoc) passed 9,416 local link checks.
Use `python3 -B controls/element_review.py` on the ELM snapshot and
follow [the replay instructions](elements.md#coverage-and-reproduction)
to reconstruct the member ledger from unit profiles. The [final validation](evidence/elements/validation.log) checked six
fresh 200-target builds and 137 browser runs. Each of the two staged
installations passed 124 runs. All 124 binary pairs matched. The existing
Intrusive ledger has 360 passing and 16 inapplicable entries. The eight
ELM scenarios have a separate index. Joint criteria retain 39 blocked
entries. The local review is uncommitted. Earlier campaigns below retain their own measurement scopes.

## Structural review (REV-001 to REV-012)

Start with the [container catalog](source/doc/catalog.adoc). It follows
thirteen leaves through the incremental, dense and postorder models.
The [review](review12.md) maps the twelve cases in order. It covers the
[trait tests](individual-traits.md), [algorithm tests](individual-algorithms.md),
[release clients](evidence/coverage/assembly.csv), [source decisions](evidence/coverage/transition.csv)
and the [sizing experiment](sizing-bench.md). The six restricted trait
specializations keep their publication operations private.

GCC 14 recorded 4,476 of 4,478 lines. Clang 24 recorded 2,369 of
2,392 true and false outcomes. Each instrumented campaign covered 98
programs. Neither excludes assertions, constants or folded results.
GCC also recorded 4,853 of 5,092 function instances and 13,285 of 20,414
arcs. Keep these denominators separate. Static analysis found diagnostics
on unchanged lines in the 12-unit sample. The [diagnostic inventory](evidence/review12/tidy-review.log)
counts 111 distinct diagnostics there and zero on edited lines.

All six [build configurations](#current-platform-runs-and-their-limits)
passed 200 checks each. The [browser replay](evidence/browser.csv)
verified 137 programs. The [sanitizer run](evidence/coverage/sanitizers.log)
covered 20 selected executions. The [individual test map](evidence/review12/individual.log)
accounts for 45 trait specializations in seven families and 83 named
algorithm cases. The [installation audit](evidence/install-check.log)
and its [local counterpart](evidence/install-local/install-check.log)
each exercised 124 clients. All 124 pairs of binaries matched.

The [guide audit](evidence/guide-review.log) checked 9,254 local links,
with zero missing targets and zero duplicate IDs. External links were not
fetched. Run the controls in [the review](review12.md) to reproduce the
measurements. Earlier sections below retain their historical scopes.

## Previous coverage review (COV-001 to COV-006)

The [review](coverage-review.md) follows every one of the original 25
GCC lines and 15 missing Clang outcomes. It includes a
[coordinate audit](evidence/review12/before/decisions.csv) for the wider
measurement. The first rerun failed nine assertions on each compiler.
The fixed public paths preserve occupied zero values and actual record
addresses, including user-defined conversions and address operators.
See [the tests and their original failures](commitment-regressions.md).
The traversal changes also preserve records that the walk did not acquire.

The previous native profiles use 95 programs on each compiler. GCC
recorded 4,447 / 4,455 executable lines. Clang recorded 2,347 / 2,378
source outcomes across the library, including 962 / 970 in the six
original headers. All gaps remain in the denominators. The
[generated code comparison](evidence/review12/before/assembly.csv) covers
eleven before and after pairs per compiler. It retains local helpers
and exposes both increases and reductions in code size.

The [B2 run](evidence/review12/before/b2.csv) covers 194 checks on Linux
GCC and 26 selected unit runs each on WASIp2, WASIp3 and Emscripten
with Node. The [16 sanitizer checks](evidence/review12/before/sanitizers.log)
exclude the large mapping, which ran in a separate process.
The [limit experiments](evidence/review12/before/wasm32.log) are separate too.
The protocol checks replayed all 718 source files in the inventory
across both exception modes. The [profile summary](evidence/profile-summary.csv)
states the selection and exclusions. The measurements below that predate
this review retain their own scope.

Each installation replay passed 124 of 124 client runs with 72 snippet
associations. The [pinned](evidence/install-check.log) and
[local](evidence/install-local/install-check.log) outputs matched for
all 124 binaries. The [guide audit](evidence/guide-review.log) checked
9,198 local links and found no missing targets or repeated IDs. It did
not fetch the 47 external references. The historical acceptance tables
kept their original verdicts. COV-001 through COV-006 are a separate
review of the candidate.

Run `python3 -B controls/coverage_review.py` against the saved REV-012
source and manifests to check that historical coverage evidence. It compares the measured inputs, roster, residual
coordinates, historical IDs, limits and optimized client inventory.

## What belongs to the library

The [63 public headers](source/include/webcpp) use WebCPP.Config, Boost
and the standard library. The [15 free algorithm families](source/include/webcpp/intrusive/algorithm)
describe operations on structures. They accept client types, functions and
storage. [The examples](source/example) choose the protocol, digest provider,
wire encodings and aliases for specific applications. Twenty programs use the structural headers
alone. Eleven opt into the digest dependency at the application boundary.

The [example tree](source/example/README.md) contains the programs and
their reusable headers. Consumers add `source/example` explicitly to find
`intrusive/examples/bitcoin/merkle.hpp` and the other helpers. These
headers and names under `webcpp::intrusive::examples` carry no API
stability guarantee. No per-protocol target, installation or approval is
implied. [One consumer](evidence/profile-clients.log) includes all 13
helpers and checks 30 independent values per configuration. All 13
compiled separately in both GCC and Clang with and without exceptions.
The [four fixture headers](evidence/example-fixtures.log) also passed
separate double-inclusion checks in those four configurations.

## Experimental dictionaries and compressed commitments

Start with [the choice of prefix index](source/doc/prefix.adoc).
[The annex](trie-review.md) and its [37 scenarios](tries.csv) supplement
the original register. Use [the bucket study](bucket-results.md) for
mutable byte dictionaries, [the succinct study](succinct-validation.md)
and [Wasm measurements](succinct-wasm.md) for immutable data, and
[the authenticated comparison](compact-results.md) for mutable proofs.
The [configuration probes](evidence/prefix/summary.csv) keep the
complete cost of called functions separate from a short entry point.

The new bindings have no default burst limit or checkpoint interval.
Neither the examples nor the experiments add dependencies to the headers.
Continue to use the linked implementation as the complete sparse control.
Status and evidence for the original acceptance scope follow separately.

## Configurable trees

Start with the [tree example](source/example/intrusive/examples/trees/tree.cpp).
For the same thirteen inputs the reduced stream retains three roots, the
fixed tree visits 27 positions and the append history retains 23 records.
A fourth alias selects a sparse arena by key. The [selector contracts](tree-contracts.md)
and [tests](source/test/tree_test.cpp) cover valid and rejected options,
layout identity, method availability, read-only traversal, and publication.
The [independent matrix](evidence/tree-matrix.log) checks 20 guide cells
against the effective traits and runs both programs with sanitizers in both
exception modes. The [Bitcoin experiment](tree-comparison.md) compares the
compiled example to a protected C17 implementation. All four C++ spellings
produced identical code sections per compiler. All clients agreed on results.
The C and C++ code sections differ. The two audit programs per compiler
matched provider calls and cleanup of the declared contexts.

### Review the operational traits

The [five new scenarios](../specs/intrusive/spec.md#requirement-tre-independent-layout-and-storage)
cover the selector, dense records, peak and postorder storage, keyed arenas
and the [generated instructions](layout-assembly.md). The worked
[chapter](source/doc/trees.adoc) now traces the choice of alias, walks through
all four families, maps the seven operation groups to members and follows
a checked lookup down to its instructions. Keep the arrays alive and
reacquire borrowed references after editing. A layout changes the slot
index. A storage adapter changes how the fields at that index are accessed.

The first compile of the new selection test failed at `node_layout` and
`dense_soa`. The separate dense and prefix probes failed at `dense_aos`
and `node_layout` respectively. These errors preceded the new definitions.
After implementation the tests exercise all four dense combinations,
prefix rollback and three keyed adapters. The [prefix tests](source/test/support/level_operations.hpp)
also reject a projection returning a temporary where an iterator must
expose a stable reference. Six [negative checks](evidence/layout-assembly-tests.log)
protect the assembly review. Substituting a different old inventory initially
went undetected. The verifier now checks the original manifest digest.
The seventh check compares the manual with the measured local code sizes.

The [targeted static analysis](evidence/tree-tidy.log) covers the tree
test and example in both exception modes. The [project checks](evidence/rules.log)
cover the change under the public header policy. The older broad lint logs
and general storage benchmarks predate this change. The separate assembly,
protected C and peak studies specify their own inputs and scopes.

## Reading the guide

Start with the [four-leaf introduction](source/doc/introduction.adoc), the
[container and view catalog](source/doc/catalog.adoc) and the
[concept and algorithm tables](source/doc/contracts.adoc). The
[member guide](source/doc/member-guide.adoc) distinguishes retaining a
current value from retaining an older version. The [reading list](source/doc/reading.adoc)
connects each representation to the literature and distinguishes protocol
rules from implementation names. Use the [rendering instructions](validation.md)
to follow the internal links into the MrDocs reference.

The [rendered guide check](evidence/guide-review.log) checks every generated
concept and catalog contract. It counts synopses, preconditions, descriptions
and postconditions separately from test coverage. It follows all seven
operational trait families to their specialization tables. Missing local
link destinations and duplicate IDs fail the check.
It counted the external bibliography without testing remote availability.

## Reading the assembly

With runtime inputs the seven common probes had three identical entry
listings on GCC and five on Clang. Each dense lookup in the new two by
two matrix has zero call instructions. The record handle for the fixed
in-order `unsigned` tree shrank from 56 to 40 bytes on this host.
The MMR append on Clang shrank from 733 to 682 bytes including its local
helper. Review the [CSV](evidence/layout-assembly/summary.csv) alongside
the [counting method](layout-assembly.md). The
[Bitcoin stream disassembly](evidence/frontier-callees.log) shows a
separate whole-application comparison. Its [study](frontier-performance.md)
keeps samples, allocation checks and repeated builds separate. A smaller
lookup does not establish that a complete application will run faster.

## How to review the results

- [Intrusive](intrusive-acceptance.csv) passed all 360 applicable criteria.
  [The combined register](traceability.csv) keeps 376 identifiers. It records
  337 passes and 39 outstanding clauses, including 23 comparisons, 12 owning
  contracts and four distribution checks. The last 16 are outside the
  primary decision.
- [The scope table](scope.csv) explains all 43 prior blocks.
  [The reconciliation](evidence/reconciled.csv) accounts for 150 tree
  and 120 topology assertions. It records each change and a fresh
  observation. Five still need a separate owning comparison.
- [Protocol example replay](evidence/profile-summary.csv) covered 795 primary records
  and 685 auxiliary log records in each exception mode. These counts
  include 512 generated forest cases and 28 overlaps among the sourced
  forest cases. Four duplicate MLS operations are listed separately in
  [the itemized review](evidence/profile-vectors.csv).
  [Compiler dependencies](evidence/profile-dependencies.csv) identify the
  structural headers and example adapters used by each driver.
- [Independent consumers](install-check.md) ran the 31 examples in four
  host configurations against each of two header installations. The audit compares
  the corresponding pairs of executable files on this host.
  The [excerpts](evidence/snippets.csv) cover 74 associations between the
  guide and the programs.
- [Shared contracts](shared-tests.md) exercise two caller-managed models.
  The [resource controls](evidence/borrowed.log) check exclusive bindings,
  view lifetimes, exact capacity and ordinary allocation counts.

## Current platform runs and their limits

Each of the four [debug configurations](evidence/lanes.csv) and two
[release configurations](evidence/release.csv) passed 200 B2 checks.
The roster is 63 public header compile checks, 53 programs in each
exception mode and 31 examples. Debug covers Linux GCC 14, WASIp2,
WASIp3 and Emscripten with Node. Release covers Linux GCC 14 and
Clang 24. [Chromium](evidence/browser.csv) ran 137 executable targets.
A compile-only check is never counted as a program execution.

The release reports use the actual B2 directory labels `gcc-14` and
`clang-linux-24`. The Chromium runner used the new Node XML inventory.
Its 200 rows match the Emscripten rows in the combined debug report.
See the [runbook](validation.md).

## Prior measurements

The earlier [GCC 14 coverage run](evidence/gcov.csv) measured 4,228 of 4,404
lines, 3,569 of 3,664 function instances and 9,288 of 13,270 arcs.
These are compiler counters for the no-exception unit programs.
[Changed trie lines](evidence/tries-coverage.csv) reached 1,641 of 1,676.
A separate [edge consumer](controls/trie_edges.cpp) reached an additional
30 lines. The [review](trie-review.md#independent-edge-client) explains
the five remaining native guards. The [wasm32 boundary runs](succinct-limits.md)
exercise four of these returns. See the [source audit](trie-outcomes.md)
for a second instrumented view of the decision outcomes. The [earlier comparison](evidence/changed-coverage.csv)
covers the preceding four-binding refactor only. The
[helper and fixture table](evidence/gcov-examples.csv) includes the
31 examples and the unit cases, reaching 397 of 442 lines, 90 of 97
function instances and 259 of 362 arcs. The protocol replay and
standalone application probes are independent of these coverage counters.

The previous [expanded native campaign](prior-outcomes.md) adds ten consumers and
covers 4,387 of 4,412 executable header lines. All 25 unobserved lines
remain in the denominator. The [Clang review](trie-outcomes.md) of six
headers exercises 967 of 982 source outcomes after grouping by location.

The [trie audit](evidence/tries-audit.log) checks the 37 extra scenarios,
the 205 build inputs and the experimental reports separately from the
original decision. The [diagnostic notes](trie-diagnostics.md)
cover sanitizers, the WASI regression and static analysis.
The [measurement replay](final-measurements.md) identifies the final
builds. The earlier [Wasm trials](compact-wasm.md) compare 153 operation rows per
target, including full WASIp2 and WASIp3 measurements. Read the
[BranchV1 characterization](branch-v1.md) separately from the 10,000-key
BranchV0 corpus. No external protocol implementation becomes part of
the installed API. The timing results describe this host and workload only.

See [the acceptance review](acceptance-review.md) for the procedure and
[validation](validation.md) for fresh builds. From this directory,
`python3 -B controls/acceptance_review.py` checks the bundled reports
and [input fingerprints](evidence/review-inputs.csv) offline.
`python3 -B controls/tries.py` checks the experimental annex. These
commands do not rerun the C++ programs.
