# Regression checks for traversal outcomes

This earlier experiment uses the coordinates of its original headers.
See the [coverage review](coverage-review.md) for corrections and fresh measurements.

This supplemental client characterizes the existing public contracts.
No change to the headers or their preconditions is required. The scenarios
below precede the client. The inherited tests and their coverage remain
separate from these checks.

## Expected outcomes

**WALK-01.** Given a root which references the same leaf at consecutive
ordinals and a byte accumulator, when the 256th contribution exceeds the
accumulator's range, then the fold must propagate the reducer's error,
retain the 256 child notifications, omit the root and release both frames.
When the client retries with 255 occurrences, then the same two slots
must suffice and the root must be emitted last with value 255.

**WALK-02.** Given a cursor before its first read, when the client calls
`resume`, then the cursor must reject the request without ending the walk.
Given a later missing record at depth one, when the corresponding parent
and ordinal are supplied for a different snapshot, then the cursor must
release both handles, clear the pending read and retain the stale error
without delivering further events.

**WALK-03.** Given a root with three occurrences of one leaf, a two-frame
stack and a budget of three entries, when the client steps with the
largest representable call quota, then the third child lookup can succeed
but the third leaf entry must fail for exhausted budget. No synthetic
exit is delivered for the root.

**WALK-04.** Given a perfect tree with the largest representable power of
two leaves, when the root or the exclusive upper bound is queried for
a sibling, then the answer is empty. When either endpoint is absent,
distance is empty. When both extreme leaves are present, then their
lowest common ancestor is the root and their distance is twice the
height. Check the same rules on tiny and invalid shapes.

**WALK-05.** Given two ordered outgoing edges, when an observer fails
during examination of the second edge or during the leave event of its
target, then traversal stops at that event and propagates the precise
error. The first completed child stays black. The root and second child
are white, both frames are empty and the graph is unchanged. A fresh
visit with reset colors must still succeed.

**WALK-06.** Given an unnamed value of the scoped visit mode, when the
caller requests a visit, then the documented invalid-parameter result
must precede any notification. Given a successfully completed walk, when
the caller attempts to start at the already-black root, then the explicit
nonwhite-start check must reject that request before entering any vertex.
Neither rejection may alter colors or consume frames.

**WALK-07.** Given parallel self-loops in distinct records, when the
middle record is detached and then reconnected, then the graph counts one
edge per record and two incidences per loop. A rejected attempt to reuse
a live record must preserve incidence order and counts.

## Reproduction and results

The [public client](controls/walk_outcomes.cpp) passed on x86-64 Linux
with GCC 14.2.0, gcov 14.2.0, Boost 1.93 and C++23. The executable
reported `No errors detected.` The following standalone invocation uses
a new profile directory to keep previous counter data out of this run.
Start from the reference directory with `WEBCPP` and `BOOST_INCLUDE` set
to the checkout and the directory containing `boost/version.hpp`.

```sh
reference=$PWD
profile=$(mktemp -d)
cd "$profile"
g++ -std=c++23 -Wall -Wextra -Werror -O0 --coverage \
    -I"$reference/source/include" -I"$WEBCPP/libs/config/include" \
    -isystem "$BOOST_INCLUDE" "$reference/controls/walk_outcomes.cpp" -o walk_outcomes
./walk_outcomes
gcov --branch-probabilities --json-format walk_outcomes.gcno
```

The initial inventory had 19 uncovered executable lines across these
five headers. Summing line counts over template instantiations in
`walk_outcomes.gcov.json.gz` shows nine of those lines executed by the
client. This is a comparison against the inventory. The standalone
client does not replace any previous test or establish full coverage
of a header, function or branch.

| Scenario | Header | Previously uncovered line and observed executions |
| --- | --- | --- |
| WALK-02 | `cursor.hpp` | 271, 274, 275 each once |
| WALK-04 | `geometry.hpp` | 180 four times, 265 three times |
| WALK-05 | `algorithm/visit_graph.hpp` | 264 and 279 each once |
| WALK-06 | `algorithm/visit_graph.hpp` | 240 and 243 each once |

The graph test uses the checked public rejections documented for an
unknown mode and a nonwhite start. The latter uses the actual completed
map from a successful walk. All traversals that enter a vertex start from
white maps with empty slots. No observer edits the map, frames or graph.

## Remaining ten lines

These counters remain in the denominator. WALK-01, WALK-03 and WALK-07
exercise adjacent behavior without simulating corrupt state.

| Header and lines | Reason for the gap |
| --- | --- |
| `algorithm/fold_hashes.hpp` 106, 186, 220 | The active stack is a contiguous prefix. Push engages each optional before increasing the count. Pop removes the top only. No supported callback can disengage an ancestor, current node or surviving parent. |
| `algorithm/fold_hashes.hpp` 197 | A single parent would have to produce a present child at ordinal `SIZE_MAX` after all earlier ordinals succeeded. This needs 2^64 child lookups on the measured host. The reducer failure at 256 is a distinct, externally supplied error. |
| `algorithm/visit_graph.hpp` 163, 255 | The caller lends initially empty slots. Push occupies the next empty slot and pop releases it. A preoccupied slot or an externally cleared active frame would break that contract. |
| `cursor.hpp` 180, 181 | Reaching the guard requires `SIZE_MAX` earlier children at one parent. Every earlier child must already have spent an entry and the parent spent one too. A `size_t` total entry budget is exhausted before that additional read. |
| `geometry.hpp` 243 | For two distinct valid positions the ascent selects a position of lower or equal height. The unique root has strictly greater height than every other position. The selected position therefore always has a parent. |
| `graph.hpp` 261 | Reaching half of `SIZE_MAX` live edges requires that many simultaneously linked, distinct records, each holding multiple pointers. Those records exceed the address space before that count is reached. |
