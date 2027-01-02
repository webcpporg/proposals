# Commitment values and borrowed records

These tests exercise the public interfaces with caller-owned storage. The
codes refer to the original lines in the coverage review. All inputs are
stable during a call. A test only inspects a result after success.

## Expected behavior

| Case | Given | When | Then |
| --- | --- | --- | --- |
| G05 | A regular commitment that converts zero to an empty optional for another consumer | Authenticate a disclosed zero, a zero sibling or a computed zero parent | Zero remains present in every role and the proof verifies |
| G06, G07 | Leaves 1, 2, 2, 3 and an address operator that identifies equal payloads | Remove the first leaf and retain the first and third leaves in the same update | Coalescing keeps distinct positions for both twos. The new root is 43 and only the third leaf remains selected |
| G08 | An empty forest or an occupied one-leaf forest | Append zero as a batch, with or without a carry | The candidate equals the result of sequential appends, including occupancy. A zero-valued carry remains present |
| G09, G11 | Every nonempty selection of four leaves in a perfect tree | Merge each ordered pair and compare it with a cover derived independently from leaf masks | All 225 results have the exact targets and maximal untouched subtrees of the union |
| G10 | A record address operator that returns null for zero values | Verify a zero singleton and normalize repeated zero-valued leaves | The singleton authenticates. The normalized output keeps each distinct position exactly once |
| G16 | Two dense leaves in separate value and flag columns that outlive the writer | Validate the complete table, clear the right leaf between calls and restore it | Validation succeeds, reports a missing node before combining children, then succeeds again |

The decimal combiner used for forest checks computes ten times the left
value plus the right value. It gives 143 before removal and 43 afterwards.
The four-leaf union test uses distinct bits for leaves, so each subtree
can be identified by the set of leaves it covers.

## What failed and what changed

The tests in [algorithm_forest.cpp](source/test/algorithm_forest.cpp),
[multiproof.cpp](source/test/multiproof.cpp) and
[dense_test.cpp](source/test/dense_test.cpp) were run against the original
headers and the revised headers. GCC 14.2 and Clang 24.0.0git each reported
seven failed assertions for the forest and two for multiproofs with the
original headers. The dense validation and all 225 union cases already
passed. The revised headers passed all three executables on both compilers
with exceptions enabled and disabled. These were direct Linux x86-64 builds
with Boost 1.93, C++23, `-O0 -Wall -Wextra -Werror`. The builds without
exceptions added `-fno-exceptions` and WebCPP's `tools/throw_exception.cpp`.

* The optional conversion in G05 and G08 is a legal client operation.
  The value itself copies and compares normally. Previously, inserting
  zero into an empty forest could return success with a vacant peak.
  Pair verification and insertion beside an occupied peak could instead
  report a missing node. The forest now constructs each claim, auxiliary,
  computed parent, addition and carry inside an engaged optional.
* The address operators in G06, G07 and G10 are selected by
  argument-dependent lookup. The original code could skip a copy between
  distinct cells with equal values or lose a target by observing a null
  address. The forest overlay, proof lookup and proof normalization now
  use `std::addressof` for record identity.
* In G16 the owner keeps both columns in place. The reader survives the
  writer and observes the owner's externally synchronized changes. The
  existing missing-child check is necessary when an earlier parent is
  present and the right child has yet to be visited. The writer's
  `view()` contract now describes the permitted lifetime explicitly.

## Remaining guards

In the revised forest, authentication obtains two present values before
combining. Every expanded parent has both child positions in the ledger.
Coalescing preserves a representative of every position and contraction
preserves its original coordinate. The running carry starts occupied,
passes through a vacant peak unchanged and stays occupied on every
successful combination.

In a perfect tree the left and right lookups use the same predicate.
Validation accounts for every leaf through a target or a maximal
untouched subtree. Evaluating an old boundary against a finer union can
therefore stop at a record or descend into two children. Extracting a
subset only hides further branches. For each untouched sibling of the
union, the opposite child contains a target of at least one source.
That source had to supply the sibling during validation. The exhaustive
four-leaf test checks these properties on a small geometry. It cannot
establish them for all tree sizes.

## Focused coverage

The table counts executions of the guarded return statements in these
three executables only. GCC 14.2 compiled each test with `--coverage`.
Each run used fresh counters. The totals sum gcov JSON counts for the
same file and line across template instantiations. The original counts
include deliberately failing assertions. They remain separate from the
measurements for the revised headers.

| Case | Header | Original line | Original count | Revised line | Revised count |
| --- | --- | ---: | ---: | ---: | ---: |
| G05 | algorithm/forest.hpp | 621 | 3 | 627 | 0 |
| G06 | algorithm/forest.hpp | 813 | 1 | 819 | 0 |
| G07 | algorithm/forest.hpp | 828 | 1 | 834 | 0 |
| G08 | algorithm/forest.hpp | 913 | 1 | 919 | 0 |
| G09 | algorithm/multiproof.hpp | 196 | 0 | 197 | 0 |
| G10 | algorithm/multiproof.hpp | 261 | 1 | 262 | 0 |
| G11 | algorithm/multiproof.hpp | 623 | 0 | 624 | 0 |
| G16 | dense.hpp | 810 | 1 | 810 | 1 |

## Static checks

WASI SDK clang-format accepted the three headers and three test files.
Clang-tidy used the WebCPP configuration, `--target=wasm32-wasip2` and
`-fno-exceptions` on the same test translation units before and after
the change. The forest test had no reported diagnostics. The dense and
multiproof units retained 15 and 69 diagnostics respectively, including
instantiated header code. Each diagnostic matched a previous diagnostic
on the same source expression after accounting for paths and line numbers.
The historical run used local exemptions for two implicit conversions.
The current source contains no such exemptions. The [analyzer comparison](analyzer.md)
explains the overload behavior and tests it for both value categories.

## Supplemental checks of internal guards

The separate native [review control](controls/review_outcomes.cpp) tests
internal helpers in isolation. Its counts must stay separate from public
interface evidence. No callback writes to the workspace.

* Given a sorted ledger with an expanded parent and only one child, a
  search for the other child must return the missing-link sentinel.
  Contracting the parent must report a missing node before combining.
  Test both sides and a lookup past the last coordinate.
* Given a two-leaf cover with either leaf missing, evaluating the root
  must report a missing node without calling the parent. Supplying both
  leaves must give 12 and one call.
* Given the runtime edge count immediately below the reserved LOUDS
  boundary, the exact bit count must be two less than the sentinel.
  At and beyond the boundary, sizing must return the sentinel.
