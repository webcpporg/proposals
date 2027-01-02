# From an occupied zero to a checked tree

The [twelve acceptance scenarios](../specs/intrusive/spec.md) follow
[design decision D14](../design.md). Start with a small example of the difference
between a structural test and a value comparison. A tree stores the value zero
in a live slot. A user overload of logical negation can classify that value as
empty. For a class template, the associated namespaces used for lookup include
those of its type arguments. An overload in the value's namespace can therefore
participate even when the expression names the wrapper. A deleted overload can
also prevent compilation.

## How the contract is exercised

| ID | Question | Evidence |
|---|---|---|
| REV-001 | Which operation tests a slot? | [Forest state](source/include/webcpp/intrusive/algorithm/forest.hpp) checks engagement explicitly. Two engaged peaks compare their values. Different engagement cannot compare equal. |
| REV-002 | Can the caller's operator change the result? | [Eight original failures per compiler](evidence/review12/regressions.log) cover left and right zero claims, updates, contraction, equality and dense reads. [Permanent tests](source/test/structural_state.cpp) also exercise a deleted result operator. |
| REV-003 | Does the distinction carry over to other structures? | The same test exercises the cache, snapshots and MMR. The [reviewed files](evidence/review12/headers.txt) include algorithms with user-defined results, optional frames and external payloads. Boolean predicates on values retain their domain semantics. |
| REV-004 | What proves a child exists? | [Geometry](source/test/geometry_test.cpp) checks the pair from a single parent, both projections, inverses and the maximum representable shape. The dense and proof paths consume one checked pair. |
| REV-005 | Can two validated proofs omit the same required boundary? | The union invariant normally precludes that case. [Boundary tests](source/test/multiproof.cpp) exercise ordered lookup on the left, right, both equal, both conflicting, a gap and empty inputs, without corrupting a live proof. |
| REV-006 | Does planning need a visit for every byte? | [Long suffix](source/test/succinct.cpp), [2,048 subsets](controls/prefix_subsets.cpp), [independent run](evidence/review12/subsets.log), [performance](sizing-bench.md). |
| REV-007 | Where does an extent cease to fit? | [Numeric tests](source/test/succinct.cpp) cover the last valid size, the first overflow and capacity precedence. [Real LP64 inputs](controls/succinct_limits64.cpp) exercise logical counts through overlapping views. |
| REV-008 | Is an absent internal slot diagnosed? | [Isolated handler](controls/slot_diagnostics.cpp) and [observations](evidence/review12/diagnostics.log). A live zero returns normally. Empty and reset optionals reach the specified assertion, then the handler exits immediately. |
| REV-009 | Which part is decided during translation? | [Traits](individual-traits.md), [free algorithms](individual-algorithms.md), [sequence components](source/test/sequence.cpp) and compile-time arithmetic. |
| REV-010 | Did an abstraction add machine code? | [Release clients](controls/coverage_codegen.cpp), [listings and size digests](evidence/coverage/assembly.csv), [compiler log](evidence/coverage/assembly.log). |
| REV-011 | What ran? | [GCC](evidence/coverage/gcc.log), [Clang](evidence/coverage/clang.log), [B2](evidence/coverage/b2.csv) and the [separate sanitizer run](evidence/coverage/sanitizers.log). |
| REV-012 | What did the counters miss? | [True and false counts](evidence/coverage/clang-all.csv), [outcome decisions](evidence/coverage/decisions.csv) and [unobserved GCC lines](evidence/coverage/gcc-missing.txt). |

The [first experiments](evidence/review12/regressions.log) use the source
locations of each test at the time of the experiment. The deleted operator
was added after the eight runtime failures. The final positive cases run in
the ordinary test suite. The new trait and algorithm clients characterize
operations that already worked on the frozen headers.

## What is a safe shortcut?

After sorting and duplicate rejection, an interval describes all records with
a particular prefix. Processing its terminal consumes a record equal to that
prefix. The remaining records extend it. If only one remains, every later
edge in that suffix is unary and there is exactly one more terminal and one
more leaf. In the plain sizing pass we can count all those edges with one
subtraction and one checked addition. The writing pass must still emit the
symbols, topology and record. The tail representation keeps its own rule.
The fixed prefix-set oracle enumerates every distinct nonempty byte prefix and
counts the maximal ones independently. For the empty dictionary the root is a
structural leaf.

A LOUDS topology with E edges has 2E + 1 bits. The all-ones size denotes
failure, so the largest encodable E is floor(SIZE_MAX / 2) - 1. Check a
suffix against the remaining budget before adding it. Scratch uses four
words per key. The arithmetic test takes counts and can exercise values that
no valid span of string views could describe on the test host. Neither a
fabricated view nor an out-of-bounds pointer is needed. [LP64](evidence/coverage/limits64.log)
and [Wasm32](evidence/coverage/wasm32.log) test different physical limits.

## Reading the release comparison

The caller and driver are separate translation units. The same C++23 client
uses the pair query when present and otherwise reads both projections. It
returns the XOR of the child indices so that both results are observable.
Every other client has the same spelling for both revisions. All four drivers
must pass before comparing their listings. The harness retains the local text
reachable from each entry by relocation, including any outlined callee.
Counts are static. A call site in a loop may execute many times. Instructions
include alignment padding. External library bodies are outside these totals.

| Compiler | Entry | Text bytes | Instructions | Calls | Jumps | Same listing |
|---|---|---:|---:|---:|---:|---|
| gcc | work_words | 33 → 33 | 6 → 6 | 0 → 0 | 0 → 0 | yes |
| gcc | packed_links | 38 → 38 | 10 → 10 | 0 → 0 | 1 → 1 | yes |
| gcc | dense_links | 27 → 27 | 7 → 7 | 0 → 0 | 0 → 0 | yes |
| gcc | ancestor | 268 → 268 | 77 → 77 | 0 → 0 | 12 → 12 | yes |
| gcc | insert_edge | 181 → 181 | 45 → 45 | 0 → 0 | 4 → 4 | yes |
| gcc | insert_leaf | 122 → 122 | 35 → 35 | 0 → 0 | 2 → 2 | yes |
| gcc | add_history | 392 → 392 | 108 → 108 | 1 → 1 | 12 → 12 | yes |
| gcc | verify_peak | 7610 → 7606 | 1737 → 1737 | 15 → 15 | 246 → 246 | no |
| gcc | verify_cover | 9526 → 9511 | 2202 → 2174 | 101 → 101 | 382 → 376 | no |
| gcc | extend_peak | 10265 → 10261 | 2321 → 2323 | 18 → 18 | 340 → 340 | no |
| gcc | fold_children | 302 → 302 | 85 → 85 | 0 → 0 | 18 → 18 | yes |
| gcc | paired_indices | 88 → 90 | 26 → 27 | 0 → 0 | 4 → 4 | no |
| gcc | equal_peaks | 128 → 160 | 49 → 57 | 2 → 2 | 9 → 8 | no |
| gcc | plan_dictionary | 2748 → 2870 | 663 → 686 | 6 → 6 | 93 → 97 | no |
| clang | work_words | 648 → 648 | 205 → 205 | 9 → 9 | 22 → 22 | yes |
| clang | packed_links | 644 → 644 | 204 → 204 | 9 → 9 | 22 → 22 | yes |
| clang | dense_links | 648 → 648 | 205 → 205 | 9 → 9 | 22 → 22 | yes |
| clang | ancestor | 152 → 152 | 44 → 44 | 0 → 0 | 5 → 5 | yes |
| clang | insert_edge | 787 → 787 | 241 → 241 | 9 → 9 | 22 → 22 | yes |
| clang | insert_leaf | 797 → 797 | 247 → 247 | 10 → 10 | 25 → 25 | yes |
| clang | add_history | 1122 → 1122 | 327 → 327 | 10 → 10 | 36 → 36 | yes |
| clang | verify_peak | 7525 → 7525 | 1868 → 1868 | 23 → 23 | 184 → 184 | yes |
| clang | verify_cover | 5939 → 5939 | 1604 → 1604 | 98 → 98 | 235 → 235 | yes |
| clang | extend_peak | 10709 → 10725 | 2568 → 2572 | 32 → 32 | 276 → 275 | no |
| clang | fold_children | 1384 → 1384 | 391 → 391 | 14 → 14 | 46 → 46 | yes |
| clang | paired_indices | 79 → 79 | 24 → 24 | 0 → 0 | 3 → 3 | yes |
| clang | equal_peaks | 191 → 191 | 49 → 49 | 0 → 0 | 4 → 4 | yes |
| clang | plan_dictionary | 2563 → 3151 | 698 → 827 | 17 → 18 | 79 → 95 | no |

The GCC pair client now has a second materialization of the error sentinel.
The index arithmetic still ends with the same trailing-zero count, shift,
subtraction, addition and XOR. Clang produces identical listings for that pair.
Peak equality on GCC retains two calls to the same population-count helper.
Both versions inspect live slots. The explicit comparison costs 32 text bytes
here. For dictionary planning Clang keeps a 123-byte entry but emits an
additional local helper. The [timing study](sizing-bench.md) shows why text
size alone does not predict elapsed time. The shortcut benefits long unique
suffixes and costs time on short sorted inputs. Neither compiler needs a
virtual call to select a representation.

## Coverage populations

Linux x86-64, C++23, -O0, exceptions off, Boost 1.93. Keep each program
in a separate directory. Reject a missing or duplicate execution. GCC 14.2
uses gcov JSON. Clang 24 uses LLVM source coverage. Both builds completed
with warnings as errors. The [previous measurement](coverage-review.md)
has its own copies of the evidence. For the middle row we selected the
same program names from the current counters. Individual programs can have
new assertions and the implementation can have new executable lines.

| Roster | GCC lines | GCC function instances | GCC arcs taken | LLVM outcomes |
|---|---:|---:|---:|---:|
| Before, 95 programs | 4,447/4,455 (99.8204%) | 4,539/4,743 (95.6989%) | 12,521/19,158 (65.3565%) | 2,347/2,378 (98.6964%) |
| Revised, same 95 names | 4,472/4,475 (99.9330%) | 4,548/4,752 (95.7071%) | 12,470/19,002 (65.6247%) | 2,368/2,392 (98.9967%) |
| Revised, 98 programs | 4,476/4,478 (99.9553%) | 4,853/5,092 (95.3064%) | 13,285/20,414 (65.0779%) | 2,369/2,392 (99.0385%) |

The last row adds structural_state, individual_traits and individual_algorithms.
The 98 clients comprise 53 ordinary units, 14 supplementary controls and
31 examples. The incremental comparison uses [GCC](evidence/coverage/gcc-matched.csv)
and [LLVM](evidence/coverage/clang-matched.csv). The additional clients introduced
340 more function instances and called 305 more. The number of observed
instances went up while the percentage went down. A source line may have
been executed by just one instance. GCC counts control-flow arcs separately
in the generated functions. LLVM combines branch counts for matching
source coordinates and counts each true and false result separately.
Neither metric establishes independent Boolean effects or full specification
coverage. The [individual declaration checks](evidence/review12/individual.log)
are a third kind of evidence. They do not add execution hits.

## Reconciliation of the eight GCC lines

| Old location | Current evidence |
|---|---|
| forest.hpp 627 | Line 640 remains unobserved. Claims and disclosed siblings enter as engaged optionals. Each successful reduction stages an engaged parent. Failure exits before enqueueing. Retain the missing-node return for future changes to staging. |
| forest.hpp 919 | Line 932 remains unobserved. New leaves enter engaged. An absent older peak leaves the current carry untouched. Each successful combine creates an engaged successor. Keep this check on the new peak. |
| multiproof.hpp 197 | The right-only error case was impossible after finding the left child in this shape. The paired query rejects leaves and out-of-domain positions together. |
| multiproof.hpp 624 | read_boundary reports missing_node on empty lists and a gap between records. Independent tests also cover overlap and conflict. |
| succinct.hpp 236 | The remaining edge budget is one too small for the last suffix of the overflowing LP64 input. |
| succinct.hpp 275 | The public plan returns the propagated overflow. The successor of the last encodable count also fails with intact guards. |
| succinct.hpp 304 | Numeric preflight rejects a count one greater than the maximum number of four-word records. The test needs no oversized span. |
| succinct.hpp 851 | The binding preflight rejects the first invalid label count. A separate Emscripten case binds an actual large label column. |

## Reconciliation of the 31 LLVM outcomes

[Transition ledger](evidence/coverage/transition.csv) links each previous
coordinate to its surviving coordinate or the evidence that resolved it.
The roster below is the complete set left in the new measurement. Eleven
are internal assertion failures, six follow from invariants, three fall
outside iterator domains, two are [marked Folded](evidence/coverage/folded.log)
and one is a constant loop condition. None is subtracted from the totals.

| File and coordinate | Missing | Why | Next safe check |
|---|---|---|---|
| algorithm/fold_hashes.hpp 236:9 | false | read_child already checked the top and callbacks may not change the frame span. | Keep the direct missing-frame test and verify cleanup after callback errors. |
| algorithm/forest.hpp 608:16 | false | The condition of the witness loop is the literal true. The pending cursor and errors terminate it. | Check empty and exhausted cursors and errors separately. |
| algorithm/forest.hpp 639:17 | true | Each accepted first child comes from an in-place claim or sibling or successful parent. | Pass zero commitments in all three roles and propagate missing reads. |
| algorithm/forest.hpp 639:50 | true | The same construction rule holds for the other ordered child. External slots are exclusive. | Mirror zero-valued witnesses and check the order of each carry. |
| algorithm/forest.hpp 931:21 | true | The running carry starts engaged. An empty old peak preserves it and each successful combine constructs its successor in place. | Compare zero batches to sequential append with and without carries. |
| algorithm/sequence.hpp 189:84 | false | Clang attributes member comparisons to a single defaulted equality token. The explicit range mismatch branch has both outcomes. | Observe each field mismatch at runtime and in constant evaluation. Compare the Folded annotation of llvm-cov show. |
| algorithm/visit_graph.hpp 288:9 | false | prepare_edge returns true only for a live top with a remaining edge. No callback runs before this assertion. | Keep the missing-top test and check that a failed observer restores active colors. |
| dense.hpp 768:20 | false | The dirty-node filter asserts slot validity on positions drawn from the bound geometry. | Check that each position round-trips through both layouts. |
| dense.hpp 804:17 | false | Every internal position in the validated shape has a pair. The loop enumerates precisely those odd indices. | Validate parents on complete trees and trees with an explicit padded fringe. |
| dense.hpp 807:21 | true | In-order validation would have rejected a missing left child at its earlier visit in an unchanged table. | Test a missing left child at its own visit and a missing right child at its parent. |
| dense.hpp 854:13 | false | The private writer receives only bound leaf, ancestor or recomputation positions with valid layout offsets. | Exercise both layouts at the first and last leaves and reject out-of-range edits. |
| frontier_iterator.hpp 146:9 | false | Each occupied bit denotes a live peak. Dereference requires an unchanged table and a current position. | Compare iteration with occupied bits after every append and reacquire after edits. |
| frontier_iterator.hpp 210:83 | false | The defaulted comparison shares a source coordinate across members. Traversal already compares equal and distinct levels. | Check copied positions and end comparisons within one unchanged range. |
| radix.hpp 737:16 | false | A legal reverse descent starts at a nonempty root or a present sibling and ends at a leaf before the sentinel. | Decrement a nonempty end and cross a branch with a left sibling. |
| radix.hpp 833:32 | false | A decrementable record cursor reaches a previous terminal before the sentinel, even across structural splits. | Retreat from a nonempty end to the first terminal and stop there. |
| radix.hpp 1012:74 | false | The same-query comparison requires one binding, so equal non-end slots cannot have different owners. | Compare independent copies and different terminals that alias one record within a query. |
| snapshot.hpp 132:42 | false | Only the owning fixed pool issues its opaque slot indices. Reclamation changes liveness or generation without resizing the pool. | Keep null, foreign, reclaimed and reused identity checks without forging an index. |
| sparse.hpp 326:17 | false | Publication starts only after the leaf and every occupied ancestor have staged candidates. | Inject a parent failure and check that no staged value is published. |
| sparse.hpp 617:13 | false | The leaf or the preceding successful ascent has already staged the child candidate, including on erasure. | Check insertion, erasure and failure at each parent height. |
| sparse.hpp 655:13 | false | A valid primary cursor dereferences an occupied record and skips released slots. | Walk the unchanged primary range in both directions after slot reuse. |
| sparse.hpp 670:20 | false | The live-slot filter checks engagement before the range transform reads a value. | Check node and leaf ranges with holes after erasure. |
| succinct.hpp 528:12 | false | Reaching node E requires at least E edges and the child parser rejects every edge beyond E. | Reject truncated and overfull degree sequences and check the terminal count separately. |
| trees/iterator.hpp 25:9 | false | MMR prefixes and compressed tree records or staged candidates must be engaged before read_slot dereferences them. | Separate handler exits 86 on a missing or released slot before dereference. Keep those processes out of normal coverage. |

## Reproduce the review

Start in the reference folder. Set WEBROOT and BOOST_INCLUDE to the local
project and Boost headers. PROFILE_RT must identify the matching host
profiling archive. The frozen source folder contains include/ and matches
the [baseline manifest](evidence/coverage/before.sha256). The [REV-012 manifest](evidence/coverage/b2-inputs.sha256) identifies the
source for this earlier review. The [ELM review](elements.md) records
the current campaign separately.
Use an empty output directory. The Linux virtual mapping experiment needs
a host that supports sparse address reservations. A failed reservation
fails the test.

~~~sh
python3 -B controls/individual_review.py --self-test
python3 -B controls/slot_diagnostics.py
python3 -B controls/coverage_codegen.py "$before/include" "$out/assembly"
python3 -B controls/native_coverage.py gcc "$out/gcc" -j 2
python3 -B controls/native_coverage.py clang "$out/clang" -j 2
python3 -B controls/succinct_limits.py --webcpp "$WEBROOT" --boost "$BOOST_INCLUDE" --plain
python3 -B controls/succinct_limits.py --webcpp "$WEBROOT" --boost "$BOOST_INCLUDE" --labels --targets emscripten
python3 -B controls/coverage_review_test.py
python3 -B controls/coverage_review.py
~~~

The last command checks the stored evidence. See [build validation](validation.md)
for the independent B2 debug and release lanes, web relinking and browser
control. The [sizing benchmark](sizing-bench.md) records trial order,
batch sizes, timing limitations and results on short keys.

## Static analysis scope

The format check covered 18 implementation headers, seven unit sources
and five standalone controls. The [diagnostic review](evidence/review12/tidy-review.log)
covers the twelve translation units and project headers seen by those
units. It groups diagnostics by path, line and check, then matches unchanged
lines to the frozen source. No diagnostic was located on an added or
modified line in that comparison. The 111 distinct diagnostics on
untouched lines failed the warning check for that snapshot. See the
[later full analysis](analyzer.md#tests-and-replay) for the current candidate.
They include const qualification, initializer syntax and unchecked-optional
diagnostics that require inspection of the surrounding preconditions.
The location comparison does not establish their cause or prove the
diagnostics harmless. No lint suppression was added.
