# Shared acceptance contracts

Intrusive acceptance exercises external objects only. The nine inherited identifiers below
name reusable checks. Each check has a fixed expected result independent of either storage
model. A future implementation can supply its own models and run the same assertions. No
claim about an owning implementation follows from an external run.

| Contract | Given | When | Then |
|---|---|---|---|
| SHR-001 | Four leaves in heap or in-order slots | Build, replace leaf 1 and refresh twice | The same seven positions hold the same values. The callbacks visit 1,5,3 then 1,3 then nothing. |
| SHR-002 | Two keys with sums in row or column storage | Insert, replace, erase and prove absence | Both fields of each commitment, every sibling and the independent anchor match. |
| SHR-003 | Optional slots or a strided directory | Partition the same prefix, inspect it twice and continue | The count, all four peaks and the ordered root agree at each boundary. |
| SHR-004 | A cache in a whole buffer or a subspan | Change one stamp field at a time, invalidate and republish | Stale and dirty entries miss, including a stored zero. The neighboring slot survives. |
| SHR-005 | A user buffer and independent node readers | Normalize duplicates, merge and extract | Canonical positions and values agree, a wrong trusted root fails, conflicting duplicates give an error. |
| SHR-006 | A borrowed change list and value snapshot | Copy public changes and peaks out, then reuse the scratch for a different batch | The retained values survive. No expired view is traversed. |
| SHR-007 | External child tables with different position types | Fold ordered integers without a hash provider | Both yield the expected postorder and value. |
| SHR-008 | One recording parent | Compare member forwarding with free append and root, including a foreign model | The ordered level and operand trace matches the hand-derived trace. |
| SHR-009 | A failure at the second carry on leaf four | Append five leaves, observe the error and retry the tail | The accepted prefix is three, its peaks are intact and retry reaches the expected root. |

The fixtures use ordered arithmetic on small public integers. They test data flow, error
propagation and lifetime independently of digest correctness. A runtime trace checks
observable delegation. The additional source inspection of the forwarding bodies matters
because equal traces alone cannot establish code identity.

## How the checks are shared

[The runner](controls/shared.cpp) invokes the same nine
[assertion objects](controls/shared_contracts.hpp) once per model. It counts callback
invocations separately in each run. An omitted binding or a repeated invocation fails
the run. Success markers are emitted only after Boost.Core has reported success for
both models. The two instantiations have independent state. The expected values come
from the tables in the contracts, never from the other implementation.

[The model bindings](controls/shared_models.hpp) keep all storage alive for the duration
of each check. To reuse the suite, supply the following static callbacks on an adapter
and instantiate the runner with its type. Each callback initializes an empty model and
invokes the supplied check exactly once. An adapter can expose just one callback to run
one contract directly. Keep the arithmetic, expected tables and assertions in the shared
header. Bind only storage, positions, readers and the public API in a model.

| Binding | Arguments passed to the check | Rows | Columns |
|---|---|---|---|
| with_dense | Bound four-leaf handle | In-order | Heap |
| with_sparse | Two-level tree with the test sum and checked branch | 16-bit links and optional value in each row | 32-bit links and values in separate arrays |
| with_frontier | Empty resettable table with four levels | Borrowed optional slots | External directory with 16-bit counter, reversed slots and guards |
| with_cache | Empty three-entry stamped cache | Whole buffer | Interior subspan |
| with_proof | Logical reader and five disjoint four-node output spans | In-order lookup | Permuted heap lookup and guarded spans |
| with_forest | Empty stump and reusable cell span | Exact three-cell scratch for the fixture | Interior span with spare capacity |
| with_positions | Root position, child lookup and logical index | Computed children of an integer index | Strong position and two child columns |

The cache and forest use different bindings of the same public type. The two proof
readers supply different physical tables through one logical numbering. The directory
has no Intrusive base class. Its publication stores a completed parent and increments
the leaf count. All carry, range ingestion, retry and root computation use Intrusive.

## Independent expectations

The branch operation computes ten times the left value plus the right value. Thus
leaves 1, 2, 3, 4 yield parents 12 and 34, then root 154. Replacing 2 with 9
changes only 12 and the root, giving 19 and 224. The fifth leaf is promoted before
the final combine, giving 1545. The same ordered parent receives the same four
triples of child height, left value and right value for direct appends, member
forwarding or a range, and complete reduction.

The sparse fixture branches on low bits first. The two keys diverge immediately,
so the left and right branches start at 10 and 20. The expected commitment is
(120, 8), then (420, 12) after replacement. A sum overflow must preserve that
commitment. After erasing the right key the absence proof uses a zero leaf and
(40, 7) to reach (400, 7). Changing only the trusted sum must reject the proof.

In the forest check, the first batch returns a value snapshot and a borrowed span
of additions. The client saves the new positions and values before the second
batch overwrites that span. The test then checks the copied values, the original
empty stump and the independent roots 12 and 78. It also checks the span type and
the rejection of a roots view on a temporary at compile time.

## SHR-010 and the independent storage check

The [storage consumer](controls/borrowed.cpp) binds dense records and optional
peak slots, inspects the size of each handle, counts ordinary allocations and
checks guard records during construction and failure. It runs with the
[opposite include order](controls/borrowed_other.cpp) in a second translation
unit. [The measurements](acceptance-review.md) distinguish caller storage
from library metadata. This check needs only caller-owned records.

## Reproduction

Use [the combined replay](controls/shared_replay.sh) to capture all four
native logs and [input fingerprints](evidence/shared-inputs.sha256) in a
new directory. The [validation procedure](validation.md) also runs the nine
shared tests on three WebAssembly platforms. For an individual run
from this directory on Linux with GCC, Python 3 and Bash, supply the WebCPP checkout,
Boost include directory and a writable scratch directory.

```sh
bash controls/shared.sh "$WEB_CPP" "$BOOST_INCLUDE" "$BUILD"
```

The script checks six frontier forwarding bodies, inspects the compiler dependency list
and runs the portable entry with exceptions, without exceptions and with AddressSanitizer,
LeakSanitizer and UndefinedBehaviorSanitizer. It checks the complete marker list for each
run. Finally a temporary copy of the external directory writes into the wrong physical
slot. The script requires a successful compile and both guard and logical peak failures.
The temporary copy is removed on exit. No library source or fixture is rewritten.

[Initial compilation](evidence/shared-red.log) records the missing shared test support.
This is a new acceptance harness for existing functionality. It records no product
failure. [Host replay](evidence/shared-host.log) records the subsequent executions.
The nine identifiers measure shared Intrusive contracts. Multiple storage bindings,
compilers and modes leave the count at nine. Cross-library parity remains a separate
future integration check.

[Native Clang replay](evidence/shared-clang.log) uses the same C++23 entry at
`-O2 -Wall -Wextra -Werror` with and without exceptions. For a native Clang driver
targeting Linux, use the following commands from this directory. In this run the WASI
SDK's Clang 23 could not generate x86-64 code. The working driver was upstream
Clang 24 from the Emscripten SDK targeting Linux.

```sh
flags=(-std=c++23 -O2 -Wall -Wextra -Werror -I./source/include
       -I"$WEB_CPP/libs/config/include" -isystem "$BOOST_INCLUDE")
"$CLANGXX" "${flags[@]}" controls/shared.cpp -o "$BUILD/shared" && "$BUILD/shared"
"$CLANGXX" "${flags[@]}" -fno-exceptions controls/shared.cpp \
    "$WEB_CPP/tools/throw_exception.cpp" -o "$BUILD/shared-no" && "$BUILD/shared-no"
```

## Additional topology controls

Six inherited topology requirements need a specific operation or a joint observation.
[The supplemental unit](controls/shared_top.cpp) closes those gaps separately from
the nine shared checks.

| Requirement | Given | When | Then |
|---|---|---|---|
| TOP-STL-001 | A shared input cursor and distinct sentinel | Copy a member projection to a guarded buffer | Each of three records is read once, both guards survive and the output advances by three. |
| TOP-STL-004 | A temporary Intrusive handle and a temporary STL array | Run an iterator-returning algorithm on both | Both results have type dangling. The live external node remains accessible through a borrowed walk. |
| TOP-BGL-010 | A raw table of edges with parallel links | Build a checked external index | The raw table has no local traversal contract. The index models Boost incidence and preserves each link. |
| TOP-TRE-010 | The largest representable shape and a narrow index | Ask for extreme positions, ancestors, offsets and storage | The edge positions fit, invalid heights fail and an overflowing storage count is rejected. |
| TOP-APP-005 | Two differently named links to one child and a missing grandchild | Resume with the requested identity | Both paths and the sum equal a complete traversal. |
| TOP-CUR-008 | A total entry limit below the number of occurrences | Alternate call budgets of one and two | No step exceeds its quota. A terminal limit cannot be reset by a new step. |

[Initial runner compilation](evidence/shared-top-red.log) predates the additional
check functions. The original references for these six cases cover adjacent behavior.
The additional checks are evidence for the existing identifiers and add no new
acceptance IDs. In TOP-STL-004 the temporary owning input is a standard array. The
Intrusive handle still borrows all of its nodes. In TOP-APP-005 the client records
the two names when each edge is successfully supplied. The cursor sees identities
and ordinals only. A missing lookup contributes no name or bytes.

Run [the topology replay](controls/shared_top.sh) to reproduce [the native
results](evidence/shared-top.log). It requires the same directories as above and
a Clang driver with a native Linux target.

```sh
CLANGXX="$CLANGXX" bash controls/shared_top.sh "$WEB_CPP" "$BOOST_INCLUDE" "$BUILD"
```

## Additional generic controls

Comparison with the 50 inherited generic requirements showed where the original
tests checked separate pieces of one scenario. The [initial driver](evidence/shared-gen-red.log) lacked the supplemental assertions. [The generic replay](controls/shared_gen.cpp)
puts those observations together, using fixed storage and the public Intrusive API.

| Requirement | Given | When | Then |
|---|---|---|---|
| GEN-004 | A valid fold and two invalid callback types | Probe the whole call in a dependent expression | The valid call participates. Missing child enumeration and an incorrect reduction result do not. |
| GEN-009 | The same four commitments in a flat array, members and proxy references | Reduce all three projected inputs | Every result equals 154. |
| GEN-013 | Four leaves A, B, C, D | Ask for the path of C and fold only subtree Y | Parent Y, sibling D, ancestors Y then R, exactly the two leaves C and D followed by Y. |
| GEN-014 | A const dense view | Filter and transform both leaves and levels | Leaf values 1 and 3 and parent values 12 and 34 remain read-only. |
| GEN-016 | In-order and heap bindings | Compare roots, the right subtree and the parent row | Logical values agree, even though the root and right parent have different offsets. |
| GEN-017 | Real zero bytes, virtual padding and an empty cache | Read the same value in three contexts | Logical membership distinguishes padding, a real zero remains readable and a miss has no value. |
| GEN-023 | A proof and a level range | Supply zero, short and exact output spans | Capacity failures read nothing and preserve all slots. Successful writes touch only the expected span. |
| GEN-024 | A counted frontier iterator, distinct sentinel and custom output iterator | Copy the actual peaks for every prefix up to seven leaves | The returned input reaches its sentinel and base end, the returned output advances by the exact count, and the next slot remains intact. |
| GEN-030 | An empty cache | Insert a zero, replace it, erase, reinsert and clear | Explicit lookups distinguish the hit, replacement and both misses. |

The GEN-024 operation is a composition of the Intrusive roots range with
`std::ranges::copy`. The library provides an iterator over completed subtree
commitments. The standard algorithm returns the two cursors. Neither a second
container nor a copy algorithm in the library is necessary.

The four-leaf geometry uses the in-order positions A=0, X=1, B=2, R=3,
C=4, Y=5, D=6. For C the two path steps are (Y, D) then (R, X). Folding
from Y visits only C, D, Y and returns 34. For the seven-leaf prefix the
roots are 154, 56, 7. These distinct values catch a reversed peak sequence
or an accidental copy of positions.

Run [the generic replay](controls/shared_gen.sh) for [native results](evidence/shared-gen.log).
It takes the same arguments and checks the complete nine-marker output for each
configuration. The compile-time probes are part of this executable. The checks
supplement existing generic cases and add no acceptance IDs.

```sh
CLANGXX="$CLANGXX" bash controls/shared_gen.sh "$WEB_CPP" "$BOOST_INCLUDE" "$BUILD"
```
