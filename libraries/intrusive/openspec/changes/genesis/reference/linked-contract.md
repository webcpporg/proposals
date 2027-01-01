# Ordered links and incidence contracts

The comparison in [the operations matrix](linked-boost-design.csv) precedes the bodies.
Boost 1.93.0 was checked against the installed headers and the upstream archives at
[tag boost-1.93.0 of Intrusive](https://github.com/boostorg/intrusive/tree/boost-1.93.0)
and [the same tag of Graph](https://github.com/boostorg/graph/tree/boost-1.93.0).
The SHA-256 of the codeload tag tarball was
`505dd810e6ff6472769f61e8f2154d1f7baf979be71949ee7cc54a663c1c8024` for Intrusive and
`c713380f2fcadcfcb7fd559052f1f0fd4407612fc11980d2f73aca969f998c05` for Graph.
A GCC C++23 probe printed Boost 109300 and checked equal make_bs_set implementations
for explicit defaults, repeated size options, a self-parented root, right child and safe reset.

## Ordered links

* `linked_tree<T, Options...>` SHALL resolve to `make_linked_tree<T, Options...>::type`.
  Accept Boost base_hook, member_hook, value_traits and size_type. The final hook MUST
  use safe_link. The count MUST be an unsigned integer other than bool. Hook selection
  and conversion use the public make_bs_set factory. No search operation is instantiated.
* ValueTraits MUST supply reversible, nonthrowing mutable and const conversions on the
  original values. NodeTraits MUST supply the Boost parent and binary child operations.
  A detached node has three null links. The root is its own physical parent. The public
  root has no logical parent. Parents, children and roots stay at stable addresses.
  Traits state belongs to the tree. No node may move, be destroyed or have its links
  edited by the client while associated. Callers provide synchronization.
* `link_root` and `link(parent, side, child)` SHALL check availability, affiliation,
  occupied ordinals, cycles and count range before writing. An invalid operation SHALL
  preserve all links. `unlink_subtree` returns the number reset. It SHALL reset every
  hook in the subtree without disposing of any record. There is no implicit promotion.
  `clear` and destruction reset all links. No cache is retained. No operation allocates.
* `root`, `parent`, `child`, `contains`, `iterator_to`, `size`, `max_size` and
  `empty` allow inspection. Direct neighbor access requires an associated value.
  The default range is preorder. `walk(order)` offers preorder, inorder and postorder.
  Iteration SHALL be multipass, O(1) space, O(height) worst step and O(n) overall.
  All edits invalidate traversals. Handles to undisturbed values remain stable. The
  count bound is representational. No array or allocation grows with the count.

## Graph models

* `linked_graph` SHALL bind a span of stable external `graph_vertex` objects exclusively.
  `connect(from, to, edge)` publishes the same external `graph_edge` in outgoing and
  incoming Boost.Intrusive lists after validation. `disconnect(edge)` checks ownership,
  removes both hooks and leaves the record reusable. An edge may be in only one graph.
  Self-loops and parallel edges are legal. Clear removes edges. Reset releases vertices.
  Edges, vertices and graph are immobile while linked. Destruction must proceed graph first.
* Vertex descriptors are scoped indices. Edge descriptors borrow the records. Incidence
  iteration follows insertion order, has O(1) entry and step and requires no workspace.
  Removal invalidates that edge descriptor and its iterators. Reset invalidates all.
  BidirectionalGraph and VertexListGraph are promises. MutableGraph, automatic vertex
  indexing property maps and global EdgeListGraph are deliberately absent.
* A binary incidence view SHALL be an IncidenceGraph. The edge iterators retain the
  parent and child descriptors by value and can outlive a temporary view over a living
  tree. Child orientation is always parent to child. Child order follows ordinals.
* `for_each_out_edge` SHALL call a fallible visitor once per outgoing edge with the
  descriptor and target in ADL order. Only local infallible incidence is required.
  Stop on the first callback error and return that error. Caller maps, queues,
  traversal state and visitor allocations belong to the algorithm or client.
  A topological sort is permitted only on an established DAG. Input validation may
  never rely on a throwing BGL algorithm to diagnose a cycle.

The bounded control cases draw on bs_set_test.cpp, stateful_value_traits_test.cpp and
list_test.cpp for the Intrusive contracts. Graph test/Jamfile.v2 separates compile
checks such as graph_concepts.cpp, bfs_cc.cpp and dfs_cc.cpp from runtime tests such
as test_graphs.cpp, bfs.cpp, dfs.cpp, subgraph_global_local.cpp and csr_graph_test.cpp.
The candidate adapts those behaviors to its own models. The serialization test also
links Boost.Serialization and exercises persistence outside these contracts.

## RED

With GCC 14.2.0 and the pinned Boost headers, `g++ -std=c++23 -Wall -Wextra -Werror -Iinclude -fsyntax-only test/<name>.cpp`
failed at line 7 before any new body existed. The missing interface for linked_test
was webcpp/intrusive/linked_tree.hpp (LNK, BST and traversal cases). The missing
interface for linked_allocation_test, graph_test and graph_models_test was
webcpp/intrusive/graph.hpp (allocation and graph cases). These are interface REDs.
The earlier Boost-only probe is the positive dependency control.

## Bounded dependency walk

Boost.Graph depth_first_visit follows identity, retains traversal frames in
an internal vector and uses void callbacks. For TOP-DAG-001, 002, 009, 010,
TOP-CUR-006 and TOP-APP-004 the caller MUST bound both active depth and total
visits. An occurrence can repeat a finished vertex and a gray target is still
a cycle. A bounded stack of optional frames SHALL carry the same ADL incidence
pairs as for_each_out_edge. A caller-supplied read/write color map, initially
white, distinguishes active from finished vertices. visit_graph takes an
initial descriptor, map, observer, stack span and bounds. The observer receives
a phase, vertex and optional borrowed edge pointer for that call. On enter it
may decline descent. Any observer error SHALL stop emission. Event order is
enter, each edge before descent, leave. A back edge yields one cycle event
before the cycle error, allowing the observer to retain an exact witness.
On exit all active frames SHALL be cleared. Completed mappings survive an
error. The caller resets the map before a fresh traversal. No callback may
mutate the graph, color map or frames. Incidence and map access must not throw.
Cost is O(expansions + examined edges) plus map and callback costs, bounded
by the supplied quotas, with no internal allocation.

GCC 14.2 rejected graph_dag_test.cpp at line 7 for the missing
webcpp/intrusive/graph_walk.hpp before the bounded walk was added. The
new scenarios exercise the directed diamond, active-path back edge,
UnixFS aliases with ordered labels, a chain of 8192 levels and parallel
paths whose complete expansion would exceed the supplied quota.

## Integration results and caveats

[Native execution records](linked-runs.csv) are separate from the B2 lane
reports. [Coverage by scenario](linked-coverage.csv) records only the
assertions in these clients. In particular the external and Boost control
models agree on INT-001. The later owning comparison remains open. The
matrix preserves that distinction for all cross-library obligations.

All nine native programs ran under GCC 14.2 with and without exceptions
and under Clang 24.0.0git (LLVM f718ebe873411a562ef6e5c27da36d75b7aaec98)
without exceptions on x86-64 Linux. Eight also ran under GCC AddressSanitizer
and UndefinedBehaviorSanitizer. The ordinary allocation counter replaces
new and delete itself and was run separately. Its positive control covers
ordinary scalar and array new and delete, excluding aligned allocation,
C malloc and any library-specific memory sources. Reproduce each row from
`source/` with the Boost 1.93 include root in BOOST_HEADERS and WebCPP's
superproject in WEBCPP_ROOT.

```sh
cxx=g++
flags="-std=c++23 -Wall -Wextra -Werror -Iinclude -I$WEBCPP_ROOT/libs/hash/include -I$WEBCPP_ROOT/libs/secure/include -I$WEBCPP_ROOT/libs/config/include -isystem $BOOST_HEADERS"
for src in test/linked*_test.cpp test/graph*_test.cpp
do
    "$cxx" $flags -O0 "$src" -o $TMPDIR/intrusive-test && $TMPDIR/intrusive-test || exit 1
    "$cxx" $flags -O2 -DNDEBUG -fno-exceptions "$src" "$WEBCPP_ROOT/tools/throw_exception.cpp" -o $TMPDIR/intrusive-test && $TMPDIR/intrusive-test || exit 1
done
```

The native Clang driver from Emscripten was given
`--target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr --ld-path=/usr/bin/ld`
and the release test flags in the CSV. Sanitizer builds use the indicated
flags in place of `-O0`, with exceptions enabled. The positive control
for the two selectors, local source and CSR is a multiset of target IDs.
The control also rejects an array without an incidence index at compile time.

* Use a typed starting descriptor for CSR. Its ADL overload can deduce
  inconsistent types from an int literal and a size_t vertex type.
* A capturing lambda can fail the assignability or default-construction
  requirements of a filter iterator. The event filter stores a pointer to
  an immutable model in a regular predicate.
* Boost 1.93 bipartite.hpp uses try and catch and a thrown visitor signal.
  The no-exception experiment failed to compile with GCC and terminated
  with Clang on the odd cycle. The tests now validate supplied partitions
  directly and preflight requested cross-partition links.
* GCC 14 at -O2 warned about the uninitialized inactive iterator in the
  optional end sentinel of Johnson's internally generated directed graph.
  The single-translation-unit paths test selects the pair representation
  via BOOST_GRAPH_NO_OPTIONAL for GCC 14. This switch is specific to the
  pinned Boost headers and is isolated from the library and its users.
  The Clang control exercises the default representation. No warning is
  suppressed. Recheck this decision on any change of Boost pin.
* BGL graph_as_tree does not enforce a unique parent. Its generic
  traverse_tree recurses and treats the first child as the left child.
  The positional tree preserves an empty left slot. An ordinary listS
  selector stores values in its own container. Boost.Intrusive list insertion
  requires a stable lvalue. A pair of externally owned hooks and explicit
  descriptor identity avoid dangling references to temporary records.
* Adjacency lists with vecS can renumber vertices on removal. The swarm
  snapshot test removes a vertex only in the copy. listS vertex descriptors
  use an external ID map. setS performs duplicate suppression. The undirected
  bridge control uses unordered endpoints only where orientation is immaterial.
  An open Boost grid lists both directions of each adjacency.
* The signed route controls use small exact integer weights. Negative
  edges are screened before Dijkstra or A*. The bounded nonnegative
  combine saturates to the infinity sentinel and unreachable vertices are
  left at infinity. The amount example is an offline base plus proportional
  fee calculation only, with no claim on channel liquidity.
* Markings, parallel events, Marmot parent selection, UTXO projection
  and XOR neighbors are application controls. They establish the structural
  invariants for the listed cases, without implementing transport, protocol
  authentication or a distributed consensus rule.

## Traversal measurements

[The GCC run](linked-bfs-gcc.csv) and [the Clang run](linked-bfs-clang.csv)
use the same 1, 4, 256 and 16384 leaf geometries. The sample machine was an
Intel Xeon Platinum 8573C in a shared Linux x86-64 environment. From
`source/` use the compiler and include flags above.

```sh
"$cxx" $flags -O3 -DNDEBUG bench/graph.cpp -o $TMPDIR/intrusive-bfs
$TMPDIR/intrusive-bfs --measure
```

The benchmark builds all three representations before timing. Two warmup
visits precede 21 measured calls to Boost breadth_first_visit. The median
is sorted sample 11, p95 is sample 20. Resetting colors, construction and
the independent level-order checksum are outside the timed section.
Each run checks the checksum, edge count, discovery count and peak queue
occupancy. Workspace bytes cover the full caller-provided queue and colors.
Record bytes cover only vertex and edge arrays. The implicit view needs
no records. Boost adjacency_list's internal allocations were not measured,
so its record bytes are marked NA. Object headers, runtime and allocator
overhead are separate. Other work ran on the machine and the observed
tail latencies are noisy. Do not treat the timings as compiler rankings.
