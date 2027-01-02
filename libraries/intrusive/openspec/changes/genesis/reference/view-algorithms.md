# Algorithms on external views

Include any of the following under `webcpp/intrusive/algorithm/`. The standalone
test `source/test/algorithm_views.cpp` uses only these project headers and fails
at preprocessing time if a concrete tree or graph header leaks into the test.

| Header | Input | Working memory |
| --- | --- | --- |
| `diff.hpp` | Two ordered binary commitment views and a leaf sink | Constant |
| `for_each_out_edge.hpp` | Outgoing edge range and target lookup via ADL | Constant beyond the range |
| `visit_graph.hpp` | Incidence graph, color map, visitor | Caller provides frames and colors |
| `fold_hashes.hpp` | Ordered child query, node state callbacks and sink | Caller provides frames |

The earlier `dense.hpp` and `graph.hpp` entry points still expose the associated
algorithms. The older `fold.hpp` and `graph_walk.hpp` includes forward to the
single definitions. A source using `diff<T>` for two dense views still works.

## Comparing snapshots

A `commitment_view` names its `value_type` and declares `stored_type` when the
commitment differs from the primary element. It reports the real leaf count as
`std::size_t`, identifies the commitment domain and returns a pointer to a
constant value from `find`. Both domains must agree on the ordered tree,
padding, hash rules and relevant context. Missing or dirty commitments return
null. A matched subtree may be skipped only when its commitment authenticates
all the data of interest. This algorithm assumes internally consistent snapshots.

In a tree padded to the next power of two, the subtree with aligned leaf offset
`i` and width `w` has in-order position `2*i + (w - 1)`. An unequal parent
leads to its left child. After a leaf or matched subtree the low set bit of the
next nonzero offset gives the next right subtree width. The extent check guards
rounding and bounds the largest node index and pair count.

Each inspected pair costs two lookups and one equality check. An equal root
takes one pair. For `k` pairs the map and column example takes O(k log n)
lookup time and visits each inspected pair once. The caller owns map storage.
The sink receives the ordinal and new commitment of each differing real leaf
in order. On failure its earlier effects remain. Use a staging sink when the
consumer requires atomic publication.

## Compile-time checks

A lookup must accept a read-only ordinal. Both the heterogeneous algorithm
and the dense compatibility overload check the same sink result. A local
incidence pair must allow increment and comparison. Fold callbacks take a
read-only child ordinal, produce an owned result, consume a completed child
and return fallible completion from both reduction and emission. An invalid
signature removes the corresponding overload from resolution.

## Test record

The initial GCC C++23 compile against the previous entry points failed on the
call with a map and separate value and dirty columns. The only candidate
required two matching `dense_view<T>` arguments. The new test checks that
changing the third of four leaves examines five pairs and skips both descendants
of the matched sibling. It also exercises reversed representations, missing
nodes, domain and extent mismatches, invalid padding, integer boundaries,
sink failure and callback order. The external graph and the fold both preserve
child sequence 2 then 1.

GCC C++23 at `-O1 -Wall -Wextra -Werror` passed `algorithm_views`,
`dense_test`, `graph_dag_test`, `fold_test` and `cursor_test`. The external
view test also passed with `-fno-exceptions` and the superproject's
`tools/throw_exception.cpp`. Standalone linking in that mode requires that
support file for the Boost throw hook. Targeted clang-tidy 23 passed on
the external view test and the four algorithm headers.
