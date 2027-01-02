# Traversal invariants and arithmetic limits

The following cases specify the behavior to check before changing the
implementation. The identifiers refer to the original GCC gap inventory.
The public calls use their existing signatures. Test programs also exercise
the internal validators and the defensive checks on individual stack operations.

| Cases | Given | When | Then |
| --- | --- | --- | --- |
| G01, G02, G04 | A fold stack whose claimed prefix has an empty frame | Scanning an ancestor, looking up a child or reducing into an absent parent | Return `invalid_state` without invoking the corresponding callback. |
| Fold admission | An occupied slot before the call | Entering the root or a child would overwrite the slot | Report `invalid_state` before initialization, keep the occupied record and release only the active prefix. A retry with empty slots succeeds. |
| G03 | A lookup at the largest representable ordinal | Returning an ancestor, another child or the end of the sequence | A present child reports `overflow` before cycle or capacity checks, even if both would fail. Exhaustion still succeeds. |
| G13 | A graph stack whose claimed top is empty | Preparing the next edge | Report `invalid_state` before delivering an event. |
| G12 | A white start and an occupied graph frame | The walk needs that slot | Report `invalid_state` before the corresponding vertex entry. Preserve the occupied record and restore all active vertices to white. Unused slots do not affect the result. |
| G14, G15 | A root with repeated occurrences of one leaf | A cursor with a finite entry limit runs through several steps | Stop on the first unaffordable entry with `depth_exceeded`. Do not spend an entry on a missing read or repeat an entry on resumption. |
| G17 | Distinct valid in-order positions | Following the lower position towards the root | Each ascent has a parent. Check all pairs in small trees against an independent interval search and both extremes of the largest shape. Reject an absent endpoint. |
| G18 | A directed edge may contribute two incidences to a single vertex | Preparing a link at half the largest count | Report `overflow` before linking. Accept the preceding count. Invalid endpoints and existing ownership retain priority. |
| G19 | A postorder history must stay below 2^63 leaves | Preparing an append | Reject the first unrepresentable count before checking capacity. At the preceding count distinguish exact space from one missing record. |
| G20 | A publication needs a new generation for each reserved slot | Requesting the last one or the last 64 generations | Accept an exact fit, reject one generation too few with `overflow` and prefer `insufficient_capacity` when both limits fail. |

The arithmetic checks use integer inputs to the production validation
functions. They require no fabricated spans, pool generations or graphs.
Run the same boundary checks at compile time and at runtime. Test the
publication and rollback paths separately with actual small bindings.

## What the checks establish

Both walks only claim a frame on a successful push. The new fold check
prevents destruction of someone else's state. A rejected push leaves the
existing occupant outside the acquired prefix, so cleanup cannot release
it. Both tests use an occupied first and then second slot. They check the
number of starts or entries, the preserved record, cleanup and retry.
Graph colors are checked independently of frame state. Neither client
writes to a span while the algorithm borrows it.

The absent-ancestor, absent-top and absent-parent checks remain defensive.
A successful push constructs a frame before incrementing depth. A pop
removes only the last frame. This proves by induction that no permitted
observer or reduction can produce a hole in the active prefix. The unit
tests also pass an empty optional at depth one directly to the internal
stack operations. Those tests check the defensive diagnostics in isolation.
They do not demonstrate a public traversal reaching a missing frame.

The fold and cursor share the `last_ordinal` predicate. Their diagnostic
order differs. In the fold, a lookup error or the end of enumeration
requires no successor. A present child at `SIZE_MAX` reports `overflow`
before the ancestor scan, the space check or initialization. At smaller
ordinals, a cycle still takes precedence over insufficient space. After a
successful push the fold advances the parent's ordinal. The scan only
reads ancestors and carries no pointer to the parent's ordinal.

The cursor checks cycles first. Its `child_limit` check then rejects a
full stack before testing the ordinal. On a normal walk each earlier
sibling and the parent have already consumed one entry. A total budget
of `SIZE_MAX` thus runs out before a parent could accept a child at
ordinal `SIZE_MAX`. The cursor test spends one callback per step and
checks that the third repeated leaf fails before its visitor runs.

Reaching the last ordinal from the start of a fold would require 2^64
lookups on the measured host. The `ordinal_priority` test instead sets
up its own one-frame prefix at that ordinal. With one slot the stack
is full. With two slots a child would fit. Both configurations try the
active handle and a distinct handle, then an empty result. All four
present children must report overflow, the initializer must remain
unused and the parent and depth must remain unchanged. This checks
the internal operation without mutating a public traversal's workspace.

In a perfect tree with L leaves, the root has scale L. Every other valid
position has scale at most L/2. Between distinct positions the endpoint
of smaller or equal scale therefore has a parent. Its scale doubles
exactly on ascent. Each ascent stays inside the tree and strictly reduces
the sum of depths. The public parent operation still checks membership
and the root. The lowest common ancestor operation checks both arguments
and shares the nonroot calculation. The independent test repeatedly
bisects the in-order interval until its midpoint separates or equals the
two inputs. It compares all 5,214 ordered pairs for powers of two from
one through 32 leaves. The largest shape also has compile-time checks.

Every linked edge needs a distinct stable record with two hooks. A
simultaneous count of `SIZE_MAX / 2` such records exceeds the host address
space. The MMR limit would require a live prefix of
`2 * (2^63 - 1) - 63` optional commitments. The longest replacement in
a snapshot pool consumes 64 generations, so overflow still requires at
least 2^64 - 64 earlier publications. Only the integer validation functions
are exercised at these limits. Real bindings cover rejection before
mutation at small sizes.

## Focused test record

The first run checked occupied slots against the original implementations.
The fold test reported six failures and exited with code 6. At both depths
it completed five initializations and erased the caller's record. The
graph test already passed. The original fold contract required empty
storage, so this is a new checked rejection for previously unsupported
input. It preserves the graph's existing response. Before implementation,
the new static tests failed to compile on the four missing validators.
The malformed-frame tests likewise failed to compile on the missing
`read_child`, `reduce` and `prepare_edge` operations. These were interface
failures in internal unit tests.

A first revision moved the fold's overflow check after the cycle and
capacity checks. The new `ordinal_priority` regression failed three
assertions on that revision. Both attempts to repeat the parent reported
a cycle. A distinct child on the full stack reported insufficient space.
Checking the ordinal on successful lookup restored the original priority.
The same regression then passed, including exhaustion at `SIZE_MAX`.

Clang-tidy 23 with the superproject configuration still reported findings
on inherited lines in the seven translation units. Comparing the reported
locations with the changed lines found none on the new code. This comparison
does not establish a clean result for the entire library.

After integration, GCC 14.2.0 with Boost 1.93, C++23 and exceptions disabled
reported `No errors detected.` in each of the seven programs below.
In separate instrumented executions of the four arithmetic tests, gcov
counted the following executions of the original error conditions in
their new validation functions.

| Unit | Checked function | Overflow returns | Capacity returns |
| --- | --- | ---: | ---: |
| cursor | `child_limit` | 1 | 2 |
| graph | `connection_error` | 1 | No capacity argument |
| mmr | `mmr_append_error` | 2 | 3 |
| snapshot | `reservation_error` | 2 | 2 |

In the `fold` program, gcov recorded one rejection each for an absent
ancestor, current frame and parent. The `graph_dag` program recorded
one rejection for an absent active frame. The two public occupied-slot
cases reached the admission diagnostic twice in each walk. These counts
use the source location totals across template instantiations. Some
individual instantiations still took only their normal paths.

Run from the reference directory with the same paths as
[the validation procedure](validation.md). Inspect each test's own gcov
listing separately. This experiment measures specific decisions, without
merging or replacing the project counters.

```bash
set -eu
out=$(mktemp -d)
flags=(-std=c++23 -Wall -Wextra -Werror -O0 -fno-exceptions
       -isystem "$BOOST_INCLUDE" -I"$WEB_CPP/libs/config/include"
       -I"$WEB_CPP/libs/hash/include" -I"$WEB_CPP/libs/secure/include"
       -Isource/include -Isource/example)
g++ "${flags[@]}" -c "$WEB_CPP/tools/throw_exception.cpp" -o "$out/shim.o"
for name in fold cursor geometry graph_dag graph mmr snapshot; do
    g++ "${flags[@]}" --coverage "source/test/${name}_test.cpp" "$out/shim.o" -o "$out/$name"
    "$out/$name"
    gcov -t "$out/$name-${name}_test.gcno" > "$out/$name.txt"
done
```
