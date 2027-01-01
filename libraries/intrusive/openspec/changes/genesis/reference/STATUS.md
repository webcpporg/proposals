# WebCPP.Intrusive 0.1.0 candidate

Local Genesis draft. The installed library provides caller-managed structures
and generic algorithms. There has been no maintainer decision, repository
publication, dependency update or release.

## What belongs to the library

The [55 public headers](source/include/webcpp) use WebCPP.Config, Boost
and the standard library. The [14 free algorithm families](source/include/webcpp/intrusive/algorithm)
describe operations on structures. They accept client types, functions and
storage. [The examples](source/example) choose the protocol, digest provider,
wire encodings and aliases for specific applications. The linked records and
tree configuration examples need no digest library. The other ten examples opt into the digest
dependency at the application boundary.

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

The [rendered guide check](evidence/guide-review.log) covers all 17 public
concepts and 47 declarations reached from the catalog. The 708 synopses
include overloads, fields and type aliases. The 316 separate description
sections, 74 precondition sections and 24 postcondition sections are
documentation counts. They do not measure test coverage. All seven
operational trait families link to their specialization tables. The
rendered chapter check resolved 7,054 local links with no duplicate IDs.
It counted the external bibliography without testing remote availability.

## Reading the assembly

With runtime inputs the seven common probes had three identical entry
listings on GCC and five on Clang. Each dense lookup in the new two by
two matrix has zero call instructions. The record handle for the fixed
in-order `unsigned` tree shrank from 56 to 40 bytes on this host.
The MMR append on Clang grew from 733 to 746 bytes including its local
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
- [Independent consumers](install-check.md) ran the 12 examples in four
  host configurations against each of two header installations. The 48
  corresponding pairs of executable files were identical on this host.
  The [excerpts](evidence/snippets.csv) cover 47 associations between the
  guide and the programs.
- [Shared contracts](shared-tests.md) exercise two caller-managed models.
  The [resource controls](evidence/borrowed.log) check exclusive bindings,
  view lifetimes, exact capacity and ordinary allocation counts.

## Execution and limits

Each of the four [debug configurations](evidence/lanes.csv) and two
[release configurations](evidence/release.csv) passed 151 B2 checks.
The roster is 55 public header compile checks, 42 programs in each exception mode
and 12 examples. Debug covers Linux GCC 14, WASIp2, WASIp3 and
Emscripten with Node. Release covers Linux GCC 14 and Clang 24.
[Chromium](evidence/browser.csv) ran the same 96 executable targets.
A compile-only check is never counted as a program execution.

The [GCC 14 coverage run](evidence/gcov.csv) measured
2,639 of 2,787 lines, 2,167 of 2,209 function instances and 4,615 of 7,150 arcs. These are compiler
counters for the no-exception unit programs, independent of the acceptance
count. On [inserted or replaced executable lines](evidence/changed-coverage.csv),
the unit suite reached 352 of 358. A separate matrix client brought that
figure to 357 of 358. [The method and the remaining maximum-counter check](tree-contracts.md#which-failure-paths-did-the-tests-reach)
explain the scope. [Example coverage](evidence/gcov-examples.csv) is reported separately
over twelve programs and the unit cases, with
394 of 439 lines, 90 of 97 function instances and 259 of 362 arcs.
These numbers exclude the independent application corpus and native
client probes. The [timings](benchmarks.md) describe this host
and workload only. External protocol implementations and an owning
library are outside the public API and the acceptance verdict.

See [the acceptance review](acceptance-review.md) for the procedure and
[validation](validation.md) for fresh builds. From this directory,
`python3 -B controls/acceptance_review.py` checks the bundled reports and
366 input fingerprints offline. This command does not rerun the C++ programs.
