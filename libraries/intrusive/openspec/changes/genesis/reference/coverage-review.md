# Reviewing the missing lines and decisions

This is the earlier COV review. Its tables use the files under
[evidence/review12/before](evidence/review12/before). For the current
source and client inventory follow [the REV review](review12.md).

A million borrowed strings can have a combined length larger than the address space.
Their characters can overlap. An authenticated leaf whose numerical value is zero
can likewise be an occupied record. Both distinctions matter when investigating a
return statement that never ran. This review changes the inputs and checks the
contract of the caller before drawing conclusions about reachability.

The acceptance scenarios are [COV-001 through COV-006](../specs/intrusive/spec.md).
The [decision](../design.md) keeps structural absence under the control of the
container. [Task 3.12](plan.md) separates ordinary tests, private invariant checks
and platform experiments. No test fabricates the length of a span, invalidates a
live traversal from a callback or substitutes an expected digest for a computation.

## Scope of the counters

The first column of each table below identifies a coordinate **before** the review.
Keep the [25 GCC returns](evidence/gcov-unobserved.txt) and
[15 missing LLVM outcomes](evidence/trie-outcomes.csv) with the
[original input manifest](evidence/review12/before/before.sha256). The populations differ.
GCC measured the installed library. The original LLVM query covered six headers.
One statement may appear in both tables or represent several decisions. The
numbers cannot be added.

The new [GCC totals](evidence/review12/before/gcc-all.csv) count a line once if any
instantiation reached it. Functions include template specializations. Graph arcs
belong to the compiler's control flow for each instantiation. The
[LLVM table](evidence/review12/before/clang-all.csv) adds true and false counts for each
header and start and end coordinate, across all programs. This is a source
outcome measure. It does not establish independent effects of individual
conditions or equivalence to all of GCC's arcs.

The [inventory](evidence/review12/before/inputs.sha256) covers 50 unit clients from
the Jamfile, ten prior controls, three new reviews, one Linux address-space
experiment and 31 programs checked against their expected output. One client
links two translation units. Each build uses its own working directory, fresh
counters and a separate exit check. Clang can export test files when its path
filter matches no instrumented header. The configuration-only and example
digest tests have no production records in that case. They still must run.
An empty export, a missing client, duplicates or changed inputs fail the run.

Read [the runtime checks](controls/review_outcomes.cpp),
[the external view cases](controls/review_views.cpp) and
[the traversal cases](controls/review_walk.cpp) alongside the public tests.
Some tests call internal functions with deliberately incomplete records.
A hit in such a test says that the guard works in isolation. It says nothing
about whether the public entry point can build the same state.

## GCC review by original line

See [generic values and records](commitment-regressions.md) for the failures
on the frozen headers, [the traversal argument](walk-invariants.md) for the
stack and geometry proofs and [the sizing argument](prefix-invariants.md) for
the LOUDS representation. All current misses remain visible in the
[raw list](evidence/review12/before/gcc-missing.txt).

| ID | Original header and line | Evidence on the candidate |
| --- | --- | --- |
| G01 | fold_hashes.hpp 106 | A hole in the ancestor scan returns invalid state at 148 in the internal stack test. A successful public push constructs the record first. |
| G02 | fold_hashes.hpp 186 | read_child rejects an empty top at 123 before invoking the lookup. Only the stack owner may modify the active prefix. |
| G03 | fold_hashes.hpp 197 | At the maximum ordinal, a child reports overflow at 127 even if the child is cyclic or the stack is full. An exhausted lookup succeeds. |
| G04 | fold_hashes.hpp 220 | reduce rejects an absent parent at 137 without invoking the reducer. Only completed children are removed during a valid fold. |
| G05 | forest.hpp 621 | The internal return at 627 remains unobserved. Claims, supplied siblings and computed parents construct the optional in place. A user conversion formerly discarded a valid zero. |
| G06 | forest.hpp 813 | A sorted, incomplete internal ledger tests a missing key inside the range and past the end at 819. Actual coalescing uses object addresses even for equal payloads. |
| G07 | forest.hpp 828 | The same ledger omits each child in turn. Contraction fails at 834 with zero parent calls. Public authentication only expands a complete pair. |
| G08 | forest.hpp 913 | The return at 919 remains unobserved. The carry starts engaged and stays engaged after promotion or successful combination. Zero batches now equal individual appends. |
| G09 | multiproof.hpp 196 | The return at 197 remains unobserved. A valid perfect parent has both children or neither. The earlier left test already handles a leaf. |
| G10 | multiproof.hpp 261 | Evaluating two incomplete covers directly reaches 262 before combining. Public checks also recover zero-valued records whose address operator returns null. |
| G11 | multiproof.hpp 623 | The return at 624 remains unobserved. At least one validated source owns each auxiliary needed by the union. All 225 ordered pairs of nonempty four-leaf subsets agree with independent masks. |
| G12 | visit_graph.hpp 163 | A preoccupied destination at the root or child reaches 189 without consuming its record. The walk restores colors and supports retry. |
| G13 | visit_graph.hpp 255 | prepare_edge detects an absent active frame at 155 in isolation. A normal walk owns every active record until pop. |
| G14 | cursor.hpp 180 | The shared ordinal check in fold_hashes.hpp at 98 sees the numeric maximum. With a real cursor the parent already consumes one unit of the finite entry budget. |
| G15 | cursor.hpp 181 | The common failure path at 176 and 177 stops progress. Capacity and ordinal have separate numeric tests, and the public budget test checks visitor counts. |
| G16 | dense.hpp 810 | The external owner removes the right child after the writer ends, between two validation calls. Validation reaches 810, and succeeds again after restoration. |
| G17 | geometry.hpp 243 | The lower-scale endpoint of a distinct pair cannot be the root. The shared nonroot step replaces a redundant check. The public checks remain. Test all 5,214 small pairs and maximum extents. |
| G18 | graph.hpp 261 | connection_error at 126 rejects the numeric bound for two incidences before linking. Creating that many simultaneous live edge objects would exceed available addresses. |
| G19 | mmr.hpp 226 | mmr_append_error at 56 rejects the count before a capacity check. A table that large is unrepresentable. Test exact fit and one missing record numerically. |
| G20 | snapshot.hpp 133 | reservation_error at 57 checks remaining generations for one and 64 reservations. The test uses counts and a separate live rollback case. |
| G21 | succinct.hpp 224 | The native return at 236 remains unobserved. L3 reaches the edge limit through the plain builder on all three wasm32 targets. |
| G22 | succinct.hpp 263 | The native return at 275 remains unobserved. The same L3 calls propagate the rejected edge to the caller without publishing an image. |
| G23 | succinct.hpp 291 | The return at 304 requires more than SIZE_MAX / 4 real string views. The descriptor array alone exceeds the address space. L5 and the numeric helper cover the arithmetic. |
| G24 | succinct.hpp 300 | The Linux experiment reaches 313 on a real overlapping corpus. Shortening the last window by one byte succeeds. L1 and L2 also check the wasm32 builder. |
| G25 | succinct.hpp 837 | The native return at 851 requires at least 2^63 - 1 label bytes. L4 checks an actual 2,147,483,647-byte binding in Node and rejects an invalid shorter image separately. |

## Clang review by original condition

The [matched subset](evidence/review12/before/clang-prefix.csv) retains exactly the original
15 clients. [Adding only the Linux limit](evidence/review12/before/clang-prefix64.csv)
and [then the new controls](evidence/review12/before/clang-prefix-plus.csv) shows the
contribution of the probes. Rewriting a loop or resolving a choice at compile
time changes the number of expressions that LLVM instruments.

| ID | Original position and missing result | Treatment |
| --- | --- | --- |
| C01 | bucket_tree.hpp 267:20 true | A split cannot request zero nodes. Planning and admission now share the packed link count. Test zero, one and a split one link short. |
| C02 | bucket_tree.hpp 411:20 false | The old loop tested literal true. Search now stops explicitly at the consumed prefix. Check exact and longest misses, including the empty key. |
| C03 | bucket_tree.hpp 680:43 true | link_stride belongs to the sizing trait. Instantiate both packed and direct tables and verify their link requirements. |
| C04 | bucket_tree.hpp 682:13 true | The smaller of the index maximum and host maximum determines the bound. Check both widths and preserve the reserved sentinel. |
| C05 | bucket_tree.hpp 691:40 false | The scratch bound depends only on types and the bucket limit. Test both sides of the compile-time fit check separately from the runtime node count. |
| C06 | radix.hpp 735:16 false | Rightmost descent needs an existing child or root. Empty end has no predecessor. Keep the defensive sentinel check at 737. |
| C07 | radix.hpp 827:32 false | A decrementable terminal cursor must have a predecessor. Traverse across a structural fork, stopping before decrementing begin. See 833. |
| C08 | radix.hpp 1002:74 false | A non-end position of one query has one owner. Compare independent copies within that query and aliased values. See 1012. |
| C09 | succinct.hpp 223:17 true | L3 reaches the edge cap. A numeric native test also checks both sides of louds_bits. See G21. |
| C10 | succinct.hpp 261:24 true | L3 propagates the failure. See G22. |
| C11 | succinct.hpp 290:13 true | The workspace count operation overflows before a descriptor array of this length could exist. See G23. |
| C12 | succinct.hpp 299:17 true | The 64-bit overlapping-window test covers this outcome with live storage. See G24. |
| C13 | succinct.hpp 474:12 false | Reaching node E requires at least E edges. The parser rejects extra edges during the degree scan. Keep the final equality at 490. |
| C14 | succinct.hpp 613:16 false | The previous loop had a constant condition. Check exhaustion of the next-step search and a matching internal terminal with descendants. |
| C15 | succinct.hpp 836:13 true | L4 exercises binding at the wasm32 boundary. See G25. |

For the wider population, [each residual coordinate](evidence/review12/before/decisions.csv)
has its expression, missing direction, rationale and suggested check. Eleven
are assertions, ten follow from structural invariants, three would require an
iterator operation outside its domain and one tests literal true. The
[LLVM listing](evidence/review12/before/folded.log) reports a folded alternative for
each of two defaulted comparisons. Four more outcomes depend on extents,
including three checked on wasm32. This is an audit of observed counters,
not a formal proof that every implementation path is correct.

## How large inputs fit

The [Linux control](controls/succinct_limits64.cpp) reserves a mapping of
16 TiB plus 3 MiB minus three bytes in a separate process. It creates 2^20 distinct,
ordered windows of 2^44 bytes each. The start advances three bytes at a time.
The first three bytes of each window identify it uniquely. Planning
reads those prefixes and needs 16 MiB of descriptors and 32 MiB of scratch,
plus two guard words. The mapping is virtual. The program does not build
a suffix buffer or touch 16 TiB of physical memory. If reservation fails
the campaign fails explicitly. Use a suitable LP64 Linux host.

The [native log](evidence/review12/before/limits64.log) checks a mathematical total
of 2^64 bytes and then 2^64 - 1. The latter needs 1,052,688 labels and
18,446,744,073,706,405,887 tail bytes. Neither adjacent guard changes.
The [wasm32 log](evidence/review12/before/wasm32.log) records 13 separate limit
checks. Their execution does not increase a native counter.

## Native measurements

Both campaigns used Linux x86-64, Boost 1.93, libstdc++, C++23, no
exceptions, warnings as errors and no optimization. Each measurement
starts with empty counters. GCC 14.2 and Clang 24.0.0git used the same
client inventory. In the per-compiler logs the name before each pass is
the executable, not a count of assertions.

| GCC population | Lines | Functions or specializations | Arcs |
| --- | ---: | ---: | ---: |
| [50 units](evidence/review12/before/gcc-units.csv) | 4,302 / 4,451 | 3,710 / 3,804 | 9,845 / 14,176 |
| [Same 60 clients as the earlier expanded run](evidence/review12/before/gcc-extended.csv) | 4,443 / 4,455 | 4,103 / 4,268 | 11,287 / 16,864 |
| [64 with new controls](evidence/review12/before/gcc-supplemented.csv) | 4,447 / 4,455 | 4,159 / 4,343 | 11,545 / 17,514 |
| [95 including the examples](evidence/review12/before/gcc-all.csv) | 4,447 / 4,455 | 4,539 / 4,743 | 12,521 / 19,158 |

The original 60-client run reached 4,387 of 4,412 lines. The revised
tests, helpers and instantiations changed the denominator. The four
additional controls reach G06, G07, G10 and G24. The 31 programs add
instantiations and no further installed header lines. The separate
[example header report](evidence/review12/before/gcc-examples.csv) uses only
the 50 units and 31 programs.

| LLVM population | Observed outcomes | Missing |
| --- | ---: | ---: |
| Earlier six headers, 15 clients | 967 / 982 | 15 |
| Revised six headers, 15 clients | 960 / 970 | 10 |
| Add the LP64 experiment | 961 / 970 | 9 |
| Include the three review controls | 962 / 970 | 8 |
| [All headers, 60 clients](evidence/review12/before/clang-extended.csv) | 2,289 / 2,378 | 89 |
| [All headers, 64 clients](evidence/review12/before/clang-supplemented.csv) | 2,347 / 2,378 | 31 |
| [All headers, 95 clients](evidence/review12/before/clang-all.csv) | 2,347 / 2,378 | 31 |

Inspect the [GCC log](evidence/review12/before/gcc.log), [Clang log](evidence/review12/before/clang.log)
and [failed assertions](evidence/review12/before/regressions.log) separately. No
failing run contributes to these counters. A successful numeric preflight
test does not contribute a hit at a different call site.

## Release comparison

[The driver](controls/coverage_codegen.cpp) checks the same eleven operations
against the two header trees. Each operation has a stable C linkage name for
the disassembler. Both sides are C++23 clients using unsigned values and a
small ordered combiner. The [independent C17 control](tree-comparison.md)
is a different study using a real digest provider.

The build uses separate translation units, optimization level 3, NDEBUG,
no exceptions or RTTI, function and data sections, and no link-time
optimization. GNU ld retains sections from the selected entry point with
relocations. The [CSV](evidence/review12/before/assembly.csv) gives entry bytes,
retained text bytes, instruction, call and jump counts and listing hashes.
These counts include local support for error categories where retained.
They exclude code in external libraries. A static call site can execute
many times or never. Listing equality checks instructions and relocations
within a compiler, without making claims about runtime speed.

| Operation | GCC retained bytes before / after | Clang retained bytes before / after |
| --- | ---: | ---: |
| Workspace words | 33 / 33 | 648 / 648 |
| Packed links | 38 / 38 | 644 / 644 |
| Direct links | 27 / 27 | 648 / 648 |
| Lowest common ancestor | 311 / 268 | 177 / 152 |
| Insert graph edge | 152 / 181 | 995 / 787 |
| Publish snapshot leaf | 108 / 122 | 790 / 797 |
| Append MMR history | 368 / 392 | 1,150 / 1,122 |
| Verify forest | 7,610 / 7,610 | 7,525 / 7,525 |
| Verify multiproof | 9,526 / 9,526 | 5,939 / 5,939 |
| Extend forest | 10,266 / 10,265 | 10,709 / 10,709 |
| Fold children | 307 / 302 | 1,170 / 1,384 |

Eleven of the 22 before and after listing pairs match exactly. Both
compilers preserve the three sizing probes and both verification probes.
Clang also preserves the forest update. The arithmetic choices remain
static. Live capacity, occupancy, callbacks and error propagation can
still require code. The ancestor loop saves 14 instructions on GCC and
ten on Clang.

On Clang the fold entry shrinks from 606 to 481 bytes, but a separate
339-byte push operation makes the retained total grow by 214 bytes.
The new code checks occupancy before overwriting a destination and
retains the priority of ordinal overflow. The historical
[layout study](layout-assembly.md) uses other clients and an earlier
baseline. Its postorder append byte counts should be compared within
that study only.

## Build provenance

The [B2 inputs](evidence/review12/before/b2-inputs.sha256) and the
[final build inputs](evidence/review12/before/tries-build.sha256) differ in one header.
After those runs, the documentation build identified ten undocumented
members in the private bucket sizing helper. The [entire difference](evidence/review12/before/comments.diff)
contains only comments. The two native coverage measurements, the assembly
comparison and the sanitizer campaign used the documented header. The
WebAssembly rows cover thirteen affected unit programs with exceptions
enabled and disabled on each target. The native B2 population includes
63 standalone headers, 50 unit programs in both modes and 31 examples.

The [sanitizer log](evidence/review12/before/sanitizers.log) identifies all thirteen
affected unit programs and the three review controls. Each ran on Linux
with GCC at `-O0 -fno-exceptions -fno-omit-frame-pointer -no-pie
-fsanitize=address,undefined`, leak detection enabled and termination on
the first error. The large virtual mapping ran separately. Instrumentation
needs its own address space. The [walk](walk-invariants.md),
[commitment](commitment-regressions.md) and [prefix](prefix-invariants.md)
reviews describe the scope and outstanding diagnostics of static analysis.

## Historical reproduction

Use the toolchains and Boost include directory from [validation](validation.md).
Set WEBROOT to the superproject, BOOST_INCLUDE to the directory containing
boost, and PROFILE_RT to the native Clang profile archive matching the
compiler. Use an empty output directory and the frozen include directory
whose filenames begin with webcpp. The Linux experiment requires the
virtual address range documented above.

```sh
python3 -B controls/native_coverage_test.py
python3 -B controls/coverage_review_test.py
python3 -B controls/native_coverage.py gcc "$out/gcc" -j 2
python3 -B controls/native_coverage.py clang "$out/clang" -j 2
python3 -B controls/coverage_codegen.py "$before/include" "$out/assembly"
python3 -B controls/coverage_review.py
```

The last command checks the recorded results, independently of the new
output directory. Compare the GCC files named units, extended, supplemented,
examples and gcc with their prefixed counterparts here. The last one is
stored as gcc-all. The Clang exports retain their base names with a clang-
prefix. Raw binary profiles and build products stay outside the proposal.
The command also checks [the B2 rows](evidence/review12/before/b2.csv). These
come from the superproject XML reader after the official report succeeds.
Only selected, successfully built checks enter the targeted WebAssembly
table. A declared target with no build cannot count as a pass.
