# Free algorithms and storage contracts

The first clients are the existing borrowed frontier and an unrelated
level table. Algorithms take a state by reference. The default
frontier_access<State>::access selects the state itself. A specialization
may instead return an existing subobject by stable reference, preserving
constness. No algorithm takes ownership or copies the table.

* ALG-1. A readable_frontier exposes a value_type, an unsigned leaf_count()
  supporting the standard bit operations and peak(level) returning a pointer
  to a live const commitment or null for an unoccupied level. Read access
  must be stable during a query. The bit at height h is set exactly when
  the peak covers 2^h leaves. No read may index past physically reserved
  storage. Missing required peaks report invalid_state.
* ALG-2. An appendable_frontier adds leaf_capacity() and a nonthrowing
  publish(level, value) that replaces the first free level with the result,
  consumes lower peaks and advances the count once. Publishing requires
  that the count be below the capacity and that level equal countr_one(count).
  Only invoke it after the ordered carry succeeds. Reject counter overflow
  and physical exhaustion before reading any child. Mutation invalidates
  outstanding peak views. A callback must not mutate active state.
* ALG-3. A resettable_frontier also supports nonthrowing clear(). compute_root
  clears first and needs disjoint input. On append failure a range operation
  retains only its successful prefix. A query failure leaves all input peaks
  available for a retry. Effects inside user callbacks are the caller's own.
* ALG-4. Append touches k trailing one bits and publishes once, at most
  logarithmic work and amortized constant carries. For n accepted leaves
  there are n minus popcount(n) parent calls before finalization. A root
  walks occupied levels from low to high, closing each intervening height
  using the supplied tail callback. It needs a copyable value and no writes.
  Reset cost is storage-specific. For the borrowed slots it is linear in
  capacity. With constant-time level access each algorithm uses a constant
  number of temporary values. No internal allocation, recursion or dispatch
  table is needed. User access, projection or hashing costs are additional.

The cursor passed to a parent, tail or reader is read-only. The callable
may inspect it by value or const reference. A callback taking a mutable
reference is excluded. A commitment need not be default-constructible.
Appending requires nonthrowing move construction for publication. Reading
a root requires a copyable commitment. The algorithms introduce no virtual
dispatch. Clients decide how to obtain records and how to hash them.

## Dependency rule

Change the physical representation while keeping the meaning of the
operation fixed. If the result, order and failure rules still make sense,
implement the operation once on that contract. Start at a standard algorithm
or a public Boost facility. Use a separate algorithm header only for the
remaining semantics. Group overloads and shared witness vocabulary in the
same family. Include only its dependencies, never the public umbrella from
a family. Concrete types may include an algorithm to offer a member entry
point or preserve an older include. Calls for which ADL is intentional use
the customization name, such as out_edges. Qualify calls to other WebCPP
algorithms when a foreign overload could change the reduction.

The [dependency test](controls/boundaries.py) asks the C++ preprocessor
for the transitive includes of every family and the umbrella. It rejects
concrete storage, ownership, Boost.Intrusive and digest providers, including
indirect imports. The [observations](evidence/boundaries.log) also show
that requesting append alone does not instantiate a dependency on root.
Compilation, template instantiation, a call emitted by the optimizer and
the cost of that call are separate questions.

## Inventory of free operations

[Individual tests](individual-algorithms.md) map each overload to an executable case.

The following table counts 52 public algorithm names and 66 declarations,
including overloads, inside [algorithm/](source/include/webcpp/intrusive/algorithm).
It excludes customization functions, implementation helpers and the dense
compatibility overload. All are in the webcpp::intrusive namespace.

| Header | Names | Minimum client contract |
|---|---|---|
| append.hpp | append, append_range | Writable level table and ordered parent for a single leaf. For a range, a level table or checked postorder writer and an input range or iterator with sentinel and optional projection |
| assign_range.hpp | assign_range | Resettable state and any valid append_range input, no finalization |
| prefix.hpp | common_prefix_length, starts_with, compare_keys, find, longest_prefix, common_prefixes, prefix_range, for_each_with_prefix | Bounded labels or an lvalue index with the corresponding read capability |
| root.hpp | root | Read-only table, ordered parent, unpaired and empty callbacks |
| compute_root.hpp | compute_root | Resettable table, input and either single-root rules or three callbacks |
| diff.hpp | diff | Two compatible commitment_view types and a fallible change sink |
| fold_hashes.hpp | fold_hashes | Ordinal child lookup, initialization, reduction, finalization, emission and borrowed frames |
| for_each_out_edge.hpp | for_each_out_edge | ADL incidence, incrementable cursor, edge target and visitor |
| visit_graph.hpp | visit_graph | ADL incidence and target, shared Boost color map, observer and caller frames |
| sequence.hpp | inclusion_size, make_inclusion_proof, verify_inclusion, range_proof_size, make_range_proof, verify_range_proof | Ordinal reader for generation, borrowed records and independent anchors for verification |
| consistency.hpp | consistency_size, make_consistency_proof, verify_consistency | Interval reader or witness and two anchors, implicit or explicit interval origin |
| multiproof.hpp | multiproof_capacity, make_multiproof, validate_multiproof, verify_multiproof, normalize_proof, merge_proofs, extract_proof, verify_update, update_proof | Ordered positions, context, supplied buffers and callbacks |
| sparse.hpp | sparse_storage_size, verify_sparse_inclusion, verify_sparse_absence, verify_sparse_update, compress_sparse_proof, expand_sparse_proof | Bit path and sibling records, canonical empties when needed |
| forest.hpp | forest_decode, forest_encode, forest_workspace, append_forest, append_forest_range, make_forest_proof, verify_forest_proof, update_forest | Historical position domain, stump value, witness slices and caller cells |
| mmr.hpp | mmr_encode, mmr_decode, mmr_ancestor | Historical extent and positions |

[View algorithms](view-algorithms.md), [proof algorithms](proof-algorithms.md)
and [forest algorithms](forest-algorithms.md) describe contracts and tests.
A uniform interface across all fifteen headers would introduce invalid
dependencies. A verifier can take a span when it needs indexed witnesses.
A streaming input can be single-pass. A forest operation can require a
stump snapshot with empty peak semantics. It does not need the forest that
produced it. These value and view requirements are intentional.

## Operations that stay with the representation

| Owner | Reason |
|---|---|
| frontier.hpp | The binding owns the exclusive count for the client's slots. Option resolution, clear, size, capacity, leaf limits, roots and view invalidation depend on storage. The former carry and finish members delegate to the single free implementation. |
| frontier_buffer.hpp | The internal peak_buffer manages optional lifetimes. Both the borrowed frontier and bounded range verifier use it directly. Publishing a carry is an unchecked storage primitive whose preconditions are established by append. |
| frontier_traits.hpp | required_levels sizes an ordered counter. frontier_traits selects rules. The access trait selects the same table on reads and writes. Neither needs a concrete type. |
| dense.hpp | dense_storage_size applies to this layout. Binding, translating indices, dirty flags and updating slots require its ownership and publication invariants. The explicit diff<T> overload forwards to the heterogeneous comparison with the same sink constraints. |
| sparse.hpp, radix.hpp, linked_tree.hpp | Allocating a free slot, moving branches, maintaining a compressed prefix or linking an intrusive hook changes representation-specific invariants. Path authentication works on external siblings. |
| graph.hpp | as_graph, descriptor operators and ADL customizations such as vertices, edges, source, target and out_edges adapt these concrete types to the Boost.Graph contract. Incidence traversal accepts any conforming model. |
| cache.hpp, snapshot.hpp, mmr.hpp | Generation checks, invalidation, candidate publication and rollback of an incomplete mountain belong with the state being modified. |
| geometry.hpp, cursor.hpp | Arithmetic position domains, path iterators and cursor navigation define their own coordinate system, bounds and lifetime. |
| error.hpp | category and make_error_code implement Boost.System customization. No tree computation is involved. |

The earlier draft's headers for fold, graph_walk, forest, consistency,
multiproof and sequence remain valid includes. New consumers can select the
corresponding algorithm headers directly. Calls that deduce the state keep
the same argument order. A draft caller that wrote the old internal value
and count as explicit template arguments to an ordered reduction should
let the state argument deduce its type. The new type parameter is the
access model. No portable code needs to name the implementation store.

## Evidence for the new boundary

| Requirement | Independent check |
|---|---|
| ALG, ALG-1 | [Read-only, writable and resettable models](source/test/algorithm_frontier.cpp), [external Bitcoin client](source/example/intrusive/examples/bitcoin/external_frontier.cpp) |
| PUB, ALG-2 | A failure at height one after three leaves performs no publication. A retry writes once. [Test](source/test/algorithm_frontier.cpp) |
| PUB, ALG-3 | [One-pass, capacities, failed parents and borrowed storage](source/test/frontier.cpp), [projected forest range](source/test/algorithm_forest.cpp) |
| ALG, ALG-4 | [Operation and allocation control](controls/carry.cpp), [map versus separate columns](source/test/algorithm_views.cpp) |
| ALG | [Witnesses independent of storage](source/test/algorithm_proofs.cpp), [transitive dependency check](evidence/boundaries.log) |

The first probes recorded the missing [external reduction](evidence/red/algorithm-frontier.log),
[mutable heights](evidence/red/algorithm-cursor.log), [mismatched lookup
and sink constraints](evidence/red/algorithm-diff.log), and [invalid
traversal callbacks](evidence/red/algorithm-traversal.log). The last
probe also diagnosed declarations without definitions in its initial
fixture. The five failed assertions identify the missing constraints.
The fixture supplies definitions in the final test.

[The operation crosswalk](evidence/algorithm-inventory.csv) records direct
unit sources by function name and the programs that ran in both modes.
[The checker](controls/algorithm_inventory.py) compares the documented
inventory to the public declaration style and qualified test references.
It requires successful B2 rows for these programs. This is a source and
execution check. It cannot demonstrate that every specialization was
instantiated or every line reached.

[The independent layout control](controls/layout.cpp) supplies an array
of level pointers into a permuted table with guard words between cells.
It checks every prefix from zero to 1,023 against a row-by-row reduction,
compares the parent and duplicate events in order, checks the cumulative
carry bound and verifies every occupied peak against the optional slots.
All 1,024 two-part splits of the longest input are replayed using a member
projection. [GCC results](evidence/layout.log) cover both exception modes.
Only the order and physical representations are being tested here. This
small numerical operation is not a protocol commitment.

## Measuring the access abstraction

These access measurements document the previous independent-algorithm snapshot.
For the canonical container see [the frontier measurements](frontier-performance.md).

Use a client with identical calls, callbacks, input and memory ownership.
The [control](controls/carry.cpp) checks the full SHA-256 root of 65,537
little-endian 32-byte ordinals against the independent [row oracle](controls/stream_oracle.py).
A tail combines with the zero commitment for its height. The client builds
the empty chain before timing. Each full reduction must perform 65,552
parent hashes, including 16 tail operations. The driver also injects a
failed parent before measuring. It checks the successful prefix and counts
ordinary C++ new and new[] calls on both paths. This counter excludes direct
malloc and over-aligned overloads. The input vector is allocated by the
client before the measured region.

| Variant | What changes |
|---|---|
| before | The optional-slot implementation in the previous local draft |
| separated | Prior free algorithm called on the borrowed frontier |
| selected | Current free algorithm on the same table, selected in the client before measurement |
| reversed | A fixed table with high levels first, continuously live digests and occupancy in the count |

The two middle variants isolate the cost of selecting storage. Both use
the same binding and the same slot storage. The first comparison includes
all other changes to the reduction, including handling inconsistent state.
The last comparison changes the actual layout and its lifetime rules.

The [machine code record](evidence/algorithm-codegen.log) lists the previous
frontier, current frontier and driver source fingerprints in that order,
then compiler versions, section lengths and SHA-256 of every extracted
ELF .text section. GNU objcopy and cmp confirmed byte-for-byte equality
between separated and selected under both compilers. GCC emitted 31,243
bytes in either case. Clang emitted 21,755 bytes in either case. Neither
comparison found an out-of-line selector call. Relative to before, GCC
retained the same section length with different instructions or operands,
and Clang added 80 bytes. These are whole-client code sections. They do
not measure a single symbol, and the equality does not generalize to all
optimizers, targets or user-defined traits.

Run from the reference directory. OLD_INCLUDE is the source/include root
from the preceding local Intrusive review archive, before algorithm
extraction. CLANG_CPP denotes the native-capable Clang executable. The
script uses the same x86-64 Linux toolchain flags as the release check.
It selects C++23, -O3, -DNDEBUG, no LTO and the default SHA-256 Hash2 backend.

```bash
bash controls/carry.sh "$WEB_CPP" "$BOOST_INCLUDE" "$OLD_INCLUDE" "$CLANG_CPP" "$OUT/carry"
for compiler in gcc clang; do
    cmp "$OUT/carry/$compiler-separated.text" "$OUT/carry/$compiler-selected.text"
done
python3 -B controls/carry_results.py --measure "$OUT/carry" > "$OUT/algorithm-cost.csv"
python3 -B controls/carry_results.py "$OUT/algorithm-cost.csv"
```

The [samples](evidence/algorithm-cost.csv) record steady-clock elapsed
time and process CPU time. Each process warms up once and measures
21 reductions. Four rotations give each layout each place in the order
once. The [summary](evidence/algorithm-summary.csv) uses 84 observations
per compiler and layout with the nearest-rank p95. State bytes count the
binding plus supplied slots or the fixed table, excluding inputs, the
shared empty chain, hash context, process memory and stack temporaries.

### Measured results on the local Linux host

These elapsed times were recorded after the test builds finished, on a
shared Intel Xeon Platinum 8573C host. Comparisons are within a single
compiler. See the individual process blocks before interpreting small
differences. Even the two byte-identical clients have timing variation.

| Compiler | Variant | Median ms | p95 ms | Median CPU ms | State bytes | Calls to new |
|---|---|---:|---:|---:|---:|---:|
| gcc | before | 33.382 | 57.850 | 33.385 | 585 | 0 |
| gcc | separated | 33.186 | 49.090 | 33.190 | 585 | 0 |
| gcc | selected | 33.002 | 36.810 | 32.986 | 585 | 0 |
| gcc | reversed | 34.775 | 54.827 | 34.779 | 552 | 0 |
| clang | before | 31.189 | 35.084 | 31.181 | 585 | 0 |
| clang | separated | 30.303 | 44.492 | 30.306 | 585 | 0 |
| clang | selected | 31.901 | 50.469 | 31.753 | 585 | 0 |
| clang | reversed | 31.001 | 33.553 | 30.998 | 552 | 0 |

For the same optional-slot representation, the change in median time
relative to before was -0.59% on GCC and -2.84% on Clang. The two
byte-identical Clang controls differed by about 5.27% in median time.
The measurements show no clear performance gain from the refactor.
The code comparison provides stronger evidence for this particular
storage selection. The reversed table used 33 fewer bytes of state.
Its representation requires live default-constructed digest records and
cannot replace optional slots for every commitment type.

### Cost of including one family

The [GCC include experiment](evidence/algorithm-includes.csv) measures
compiling and linking a small sizing client. It evaluates required_levels
on the argument count, with no hash, table, carry or proof calculation.
The compiler includes different sets of declarations in each case.
A warmup precedes five measurements in alternating header order.
The clock covers child process CPU time, including the linker. Each run
executes the built program and records the file size and GNU size text
column. That column includes more than the .text section compared above.
Use these numbers only for this client, compiler and environment.

| Include after webcpp/ | Median compile and link CPU ms | Stripped executable bytes | GNU size text bytes |
|---|---:|---:|---:|
| intrusive/algorithm/compute_root.hpp | 1399.98 | 14488 | 5537 |
| intrusive/frontier.hpp | 1390.82 | 14488 | 5537 |
| intrusive/algorithm.hpp | 2095.82 | 14488 | 5537 |
| intrusive.hpp | 2353.32 | 14488 | 5537 |

```bash
python3 -B controls/header_cost.py "$WEB_CPP" "$BOOST_INCLUDE" --algorithm
```
