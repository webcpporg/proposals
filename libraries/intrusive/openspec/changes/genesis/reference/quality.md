# Iterator and diagnostic review

This is a local Genesis candidate. The [seven scenarios](evidence/quality/cases.csv)
record the six review steps and the project decision on iterator interfaces.
The [ELM review](elements.md) is the baseline for comparisons. Its results
are retained under the earlier header and client manifests.

## Why a Boost interface is mandatory

Chapter 4 of the WebCPP coding guidelines requires Boost.Iterator or
Boost.STLInterfaces for a WebCPP-defined iterator. A library may reuse a
standard or existing library iterator directly. A weaker public exception
specification, different assembly or a static analysis diagnostic does not
justify a parallel implementation. The structure still controls the identity
of a position, what dereference projects and how traversal reaches the next
valid position. The [guide](source/doc/member-guide.adoc) describes each case.

[The member audit](controls/member_review.py) inspects the Clang syntax tree
of the umbrella. It checks the base of each of ten cursor definitions,
including nested templates, and rejects a synthetic standalone replacement.
The audit covers eight Boost.Iterator definitions and two STLInterfaces
definitions. A class that merely includes a Boost header fails this check.
The default history view demonstrates direct reuse of a standard iterator.
Private Boost hooks and inherited Boost methods are outside the count of
written public declarations. Movement, reference semantics, independent
copies and reverse traversal are checked at the call site.

For vertex descriptors a Boost transform iterator explicitly yields a
value from a counting iterator. STLInterfaces v1 implements subscripting
by moving a copy and dereferencing it. The old subscript implementation
hid an inherited proxy. Removing it alone failed random access. An initial
migration recovered the C++23 concept with a legacy input tag, but a test
of Boost traversal then failed. Keeping the transform iterator's composite
category preserves all three contracts. Tests check a negative subscript,
a saved projection, differences, reverse indexing and a graph traversal.

A linked-tree cursor projects its configured pointer family for arrow
access. This preserves shared-memory offset pointers. In the dense tree and
the implicit binary-edge view, the pointer alias previously denoted void.
Boost now supplies a proxy that owns the projected value. It must outlive
any pointer borrowed from it. For sparse trees, arrow borrows the actual
stored value. For the succinct dictionary, STLInterfaces v1 supplies
constant-evaluable postfix advancement while the primitive handles the
table scan. No history or implicit allocation was added.

## Diagnostic decisions

The [original 396 positions](evidence/elements/tidy.csv) are reconciled
with the [current decisions](evidence/quality/diagnostics.csv).
Each position is identified by file, line, column and rule. Different
template spellings at one source coordinate do not inflate the count.
First the 47 test positions were corrected. Six GCC clients ran and a
repeat of the original twenty analysis commands retained the vertex
projection and 348 older positions. The second step addressed that
projection. The third corrected the remaining earlier positions.
The extra multiproof unit was checked independently, together with
the forest conversion fixture. See the [original exit codes](evidence/quality/llvm23/tidy.csv).

All nine previous inline exemptions in candidate headers and tests have
been removed. With the WebCPP LLVM 24 selection, the [focused scan](evidence/quality/tidy.csv)
has 22 successful exits and [no outstanding findings](evidence/quality/open.csv).
The [expanded analysis](analyzer.md) covers both exception modes, the
two upstream fixes and the executable exception boundaries.

The [four earlier findings](evidence/quality/llvm23/open.csv) remain
available alongside the [nonzero exit codes](evidence/quality/llvm23/tidy.csv)
and the [previous verdict](evidence/quality/llvm23/quality-review.log).

* Two reports from Clang-Tidy 23.1 concern the reference template
  argument in the static dictionary. Neither source expression has
  redundant parentheses. The proposed removal would delete the argument
  itself. Keep the reference, verify the compile-time examples and retest
  the small reproducer when evaluating analyzer revisions.
* Two reports ask for explicit conversions in the forest test. This client
  intentionally treats an implicitly converted zero as absent, while
  direct construction preserves zero. Making the conversion explicit would
  remove the behavior under test. The source states its intent with
  `explicit(false)`. The LLVM 23 analyzer diagnosed it despite that
  declaration. Independent conversion tests guard both overloads.

The focused scan uses the original project check file and the same
candidate header filter. Its scope is the listed 22 clients on Linux
without exceptions. Both scans record the version and SHA-256 of the
invoked analyzer. The review requires the same LLVM 24 executable.
This review makes no claim for a project-wide lint run or a dependency's
own annotations.

## Resource and failure contracts

Dense refresh uses an explicit postorder stack, with a maximum of
`digits - 1` frames for an unsigned position type with `digits` value
bits. A clean root returns before traversal. Tests observe each storage
read and check that the left subtree survives a failed right combination.
Stable slots are required. The frame stores two indices and three
pointers. The caller budgets for the entire fixed array when walking a
dirty tree.

The multiproof boundary walk saves one right-hand span and its position
per level. The evaluation walk retains two positions and one optional
commitment per level. Both arrays are sized by the value bits of
`size_t`. At each descent the logical extent halves. Tests cover both
extreme paths of the largest perfect shape without allocating that tree.
A large commitment type now requires a correspondingly large fixed stack
budget even in a shallow proof. A transformation performing nested
evaluations also has to account for both arrays. No commitment needs
default construction. A callback failure stops the walk before another
node is processed.

## A release-only compilation regression

GCC 14.2 compiling an isolated include of `succinct.hpp` at `-O3 -DNDEBUG`
diagnosed use of the incomplete owner type. Forming a subrange checks
postfix increment before the definition of the view is complete. The v2
interface deduces that operator's result from its body. This can instantiate
the walk before the view has declared the members it visits. The ordinary
debug tests had passed. STLInterfaces v1 exposes a return type without this
early instantiation. The isolated include and optimized dictionary test then
compiled and the dictionary ran successfully. The test checks the selected
interface, references, range concepts and constexpr operations. Use both a
release header build and the ordinary tests when changing iterator bases.


## What the tests cover

Both compilers ran the same 98 [programs](evidence/quality/inputs.sha256).
There are 53 registered test programs, 14 supplementary clients and 31
examples. Only the first two groups contribute execution evidence to the
[member inventory](evidence/quality/members.csv). Of 552 written declarations,
438 have at least one recorded execution, 106 are deleted operations tested
by rejection, six have construction checks without separate counters and
two have constant evaluation checks. A decrease in this inventory since
ELM reflects delegation of public operators to Boost. It does not measure
a reduction in expression coverage. The [audit log](evidence/quality/members.log)
also records the negative controls. The [individual review](evidence/quality/individual.log)
checks 66 declarations across 52 algorithm names and 45 specializations
across seven trait families. Six restricted specializations have type
checks only. The tests do not claim to instantiate every possible C++ type.

The [GCC profile](evidence/quality/gcc.csv) reached 4,522 of 4,525 executable
lines, 5,240 of 5,505 emitted functions and 14,227 of 21,750 instrumented
arcs. The [Clang profile](evidence/quality/clang.csv) observed 2,412 of
2,438 outcomes of mapped source conditions. GCC arcs include compiler
control flow. Their denominator differs from Clang's source outcomes.

Two of the three [unexecuted returns](evidence/quality/gcc-missing.txt) defend against
missing values during a forest operation. The two children are live after
selection from a claimed slot, a sibling or a successful combination.
The running peak starts live and each successful carry replaces it with a
constructed value. Corrupting exclusive scratch from a callback would
violate the contract. The third return guards the peak of an aligned
range. Successful reduction of exactly a power of two leaves must set
the slot at that height. The checks remain in place.

A constant tree in the properties client allowed the compiler to evaluate
the root-parent check at compile time. The supplementary geometry test now
repeats the question on a tree whose extent is read at runtime. This
accounted for the previously unobserved true branch at geometry.hpp line 188.

The [transition ledger](evidence/quality/transition.csv) accounts for all
23 earlier missing outcomes. A tested explicit comparison replaces a
defaulted equality. Comparing matching records reached through different
radix bindings covers the owner check. Four new assertions guard engaged
optionals in the cache, walk frame and snapshot pool. With the
range peak guard the [current inventory](evidence/quality/gaps.csv)
now has 26 missing outcomes. Keep the
guards and repeat the listed boundary checks when ownership or publication
changes. None of these counts excludes a defensive branch.

## Machine code and timing

Compare [exceptions enabled](evidence/quality/asm-on/metrics.csv) and
[exceptions disabled](evidence/quality/asm/metrics.csv) on Linux x86-64
with Boost 1.93. For each compiler and mode we compared twelve client
functions against ELM. All 48 pairs of disassembly listings, including
local callees and relocation records, matched. This comparison covers
nine tree operations and the three [consumer loops](source/doc/member-guide.adoc).
Each compiler also built three experimental cursor variants. These are
separate probes. They are not the earlier and current production types.

| Dense position sum | Bytes | Instructions | Calls | Conditional branches |
| --- | ---: | ---: | ---: | ---: |
| GCC 14.2, both revisions | 140 | 45 | 0 | 8 |
| Clang 24, both revisions | 194 | 57 | 0 | 10 |

The [public expressions](evidence/quality/asm-on/runs.log) tell a different
part of the story. For the dense iterator, dereference, prefix increment
and postfix increment changed from non-throwing to potentially throwing.
The iterator still occupies 16 bytes. The program checks 128 extents
for every variant. The earlier experiment with a separately written
facade used 46 instructions on GCC. The adopted library implementation
uses 45. Keep the client and the actual library types in the comparison.

The [protected C and C++ experiment](tree-comparison.md) ran on logical CPU 4
between the coverage replay and the B2 builds. The six timed clients shared
one BearSSL archive. The trace builds checked the ordered backend calls,
output bytes and context erasures separately. See [126 samples](evidence/tree-comparison/samples.csv)
and [batch summaries](evidence/tree-comparison/summary.csv). This measures
a complete append and root-query workload. It cannot attribute the
difference in medians to a particular iterator.

## Reproduction

Use the [native setup](review12.md) from this reference directory.
Set `work` to a fresh output directory. Set `before` to the ELM include
directory, also supplied as `comparison/before/include` in the review archive.
The staged comparison contains the earlier headers for the compiler probes.
It does not change the include path of ordinary tests.

```sh
python3 -B controls/quality_test.py
python3 -B controls/native_coverage.py gcc "$work/gcc"
python3 -B controls/native_coverage.py clang "$work/clang"
python3 -B controls/member_review.py "$work/gcc"
python3 -B controls/individual_review.py --self-test
python3 -B controls/iterator_faults.py
python3 -B controls/iterator_comparison.py "$work/asm" --before "$before"
python3 -B controls/iterator_comparison.py "$work/asm-on" --before "$before" --exceptions
```

The scan uses `$WEBROOT/.local/clang-tidy/bin/clang-tidy` by default.
Set CLANG_TIDY to an explicit path for a separate tool installation.
See [the full procedure](analyzer.md#tests-and-replay) for the platform
and version requirements.

The following commands are independent. The first replays static analysis
and returns a failure if any diagnostic remains. The second checks the saved
evidence. It also returns a failure if that evidence contains open diagnostics.
The optional listing check needs both assembly directories and matching
compiler versions. Without it the checker validates the stored summary.

```sh
python3 -B controls/quality_tidy.py "$work/tidy"
python3 -B controls/quality_review.py --listings "$work"
```

The iterator audit covers definitions in the Intrusive umbrella. External
single-pass and output iterators supplied by test clients exercise the
contracts of consumers. The inventory excludes test fixtures and inherited
members. It does not certify the implementation of other WebCPP libraries.

## Integration results

The [previous build reports](evidence/quality/final.log) cover four
debug lanes and two release lanes. This earlier log retains the failing
LLVM 23 scan from that run. The analyzer update did not rerun these
functional builds. All six lists contain 63 compilation targets, 106 test
executions and 31 example executions. The [Chromium run](evidence/browser.csv)
covers 137 executables. The [staging audit](evidence/quality/install-review.log)
checks 124 runs per installation. All 124 pairs produced identical output.
At the installation check's unoptimized setting, 80 executable pairs
were identical. The [single-header experiment](analyzer.md#does-the-conversion-change-the-binary)
accounts for the remaining 44. [GCC with address and undefined behavior
sanitizers](evidence/quality/san.log) ran 22 programs with leak detection.
The [guide review](evidence/quality/guide-review.log) checked 9,339 local links.

The [acceptance review](evidence/quality/acceptance-final.log) checked
433 input fingerprints. Its 360 passing entries and 16 inapplicable entries
describe the existing Intrusive register. The seven QLT scenarios are
tracked separately. Do not interpret the combined register's 39 blocked
entries as failures of the Intrusive configuration. The separate
[diagnostic gate](evidence/quality/quality-review.log) passed on LLVM 24.
The [105 control tests](evidence/quality/controls-final.log)
check the evidence machinery. They do not contribute to the native C++
coverage profile. The runs provide no results for Apple Clang, MSVC,
macOS, Windows or native ARM64.
