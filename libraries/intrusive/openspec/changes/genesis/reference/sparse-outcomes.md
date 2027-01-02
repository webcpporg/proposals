# Regression checks for sparse paths and shared snapshots

`controls/sparse_outcomes.cpp` is a standalone consumer of the inherited
`algorithm/sparse.hpp`, `sparse.hpp` and `snapshot.hpp` interfaces. It uses
real fixed arrays, disjoint scratch space and checked public operations.
It supplements the original suite without changing the implementations.
The identifiers below denote regression cases within this control.

## Acceptance scenarios

| ID and function | Given | When | Then |
|---|---|---|---|
| SPO-001 `verify_paths` | A three-decision path and two trusted roots | Verify a truncated path, a wrong old anchor and a valid transition | Report a shape error before any combination, then false after three calls, then true after six calls |
| SPO-002 `verify_paths` | An empty leaf provider that can fail | Verify inclusion of the canonical empty, absence with a short path and both claims during a lookup failure | Distinguish invalid parameters from the propagated provider error before calling the parent |
| SPO-003 `path_codec` | Two explicit siblings separated by an empty sibling | Vary path length, bitmap length, output capacity, explicit count and provider availability | Reject each incorrect shape or capacity, propagate lookup failure and recover the exact original path with valid inputs |
| SPO-004 `storage_claims` | Two disjoint columns of unequal length and a separate adapter with an occupied slot at claim time | Check the bindings and rejected operations | Report the original binding errors without consuming a caller value or invoking the parent |
| SPO-005 `staged_edits` | One stored key and a disjoint workspace | Erase an absent key, fail the empty provider before and during ascent and fail proof emission | Leave the root, value and counts unchanged, then allow a new proof and edit after recovery |
| SPO-006 `snapshot_identities` | Two distinct leaves, a reclaimed identity and a shared pool | Inspect children, join, replace and compare incompatible snapshots, then reject the first visitor call | Separate expired identities, leaves and height mismatches, propagate the visitor error and preserve both roots |
| SPO-007 `snapshot_publication` | A join callback, then a full pool and sufficient scratch | Request nested collection during a join, fail a join callback and exhaust the slots for a join and replacement | Reject nested collection as documented by `join`, publish no failed parent and check capacity before invoking the combiner |
| SPO-008 `snapshot_height` | A live leaf in a pool with 65 slots | Repeatedly join identical child identities for 63 levels and request another level | Return `depth_exceeded` before a 64th combination despite one available slot |

## Independent expectations

Read the three low bits of key 5 from low to high. The decisions from
root to leaf are right, left and right. For the test-only ordered operation
`2 * left + right` and siblings 2, 0 and 5 in ascending height, a leaf
of 3 ascends through 7, 14 and 24. A leaf of 4 yields 26 and the empty
leaf 0 yields 18. The compressed path has bitmap byte 2 and explicit
values 2 and 5. These hand calculations use no tree implementation to
derive the expected answers. This control tests structural behavior
independently of protocol interoperability.

An operation may write a prefix of its destination before reporting a
codec or provider failure. The client discards such outputs. Every retry
checks only a fresh successful result. A rejected collection request
inside `join` retains both children. The control never reclaims an active
node or requests collection during a comparison.

## Coverage boundary

The generation overflow guard in `snapshot_pool::reserve_slots`
(`snapshot.hpp` line 133 in the reviewed source) is impractical to trigger
through the public API. Each successful publication advances the private
64-bit counter once per slot. The largest path requests 64 slots.
Even that request needs at least 2^64 − 64 preceding publications to
reach the overflow case. Collection does not reset the generation.
The control leaves this guard unobserved and does not manufacture pool
state or an out-of-bounds span.

## Standalone run

GCC 14.2.0 on Linux x86-64 ran all eight scenarios in one executable
with exceptions disabled. Boost.Core reported no errors. GCC's JSON
coverage output recorded at least one hit on 34 of the 35 source lines
identified in the earlier gap list for these three headers. Counts here
refer only to that list. They do not measure all executable lines,
conditions or template instantiations.

| Header | Previously unobserved lines reached by this consumer | Still unobserved |
|---|---|---|
| `algorithm/sparse.hpp` | 141, 197, 200, 239, 243, 285, 320, 327, 333, 371, 375, 385, 398 | None in this set |
| `sparse.hpp` | 235, 242, 573, 590, 597, 614, 820, 835, 849 | None in this set |
| `snapshot.hpp` | 218, 222, 261, 269, 272, 277, 306, 316, 374, 377, 403, 435 | 133 |

To repeat the run, use a fresh build directory and set `REF` to the
absolute Genesis reference directory, `WEBCPP` to the superproject and
`BOOST_INCLUDE` to the directory containing Boost headers. The extra
translation unit provides the project's exception-disabled hooks.

```bash
set -e
flags=(-std=c++23 -fno-exceptions -Wall -Wextra -Werror -O0 --coverage
       -isystem "$BOOST_INCLUDE" -I"$WEBCPP/libs/hash/include"
       -I"$WEBCPP/libs/config/include" -I"$WEBCPP/libs/secure/include"
       -I"$REF/source/include" -I"$REF/source/example")
g++ "${flags[@]}" -c "$WEBCPP/tools/throw_exception.cpp" -o shim.o
g++ "${flags[@]}" -c "$REF/controls/sparse_outcomes.cpp" -o sparse_outcomes.o
g++ -O0 --coverage shim.o sparse_outcomes.o -o sparse_outcomes
./sparse_outcomes
gcov -j -b -c sparse_outcomes.gcno
```

Inspect `sparse_outcomes.gcov.json.gz`. Group the entries for a header by
`line_number` and sum `count` across its instantiations before comparing
the source coordinates above.
