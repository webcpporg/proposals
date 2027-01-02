# Prefix sizing and traversal invariants

The identifiers below follow the fifteen unobserved directions in the
[original Clang report](trie-outcomes.md), in source order. They identify
obligations across edits. Old coordinates describe that run only. The
tests use real backing objects, legal iterator operations and arithmetic
on counts. A numeric check at the limit does not establish execution of
a branch requiring an array of that length.

## Expectations before implementation

* **C01, C03, C04, C05.** A packed tree with zero or one node needs no
  links. Every additional node needs one. A direct row needs 256 links
  even at the root. The sizing operation and the admission check for a
  split must agree. With one link missing, a failed split preserves the
  first record. The maximum usable node count respects the reserved
  index value, native size and each column's byte extent. The scratch
  column must fit even for a budget of zero nodes. Test both layouts,
  narrower and full-width indices and the last fitting scratch size.
* **C02.** A bucket search examines the key before shortening it. A
  longest-prefix miss at the consumed prefix stops there, including a
  zero-length prefix. An exact lookup never shortens the query.
* **C06, C07, C08.** From a nonempty end, reverse iteration finds the
  last terminal. A previous terminal can lie across a branch with no
  record. Copies of a common-prefix iterator advance independently and
  compare by position even if two records alias. Compare only positions
  of the same query. Never decrement a beginning or an empty end.
* **C09, C10, C15.** With E labels, a LOUDS image occupies 2E + 1 bits.
  The all-ones length is reserved. Check the last valid extent, the
  first invalid extent and the largest size without overflowing the
  arithmetic. The sizing walk must stop before accepting a bad edge
  and propagate overflow. Binding must reject a bad extent before
  reading any column. The [wasm32 checks](succinct-limits.md) provide
  separate public-boundary evidence for the walk and binder.
* **C11, C12.** The workspace uses four words per key. Check the
  arithmetic boundary through the public count API and the same
  calculation used for static and runtime planning. A short workspace
  fails before publishing output. The independent running sum of key
  lengths must still reject overflow before adding the next length.
* **C13, C14.** A valid breadth-first encoding consumes exactly E labels.
  Reject too few or too many edges and a mismatched terminal count.
  Search stops at a matching record or at exhaustion. Test both outcomes
  on an internal terminal and a descendant.

The changes must preserve all public signatures, borrowing rules, error
categories and failure atomicity. These tests supplement the existing
dictionary, traversal, malformed image and allocation cases.

## Changes and checks

The [bucket sizing policy](source/include/webcpp/intrusive/bucket_tree.hpp)
computes the strides, scratch feasibility and index bound once per
configuration. Packed admission and planning use the same count of
incoming links. Direct admission divides the available link span before
comparison, since an external arena may have fewer rows than nodes.
The exact and longest-prefix searches share a loop with an explicit
stop at the consumed prefix.

The [radix cursor](source/include/webcpp/intrusive/radix.hpp) keeps its
sentinel checks. The rightmost descent starts at a nonempty root or an
existing left sibling. Decrementing a record iterator may skip structural
nodes and must have a predecessor. Equal non-end positions in a single
query necessarily have the same owner. None of these facts authorizes
a test to decrement a beginning or compare unrelated queries.

In [the succinct implementation](source/include/webcpp/intrusive/succinct.hpp),
`louds_bits` checks the edge count before doubling it. The sizing walk
checks the next edge while the current count is still representable.
The binder checks the same function before reading the input. The
workspace helper uses the sentinel because four times a representable
count cannot equal an odd maximum. It serves static images, dynamic
plans and the numeric workspace interface. The final edge equality
remains a defensive check. To reach node E the parser must have seen at
least E edges and it rejects any extra edge in the degree scan. The
cursor now expresses exhaustion as the result of its next step.

## Local test record

**Red.** With the original headers, GCC 14.2 in C++23 syntax-only mode
rejected the new static assertions in [bucket_tree.cpp](source/test/bucket_tree.cpp)
and [succinct.cpp](source/test/succinct.cpp). The missing declarations
were `bucket_sizing`, `louds_bits` and `succinct_work_words`. This
establishes the missing shared arithmetic interface. The new legal
iterator cases in [radix_tree.cpp](source/test/radix_tree.cpp) compiled
against the existing API. No prior runtime defect is claimed.

**Green.** GCC 14.2 and Clang 24.0.0git each compiled and ran all three
programs on x86-64 Linux. All six executions returned zero and reported
`No errors detected.` Each build used Boost 1.93, libstdc++, C++23,
`-O0 -fno-exceptions -Wall -Wextra -Werror` and the superproject's
`tools/throw_exception.cpp`. The three headers and three test files
passed clang-format with the superproject style. The arithmetic tests
are compile-time checks. Neither those checks nor the historical wasm32
runs add native profile counts.

Clang-tidy 23.1.0 from the WASI SDK checked the three test translation
units targeting native Linux, with the superproject configuration and
the Intrusive headers included in the diagnostic filter. All three final
checks returned zero. No new diagnostic suppressions were added.
